// SPDX-License-Identifier: MIT
#include "manager/ManagerBridge.hpp"
#include "runtime/PanelController.hpp"
#include "runtime/RuntimeIdentity.hpp"
#include "runtime/TrayWatcher.hpp"
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusPendingCall>
#include <QGuiApplication>
#include <QTemporaryDir>
#include <QDeadlineTimer>
#include <QThread>

template <typename Predicate> bool waitUntil(Predicate ready, int ms) {
    QDeadlineTimer deadline(ms);
    while (!ready() && !deadline.hasExpired()) {
        QCoreApplication::processEvents();
        QThread::msleep(5);
    }
    return ready();
}

struct MenuNode {
    int id = 0;
    QVariantMap props;
    QVariantList children;
};
Q_DECLARE_METATYPE(MenuNode)
QDBusArgument& operator<<(QDBusArgument& arg, const MenuNode& node) {
    arg.beginStructure();
    arg << node.id << node.props << node.children;
    arg.endStructure();
    return arg;
}
const QDBusArgument& operator>>(const QDBusArgument& arg, MenuNode& node) {
    arg.beginStructure();
    arg >> node.id >> node.props >> node.children;
    arg.endStructure();
    return arg;
}
class MenuFixture : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "com.canonical.dbusmenu")
public:
    int clicked = -1;
    QString label = "_Open";
public slots:
    bool AboutToShow(int) { return false; }
    uint GetLayout(int parent, int, const QStringList&, MenuNode& node) {
        MenuNode child;
        child.id = parent + 1;
        child.props["label"] = parent == 0 ? "_Tools" : label;
        if (parent == 0)
            child.props["children-display"] = "submenu";
        node = {parent, {}, {QVariant::fromValue(child)}};
        return 1;
    }
    void Event(int id, const QString& name, const QDBusVariant&, uint) {
        if (name == "clicked")
            clicked = id;
    }
signals:
    void LayoutUpdated(uint revision, int parent);
};

class Fixture : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.StatusNotifierItem")
    Q_PROPERTY(QDBusObjectPath Menu READ menu CONSTANT)
    Q_PROPERTY(QString Title MEMBER title)
    Q_PROPERTY(QString Status MEMBER status)
    Q_PROPERTY(QString IconName MEMBER icon)
public:
    QDBusObjectPath menu() const { return QDBusObjectPath("/Menu"); }
    QString title = "Fixture", status = "Active", icon = "clock";
    bool activated = false;
public slots:
    void Activate(int x, int y) { activated = x == 12 && y == 34; }
signals:
    void NewStatus(const QString&);
};

#define CHECK(test)                                                                                               \
    do {                                                                                                          \
        if (!(test)) {                                                                                            \
            fprintf(stderr, "%d failed %s\n", __LINE__, #test);                                                   \
            return 1;                                                                                             \
        }                                                                                                         \
    } while (false)
int main(int argc, char** argv) {
    QTemporaryDir dir;
    CHECK(dir.isValid());
    qputenv("XDG_CONFIG_HOME", dir.path().toUtf8());
    qputenv("XDG_DATA_HOME", dir.path().toUtf8());
    qputenv("XDG_DATA_DIRS", dir.path().toUtf8());
    QGuiApplication app(argc, argv);
    auto bus = QDBusConnection::sessionBus();
    CHECK(bus.isConnected());
    ManagerBridge manager;
    CHECK(!manager.canUndo());
    CHECK(manager.saveLayout());
    CHECK(manager.savePreset("Original"));
    CHECK(!manager.savePreset("../bad") && !manager.savePreset("Original"));
    CHECK(manager.renamePanel("panel-1", "Updated"));
    CHECK(manager.restorePreset("Original"));
    CHECK(manager.panels().first().toMap().value("name") == "Main Taskbar");
    CHECK(manager.undo());
    CHECK(manager.panels().first().toMap().value("name") == "Updated");
    const auto service = akpt::runtime::serviceNameForPanel("panel-1");
    CHECK(bus.registerService(service));
    CHECK(waitUntil([&] { return manager.runtimeActive(); }, 1500));
    CHECK(!manager.restorePreset("Original"));
    CHECK(bus.unregisterService(service));
    CHECK(waitUntil([&] { return !manager.runtimeActive(); }, 1500));
    TrayWatcher watcher;
    CHECK(watcher.start());
    TrayWatcher other;
    CHECK(!other.start());
    Fixture item;
    qDBusRegisterMetaType<MenuNode>();
    MenuFixture menu;
    auto client = QDBusConnection::connectToBus(QDBusConnection::SessionBus, "fixture");
    CHECK(client.registerObject("/Menu", &menu,
                                QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllSignals));
    CHECK(client.registerObject("/Fixture", &item,
                                QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllSignals |
                                    QDBusConnection::ExportAllProperties));
    PanelController panel(manager.panels().first().toMap(), QRect(0, 0, 800, 600));
    CHECK(!panel.nativeTasksAvailable() && panel.tasks().size() == 2);
    auto request = QDBusMessage::createMethodCall("org.kde.StatusNotifierWatcher", "/StatusNotifierWatcher",
                                                  "org.kde.StatusNotifierWatcher", "RegisterStatusNotifierItem");
    request << "/Fixture";
    client.asyncCall(request, 1000);
    CHECK(waitUntil([&] { return panel.trayItems().size() == 1; }, 2000));
    auto entry = panel.trayItems().first().toMap();
    CHECK(entry.value("title") == "Fixture" && entry.value("iconName") == "clock");
    panel.activateTrayItem(entry.value("key").toString(), 12, 34);
    CHECK(waitUntil([&] { return item.activated; }, 1000));
    panel.contextTrayItem(entry.value("key").toString(), 0, 0);
    auto* popup = panel.trayMenu();
    auto label = [&] { return popup->items().value(0).toMap().value("text").toString(); };
    CHECK(waitUntil([&] { return label() == "Tools"; }, 1500));
    popup->select(0);
    CHECK(waitUntil([&] { return label() == "Open" && popup->canGoBack(); }, 1500));
    menu.label = "Updated";
    emit menu.LayoutUpdated(2, 1);
    CHECK(waitUntil([&] { return label() == "Updated"; }, 1500));
    popup->select(0);
    CHECK(waitUntil([&] { return menu.clicked == 2; }, 1500));
    item.status = "Passive";
    emit item.NewStatus(item.status);
    CHECK(waitUntil([&] { return panel.trayItems().isEmpty(); }, 1500));
    item.status = "NeedsAttention";
    emit item.NewStatus(item.status);
    CHECK(waitUntil([&] { return !panel.trayItems().isEmpty(); }, 1500));
    CHECK(panel.trayItems().first().toMap().value("status") == "NeedsAttention");
}
#include "test_session.moc"
