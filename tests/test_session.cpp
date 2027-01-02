// SPDX-License-Identifier: MIT
#include "manager/ManagerBridge.hpp"
#include "runtime/PanelController.hpp"
#include "runtime/RuntimeIdentity.hpp"
#include "runtime/StudioRequest.hpp"
#include <QDBusConnectionInterface>
#include "runtime/TrayWatcher.hpp"
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusPendingCall>
#include <QGuiApplication>
#include <QTemporaryDir>
#include <QStandardPaths>
#include <QDeadlineTimer>
#include <QElapsedTimer>
#include <QThread>
#include <QFile>
#include <QDir>
#include <QProcess>
#include <QCryptographicHash>
#include <QJsonDocument>
#include <QJsonObject>

template <typename Predicate> bool waitUntil(Predicate ready, int ms) {
    QDeadlineTimer deadline(ms);
    while (!ready() && !deadline.hasExpired()) {
        QCoreApplication::processEvents();
        QThread::msleep(5);
    }
    return ready();
}

class StudioFixture final : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.akpt.PanelStudio")
public:
    QStringList requests;
public slots:
    void open(const QString& panel, bool pin, const QString& identity, uint pid, const QString& menu) {
        requests << panel << (pin ? identity : menu) << QString::number(pid);
    }
};

class CountFixture final : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.akpt.PanelRuntime")
public:
    int count{2};
public slots:
    QVariantMap windowCounts() const { return {{"sample.desktop", count}}; }
signals:
    void tasksChanged();
};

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
    bool quitOnly = false;
    QString showLabel;
  public slots:
    bool AboutToShow(int) { return false; }
    uint GetLayout(int parent, int, const QStringList&, MenuNode& node) {
        MenuNode child;
        child.id = parent + 1;
        child.props["label"] = quitOnly ? "_Quit" : parent == 0 ? "_Tools" : label;
        if (!quitOnly && parent == 0)
            child.props["children-display"] = "submenu";
        node = {parent, {}, {QVariant::fromValue(child)}};
        if (!parent && !showLabel.isEmpty())
            node.children.append(QVariant::fromValue(MenuNode{7, {{"label", showLabel}}, {}}));
        return 1;
    }
    void Event(int id, const QString& name, const QDBusVariant&, uint) {
        if (name == "clicked")
            clicked = id;
    }
  signals:
    void LayoutUpdated(uint revision, int parent);
};

class BackgroundMonitor final : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.background.Monitor")
    Q_PROPERTY(QList<QVariantMap> BackgroundApps MEMBER rows)
public:
    QList<QVariantMap> rows;
};

class BackgroundApp final : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.Application")
public:
    int activations = 0;
public slots:
    void Activate(const QVariantMap&) { ++activations; }
};

class Fixture : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.StatusNotifierItem")
    Q_PROPERTY(QDBusObjectPath Menu READ menu CONSTANT)
    Q_PROPERTY(QString Id MEMBER identity)
    Q_PROPERTY(QString Title MEMBER title)
    Q_PROPERTY(QString Status MEMBER status)
    Q_PROPERTY(QString IconName MEMBER icon)
  public:
    QDBusObjectPath menu() const { return QDBusObjectPath("/Menu"); }
    QString identity;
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
    if (argc == 2 && QByteArray(argv[1]) == "--stubborn-tray-fixture") {
        QCoreApplication app(argc, argv);
        auto bus = QDBusConnection::sessionBus();
        qDBusRegisterMetaType<MenuNode>();
        MenuFixture menu;
        menu.quitOnly = true;
        Fixture item;
        item.identity = "org.example.Stubborn";
        item.title = "Stubborn";
        CHECK(bus.registerObject("/Menu", &menu, QDBusConnection::ExportAllSlots));
        CHECK(bus.registerObject("/Fixture", &item, QDBusConnection::ExportAllProperties));
        auto request = QDBusMessage::createMethodCall("org.kde.StatusNotifierWatcher", "/StatusNotifierWatcher",
                                                      "org.kde.StatusNotifierWatcher", "RegisterStatusNotifierItem");
        request << "/Fixture";
        bus.asyncCall(request);
        QTimer::singleShot(10000, &app, &QCoreApplication::quit);
        return app.exec();
    }
    QTemporaryDir dir;
    CHECK(dir.isValid());
    qputenv("XDG_CONFIG_HOME", dir.path().toUtf8());
    qputenv("XDG_DATA_HOME", dir.path().toUtf8());
    qputenv("XDG_DATA_DIRS", dir.path().toUtf8());
    QGuiApplication app(argc, argv);
    auto bus = QDBusConnection::sessionBus();
    CHECK(bus.isConnected());
    ManagerBridge manager;
    if (app.arguments().contains("--managed-login-fixture")) {
        // XDG_CONFIG_HOME is always a fresh temporary directory in this process.
        CHECK(manager.loginState() == "off");
        CHECK(manager.setLoginEnabled(true) && manager.loginState() == "on");
        CHECK(manager.setLoginEnabled(false) && manager.loginState() == "off");
        QFile entry(dir.filePath("autostart/org.akpt.StartPanels.desktop"));
        CHECK(entry.open(QIODevice::WriteOnly) && entry.write("foreign") == 7);
        entry.close();
        CHECK(manager.loginState() == "modified" && !manager.setLoginEnabled(false) && entry.exists());
        return 0;
    }
    // The session bus and config directory are private to this test. Exercise
    // KDE's real tools when installed, including notifications and readback.
    auto* banners = qobject_cast<PlasmaBanners*>(manager.plasmaBanners());
    CHECK(banners);
    banners->refresh();
    CHECK(waitUntil([&] { return !banners->busy(); }, 3000));
    if (QStandardPaths::findExecutable("kreadconfig6").isEmpty() ||
        QStandardPaths::findExecutable("kwriteconfig6").isEmpty()) {
        CHECK(!banners->error().isEmpty());
    } else {
        const auto config = dir.filePath("plasmanotifyrc");
        CHECK(!QFile::exists(config));
        banners->apply("Invalid");
        CHECK(!banners->busy() && !QFile::exists(config));
        QFile file(config);
        CHECK(file.open(QIODevice::WriteOnly));
        file.write("[Notifications]\nPopupTimeout=8150\n");
        file.close();
        auto choices = banners->positions();
        choices.append(choices.takeFirst());
        for (const auto& choice : choices) {
            banners->apply(choice);
            CHECK(waitUntil([&] { return !banners->busy(); }, 3000));
            CHECK(banners->error().isEmpty() && banners->position() == choice);
            CHECK(file.open(QIODevice::ReadOnly));
            const auto configText = file.readAll();
            CHECK(configText.contains("PopupPosition=" + choice.toUtf8()) && configText.contains("PopupTimeout=8150"));
            file.close();
        }
        CHECK(!manager.dirty());
    }
    CHECK(manager.loginState() == "external" && !manager.setLoginEnabled(true));
    CHECK(QDir(dir.path()).mkpath(".local/bin") && QDir(dir.path()).mkpath(".local/lib/akpt"));
    const auto binary = dir.filePath(".local/bin/akpt-manager");
    CHECK(QFile::copy(app.applicationFilePath(), binary));
    QFile fixture(binary);
    CHECK(fixture.open(QIODevice::ReadOnly));
    const auto digest = [](const QByteArray& bytes) {
        return QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
    };
    const QByteArray contents = "[Desktop Entry]\nType=Application\n";
    QFile sample(dir.filePath(".local/lib/akpt/start-panels.desktop.in"));
    CHECK(sample.open(QIODevice::WriteOnly) && sample.write(contents) == contents.size());
    sample.close();
    QFile manifest(dir.filePath(".local/lib/akpt/user-install.json"));
    const QJsonObject hashes{{"login", digest(contents)}, {"login-template", digest(contents)},
                             {"bin/akpt-manager", digest(fixture.readAll())}};
    CHECK(manifest.open(QIODevice::WriteOnly) && manifest.write(QJsonDocument(hashes).toJson()) > 0);
    manifest.close();
    QProcess child;
    auto env = QProcessEnvironment::systemEnvironment();
    env.insert("HOME", dir.path());
    child.setProcessEnvironment(env);
    child.start(binary, {"--managed-login-fixture"});
    CHECK(child.waitForFinished(5000) && child.exitStatus() == QProcess::NormalExit && child.exitCode() == 0);
    const auto studioPath = app.applicationDirPath() + "/akpt-manager";
    if (QFile::exists(studioPath)) {
        QProcess studio;
        studio.setProcessEnvironment(env);
        studio.start(studioPath, QStringList{});
        CHECK(waitUntil([&] { return bus.interface()->isServiceRegistered(akpt::runtime::studioService()).value(); }, 3000));
        const auto request = akpt::runtime::studioRequest("panel-1", true, "Sample", 0, {});
        CHECK(bus.call(request, QDBus::Block, 3000).type() == QDBusMessage::ReplyMessage);
        child.start(studioPath, {"--add-shortcut", "--panel=panel-1", "--associate=Sample"});
        CHECK(child.waitForFinished(3000) && child.exitCode() == 0 && studio.state() == QProcess::Running);
        CHECK(bus.interface()->servicePid(akpt::runtime::studioService()).value() == studio.processId());
        studio.terminate();
        CHECK(studio.waitForFinished(2000));
    }
    CHECK(!manager.canUndo());
    CHECK(manager.panels().size() == 1 && manager.groups().isEmpty());
    CHECK(manager.panels().first().toMap()["mirrorDisplays"].toBool());
    CHECK(manager.panels().first().toMap()["allDisplayTasks"].toBool());
    CHECK(manager.panels().first().toMap()["regions"].toList()[1].toMap()["alignment"] == "center");
    const auto fresh = manager.panels().first().toMap();
    CHECK(fresh["launchers"].toStringList().isEmpty());
    CHECK(fresh["style"].toMap()["slidePopups"].toBool());
    CHECK(fresh["style"].toMap()["adaptiveFloat"].toBool());
    CHECK(fresh["floatingMargin"].toInt() == 8);
    const auto starterElements = fresh["elements"].toList();
    CHECK(starterElements.first().toMap()["options"].toMap()["favoritesLayout"] == "home");
    const auto starterTray = starterElements.at(2).toMap()["options"].toMap();
    CHECK(starterTray.value("limit", -1).toInt() == 0);
    CHECK(starterTray["collapser"].toBool());
    CHECK(starterTray["iconSize"].toInt() == 20);
    {
        ManagerBridge defaults;
        const auto display = defaults.displayNames().first();
        auto second = defaults.clonePanel("panel-1", "Second", display, true);
        auto third = defaults.clonePanel("panel-1", "Third", display, true);
        CHECK(!second.isEmpty() && !third.isEmpty());
        CHECK(defaults.syncBranch(second, "", "", true, true)["changed"].toInt() == 4);
        const auto local = defaults.panels();
        CHECK(defaults.syncBranch(second, "", "", false, false)["changed"].toInt() == 4);
        CHECK(defaults.panels() == local);
        CHECK(defaults.syncBranch(second, "", "", false, true)["changed"].toInt() == 4);
        CHECK(defaults.groups().isEmpty() && defaults.undo() && defaults.panels() == local && defaults.redo());
        CHECK(defaults.setOptions(third, "tasks", {{"iconSpacing", 18}}));
        for (const auto& p : defaults.panels())
            CHECK(p.toMap()["elements"].toList()[1].toMap()["options"].toMap()["iconSpacing"].toInt() == 18);
    }
    {
        ManagerBridge linked;
        CHECK(linked.addElement("panel-1", "separator", "Divider", "", "left"));
        CHECK(linked.addPanel("Second") && linked.addPanel("Third"));
        auto pair = linked.saveGroup("", "Pair", {"panel-1", "panel-2"}, {});
        auto other = linked.saveGroup("", "Other", {"panel-1", "panel-3"}, {});
        CHECK(!pair.isEmpty() && !other.isEmpty());
        CHECK(linked.assignComponentGroup("panel-1", "clock", pair, {{"panel-2", "clock"}}));
        CHECK(linked.assignComponentGroup("panel-1", "tasks", pair, {{"panel-2", "tasks"}}));
        const auto partial = linked.panels();
        CHECK(linked.syncBranch("panel-3", "", "", false, true).contains("error"));
        CHECK(linked.panels() == partial);
        const auto plan = linked.syncBranch("panel-1", "", other, false, false);
        CHECK(plan["changed"].toInt() == 3 && plan["added"].toInt() == 1);
        CHECK(linked.panels() == partial);
        CHECK(linked.syncBranch("panel-1", "", other, false, true)["changed"].toInt() == 3);
        CHECK(linked.groups()[0].toMap()["links"].toStringList().size() == 2);
        CHECK(linked.groups()[1].toMap()["links"].toStringList().size() == 3);
        CHECK(linked.undo() && linked.panels() == partial);
        auto before = linked.panels();
        CHECK(!linked.assignComponentGroup("panel-1", "clock", other, {{"panel-3", "tasks"}}));
        CHECK(linked.panels() == before);
        CHECK(linked.assignComponentGroup("panel-1", "clock", other, {{"panel-3", "clock"}}));
        CHECK(linked.groups()[0].toMap()["links"].toStringList().size() == 1);
        CHECK(linked.undo() && linked.panels() == before && linked.redo());
        CHECK(linked.removeGroup(other));
        CHECK(linked.groups()[0].toMap()["links"].toStringList().size() == 1);
        auto clone = linked.clonePanel("panel-1", "Fourth", linked.displayNames().first(), true);
        CHECK(!clone.isEmpty() && linked.groups()[0].toMap()["members"].toStringList().contains(clone));
        CHECK(linked.setGroupMembers(pair, {"panel-1", "panel-2"}));
        CHECK(linked.groups()[0].toMap()["links"].toStringList().size() == 1);
    }
    CHECK(manager.addPanel("Secondary"));
    CHECK(manager.panels()[1].toMap().value("launchers") == manager.panels()[0].toMap().value("launchers"));
    CHECK(manager.panels()[1].toMap().value("syncTaskOrder").toBool());
    CHECK(manager.addGroup("Shared Launchers", {"panel-1", "panel-2"}));
    CHECK(manager.removePanel("panel-2"));
    CHECK(manager.undo() && manager.canUndo() && manager.canRedo());
    const auto draft = manager.panels();
    manager.clearHistory();
    CHECK(manager.panels() == draft && manager.dirty() && !manager.canUndo() && !manager.canRedo());
    CHECK(!manager.undo() && !manager.redo());
    CHECK(manager.saveLayout());
    CHECK(!manager.dirty());
    CHECK(manager.updateRegion("panel-1", 0, 3100, "center", "#55446688"));
    CHECK(!manager.updateRegion("panel-1", 0, 8000, "center"));
    const QVariantMap local{{"type", "text"}, {"text", "Local"}};
    CHECK(manager.setPresentation("panel-1", "clock", local));
    CHECK(manager.dirty());
    LayoutFile reader(manager.storagePath());
    akpt::PanelState applied;
    CHECK(reader.read(applied));
    CHECK(applied.layout().panels.front().regions[0].end == 2000);
    CHECK(applied.layout().panels.front().elements.back().presentation.empty());
    CHECK(manager.setGroupProperties("group-1", {"elements", "regions"}));
    const auto beforePreview = manager.panels();
    const auto preview = manager.groupPreview("group-1", "panel-1");
    CHECK(preview.size() == 1 && manager.panels() == beforePreview);
    CHECK(manager.syncGroup("group-1", "panel-1"));
    CHECK(manager.panels().last().toMap()["elements"].toList().last().toMap()["presentation"].toMap() == local);
    CHECK(manager.undo() && manager.redo());
    const auto copy = manager.place("panel-1", "clock", "left", "menu", true);
    CHECK(!copy.isEmpty() && manager.panels().first().toMap()["elements"].toList().first().toMap()["id"] == copy);
    CHECK(manager.setPresentation("panel-1", copy, {}));
    CHECK(manager.panels().first().toMap()["elements"].toList().last().toMap()["presentation"].toMap() == local);
    CHECK(manager.saveLayout() && !manager.dirty() && reader.read(applied));
    CHECK(applied.layout().panels[0].regions[1].start == 3100);
    CHECK(applied.layout().panels[1].regions[0].background == "#55446688");
    CHECK(!applied.layout().panels[0].elements.back().presentation.empty());
    CHECK(manager.renamePanel("panel-1", "Draft"));
    CHECK(applied.renamePanel("panel-1", "External") && reader.write(applied.layout()));
    QCoreApplication::processEvents();
    CHECK(manager.dirty() && !manager.saveLayout());
    CHECK(manager.panels().first().toMap()["name"] == "Draft");
    CHECK(manager.reloadLayout());
    CHECK(manager.renamePanel("panel-1", "Main Taskbar") && manager.saveLayout());
    CHECK(manager.setOptions("panel-1", "tasks", {{"openHover", "tab"}, {"closedHover", "none"}}));
    auto themed = manager.panels().first().toMap();
    themed.insert(themed["style"].toMap());
    themed["margin"] = themed["floatingMargin"];
    themed["secondary"] = "#352815";
    themed["tertiary"] = "#423926";
    themed["slidePopups"] = true;
    themed["glass"] = true;
    themed["adaptiveFloat"] = true;
    themed["margin"] = 8;
    CHECK(manager.applyPanel("panel-1", themed));
    CHECK(manager.setOptions("panel-1", "tray", {{"background", "#191917"}, {"iconSpacing", 7}}));
    const auto overridden = manager.panels();
    themed["resetPopupColors"] = true;
    CHECK(manager.applyPanel("panel-1", themed));
    CHECK(manager.panels() != overridden);
    CHECK(manager.undo() && manager.panels() == overridden);
    CHECK(manager.saveTheme("panel-1","Slate"));
    CHECK(!manager.saveTheme("panel-1","Slate") && !manager.saveTheme("panel-1","../bad"));
    CHECK(!manager.setOptions("panel-1", "menu", {{"header", QVariantMap{{"picture", "https://example.invalid/a.jpg"}}}}));
    CHECK(!manager.setOptions("panel-1", "clock", {{"header", QVariantMap{{"size", 200}}}}));
    CHECK(manager.setOptions("panel-1", "clock", {{"header", QVariantMap{{"size", 25}, {"align", "center"}}}}));
    CHECK(!manager.setOptions("panel-1", "tasks", {{"hoverDelay", 99}}));
    CHECK(!manager.setOptions("panel-1", "tasks", {{"hoverDelay", 3001}}));
    CHECK(!manager.setOptions("panel-1", "tasks", {{"livePreviews", "true"}}));
    CHECK(manager.setOptions("panel-1", "tasks", {{"iconSpacing", 16}, {"magnification", 140},
                                                  {"displace", true}, {"livePreviews", false},
                                                  {"hoverDelay", 700}}));
    CHECK(manager.loadTheme("panel-1","Slate"));
    CHECK(manager.panels().first().toMap()["style"].toMap()["secondary"] == "#352815");
    CHECK(manager.panels().first().toMap()["style"].toMap()["slidePopups"].toBool());
    CHECK(manager.panels().first().toMap()["style"].toMap()["glass"].toBool());
    CHECK(manager.panels().first().toMap()["style"].toMap()["adaptiveFloat"].toBool());
    QVariantMap taskStyle;
    for (const auto& item : manager.panels().first().toMap()["elements"].toList()) {
        const auto element = item.toMap();
        if (element["id"] == "tasks") taskStyle = element["options"].toMap();
    }
    CHECK(taskStyle["openHover"] == "tab" && taskStyle["closedHover"] == "none");
    CHECK(manager.undo() && manager.redo());
    const auto externalTheme=QUrl::fromLocalFile(dir.filePath("export.json"));
    CHECK(manager.exportTheme("panel-1",externalTheme));
    CHECK(!manager.exportTheme("panel-1",externalTheme));
    CHECK(manager.importTheme("panel-1",externalTheme));
    const auto original=manager.panels();
    QFile damaged(externalTheme.toLocalFile());
    CHECK(damaged.open(QIODevice::WriteOnly));
    damaged.write("{broken");
    damaged.close();
    CHECK(!manager.importTheme("panel-1",externalTheme) && manager.panels()==original);
    CHECK(manager.savePreset("Original"));
    CHECK(!manager.savePreset("../bad") && !manager.savePreset("Original"));
    CHECK(manager.renamePanel("panel-1", "Updated"));
    CHECK(manager.restorePreset("Original"));
    CHECK(manager.panels().first().toMap().value("name") == "Main Taskbar");
    CHECK(manager.undo());
    CHECK(manager.panels().first().toMap().value("name") == "Updated");
    const auto service = akpt::runtime::serviceNameForPanel("panel-1");
    CountFixture counts;
    CHECK(bus.registerObject("/PanelRuntime", &counts, QDBusConnection::ExportAllSignals | QDBusConnection::ExportAllSlots));
    CHECK(bus.registerService(service));
    CHECK(waitUntil([&] { return manager.runtimeActive(); }, 1500));
    manager.observeTaskCounts("panel-1");
    CHECK(waitUntil([&] { return manager.taskCounts()["sample.desktop"].toInt() == 2; }, 1500));
    counts.count = 4;
    emit counts.tasksChanged();
    CHECK(waitUntil([&] { return manager.taskCounts()["sample.desktop"].toInt() == 4; }, 1500));
    manager.observeTaskCounts({});
    CHECK(manager.taskCounts().isEmpty());
    bus.unregisterObject("/PanelRuntime");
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
    CHECK(QDir(dir.path()).mkpath("applications"));
    QFile discordEntry(dir.filePath("applications/com.discordapp.Discord.desktop"));
    CHECK(discordEntry.open(QIODevice::WriteOnly));
    const auto reopened = dir.filePath("discord-reopened");
    discordEntry.write("[Desktop Entry]\nType=Application\nName=Discord\nExec=/usr/bin/touch " +
                       reopened.toUtf8() + "\n");
    discordEntry.close();
    QFile backgroundEntry(dir.filePath("applications/org.example.Wheel.desktop"));
    CHECK(backgroundEntry.open(QIODevice::WriteOnly));
    backgroundEntry.write("[Desktop Entry]\nType=Application\nName=Wheel\nIcon=wheel-icon\nExec=/bin/true\n");
    backgroundEntry.close();
    QFile nativeEntry(dir.filePath("applications/org.example.Stubborn.desktop"));
    CHECK(nativeEntry.open(QIODevice::WriteOnly));
    nativeEntry.write("[Desktop Entry]\nType=Application\nName=Stubborn\nExec=\"" +
                      app.applicationFilePath().toUtf8() + "\"\n");
    nativeEntry.close();
    PanelController panel(manager.panels().first().toMap(), QRect(0, 0, 800, 600));
    CHECK(!panel.nativeTasksAvailable() && panel.tasks().isEmpty());
    StudioFixture studioEndpoint;
    CHECK(client.registerObject("/Studio", &studioEndpoint, QDBusConnection::ExportAllSlots));
    CHECK(client.registerService(akpt::runtime::studioService()));
    panel.addShortcut("ExampleApp", 321);
    panel.openStudio("menu");
    CHECK(waitUntil([&] { return studioEndpoint.requests.size() == 6; }, 1500));
    CHECK(studioEndpoint.requests == QStringList({panel.activePanelId(), "ExampleApp", "321",
                                                panel.activePanelId(), "menu", "0"}));
    auto request = QDBusMessage::createMethodCall("org.kde.StatusNotifierWatcher", "/StatusNotifierWatcher",
                                                  "org.kde.StatusNotifierWatcher", "RegisterStatusNotifierItem");
    request << "/Fixture";
    client.asyncCall(request, 1000);
    CHECK(waitUntil([&] { return panel.trayItems().size() == 1; }, 2000));
    // A panel started later must discover the windowless app without another registration.
    {
        PanelController later(manager.panels().first().toMap(), QRect(0, 0, 800, 600));
        CHECK(waitUntil([&] { return later.trayItems().size() == 1; }, 2000));
        CHECK(later.trayItems().first().toMap().value("title") == "Fixture");
    }
    auto entry = panel.trayItems().first().toMap();
    CHECK(entry.value("title") == "Fixture" && entry.value("iconName") == "clock");
    panel.activateTrayItem(entry.value("key").toString(), 12, 34);
    CHECK(waitUntil([&] { return item.activated; }, 1000));
    item.activated = false;
    menu.showLabel = "_Show Fixture";
    panel.showTrayWindow(entry.value("key").toString(), 12, 34);
    CHECK(waitUntil([&] { return menu.clicked == 7; }, 1500));
    CHECK(!item.activated);
    menu.clicked = -1;
    menu.showLabel = "_Open File";
    panel.showTrayWindow(entry.value("key").toString(), 12, 34);
    CHECK(waitUntil([&] { return item.activated; }, 1500));
    CHECK(menu.clicked == -1);
    menu.showLabel.clear();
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
    // A hidden Discord instance may ignore its native menu event. Both
    // paths should use the installed launcher without invoking that event.
    item.title = "Discord";
    panel.refreshTrayItems();
    CHECK(waitUntil([&] { return panel.trayItems().first().toMap()["desktopId"] == "com.discordapp.Discord.desktop"; }, 1500));
    menu.showLabel = "_Open Discord";
    panel.showTrayWindow(entry.value("key").toString(), 12, 34);
    CHECK(waitUntil([&] { return QFile::exists(reopened); }, 1500));
    CHECK(QFile::remove(reopened));
    panel.contextTrayItem(entry.value("key").toString(), 0, 0);
    CHECK(waitUntil([&] { return popup->items().size() == 2; }, 1500));
    panel.selectTrayAction(1);
    CHECK(waitUntil([&] { return QFile::exists(reopened); }, 1500));
    CHECK(menu.clicked == 2 && popup->items().isEmpty());
    item.title = "Fixture";
    menu.showLabel.clear();
    panel.refreshTrayItems();
    CHECK(waitUntil([&] { return panel.trayItems().first().toMap()["title"] == "Fixture"; }, 1500));
    // The child exports a real D-Bus menu but ignores its Quit event.
    QProcess trayChild;
    trayChild.start(app.applicationFilePath(), {"--stubborn-tray-fixture"});
    CHECK(waitUntil([&] { return panel.trayItems().size() == 2; }, 2000));
    const auto trayKey = panel.trayItems().last().toMap()["key"].toString();
    panel.contextTrayItem(trayKey, 0, 0);
    CHECK(waitUntil([&] { return label() == "Quit"; }, 1500));
    QElapsedTimer quitTime;
    quitTime.start();
    popup->select(0);
    CHECK(panel.trayItems().size() == 1);
    CHECK(waitUntil([&] { return trayChild.state() == QProcess::NotRunning; }, 4500));
    CHECK(quitTime.elapsed() >= 3000 && trayChild.exitStatus() == QProcess::CrashExit);
    CHECK(waitUntil([&] { return panel.trayItems().size() == 1; }, 1000));
    CHECK(panel.passiveItems().isEmpty());
    item.status = "Passive";
    emit item.NewStatus(item.status);
    CHECK(waitUntil([&] { return panel.trayItems().isEmpty(); }, 1500));
    CHECK(panel.passiveItems().size() == 1);
    item.status = "NeedsAttention";
    emit item.NewStatus(item.status);
    CHECK(waitUntil([&] { return !panel.trayItems().isEmpty(); }, 1500));
    CHECK(panel.trayItems().first().toMap().value("status") == "NeedsAttention");
    qDBusRegisterMetaType<QList<QVariantMap>>();
    BackgroundMonitor monitor;
    BackgroundApp wheel;
    CHECK(client.registerObject("/org/example/Wheel", &wheel, QDBusConnection::ExportAllSlots));
    CHECK(client.registerService("org.example.Wheel"));
    const QString monitorPath = "/org/freedesktop/background/monitor";
    const QString monitorName = "org.freedesktop.background.Monitor";
    CHECK(client.registerObject(monitorPath, &monitor, QDBusConnection::ExportAllProperties));
    monitor.rows = {{{"app_id", "org.example.Wheel"}}, {{"app_id", "org.example.Wheel"}},
                    {{"app_id", "org.example.Unavailable"}}};
    CHECK(client.registerService(monitorName));
    CHECK(waitUntil([&] { return panel.trayItems().size() == 2; }, 2000));
    const auto fallback = panel.trayItems().last().toMap();
    CHECK(fallback.value("title") == "Wheel" && fallback.value("iconName") == "wheel-icon");
    panel.activateTrayItem(fallback.value("key").toString(), 0, 0);
    CHECK(waitUntil([&] { return wheel.activations == 1; }, 1000));
    // Keep the force-close path entirely inside the fixture, including PATH.
    const auto oldPath = qgetenv("PATH");
    QFile fake(dir.filePath("flatpak"));
    CHECK(fake.open(QIODevice::WriteOnly));
    fake.write(R"(#!/bin/sh
case "$1" in
ps) printf '%s\torg.example.Wheel\t%s\n' "$TEST_INSTANCE" "$TEST_CHILD";;
kill) printf '%s' "$*" > "$XDG_CONFIG_HOME/stop-request";;
*) exit 1;;
esac
)");
    fake.close();
    CHECK(fake.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
    qputenv("PATH", dir.path().toUtf8());
    qputenv("TEST_INSTANCE", "234");
    const auto key = fallback["key"].toString();
    QFile stopped(dir.filePath("stop-request"));
    int replies = 0;
    QString error;
    QObject::connect(&panel, &PanelController::backgroundQuitResult, &panel, [&](QString message) {
        ++replies;
        error = message;
    });
    panel.requestBackgroundQuit(key);
    CHECK(panel.trayItems().size() == 1 && replies == 0);
    CHECK(waitUntil([&] { return replies == 1; }, 2000) && !error.isEmpty());
    CHECK(panel.trayItems().size() == 2);
    monitor.rows = {{{"app_id", "org.example.Wheel"}, {"instance", "234"}}};
    auto update = QDBusMessage::createSignal(monitorPath, "org.freedesktop.DBus.Properties", "PropertiesChanged");
    update << monitorName << QVariantMap{} << QStringList{"BackgroundApps"};
    CHECK(client.send(update));
    CHECK(waitUntil([&] { return panel.trayItems().last().toMap()["instance"] == "234"; }, 1500));
    // Use only disposable fixture children. One exits on TERM, one handles it and stays up.
    QProcess responsive;
    responsive.start("/usr/bin/sleep", {"30"});
    CHECK(responsive.waitForStarted());
    qputenv("TEST_CHILD", QByteArray::number(responsive.processId()));
    panel.requestBackgroundQuit(key);
    CHECK(waitUntil([&] { return responsive.state() == QProcess::NotRunning; }, 2000));
    CHECK(waitUntil([&] { return replies == 2; }, 4500) && error.isEmpty() && !stopped.exists());
    // The fake portal keeps stale rows until we announce a replacement.
    auto replaceInstance = [&](const QString& instance) {
        monitor.rows = {{{"app_id", "org.example.Wheel"}, {"instance", instance}}};
        qputenv("TEST_INSTANCE", instance.toUtf8());
        return client.send(update) && waitUntil([&] {
            return panel.trayItems().size() == 2 && panel.trayItems().last().toMap()["instance"] == instance;
        }, 1500);
    };
    CHECK(panel.trayItems().size() == 1);
    CHECK(replaceInstance("236"));
    // A slow but cooperative app should never cause even a transient prompt.
    QProcess saving;
    saving.start("/usr/bin/python3", {"-c", R"(import signal,time
signal.signal(signal.SIGTERM, lambda *_: (time.sleep(2), exit(0)))
print("ready", flush=True)
time.sleep(20))"});
    CHECK(saving.waitForReadyRead());
    qputenv("TEST_CHILD", QByteArray::number(saving.processId()));
    panel.requestBackgroundQuit(key);
    CHECK(panel.trayItems().size() == 1);
    CHECK(saving.state() == QProcess::Running && replies == 2);
    CHECK(waitUntil([&] { return replies > 2; }, 6500));
    CHECK(replies == 3 && error.isEmpty() && !stopped.exists());
    CHECK(saving.state() == QProcess::NotRunning || saving.waitForFinished(1000));
    CHECK(saving.exitStatus() == QProcess::NormalExit);
    CHECK(replaceInstance("234"));
    QProcess stubborn;
    stubborn.start("/bin/sh", {"-c", "trap '' TERM; echo ready; exec /usr/bin/sleep 60"});
    CHECK(stubborn.waitForReadyRead());
    qputenv("TEST_CHILD", QByteArray::number(stubborn.processId()));
    for (bool restart : {true, false}) {
        const int before = replies;
        QElapsedTimer timer;
        timer.start();
        panel.requestBackgroundQuit(key);
        CHECK(panel.trayItems().size() == 1);
        CHECK(!waitUntil([&] { return replies != before || stopped.exists(); }, 2500));
        if (restart)
            qputenv("TEST_INSTANCE", "235");
        CHECK(waitUntil([&] { return replies == before + 1; }, 3500));
        CHECK(timer.elapsed() >= 3000 && timer.elapsed() < 4000);
        if (restart) {
            CHECK(!error.isEmpty() && !stopped.exists() && panel.trayItems().size() == 2);
            qputenv("TEST_INSTANCE", "234");
        } else {
            CHECK(error.isEmpty() && stopped.open(QIODevice::ReadOnly) && stopped.readAll() == "kill 234");
        }
    }
    CHECK(replaceInstance("237"));
    stubborn.kill();
    CHECK(stubborn.waitForFinished());
    qputenv("PATH", oldPath);
    item.title = "Wheel";
    emit item.NewStatus(item.status);
    CHECK(waitUntil([&] { return panel.trayItems().size() == 1; }, 1500));
    CHECK(panel.trayItems().first().toMap().value("key") == entry.value("key"));
    item.title = "Fixture";
    emit item.NewStatus(item.status);
    CHECK(waitUntil([&] { return panel.trayItems().size() == 2; }, 1500));
    monitor.rows.clear();
    auto changed = QDBusMessage::createSignal(monitorPath, "org.freedesktop.DBus.Properties", "PropertiesChanged");
    changed << monitorName << QVariantMap{} << QStringList{"BackgroundApps"};
    CHECK(client.send(changed));
    CHECK(waitUntil([&] { return panel.trayItems().size() == 1; }, 1500));
    item.title.clear();
    emit item.NewStatus(item.status);
    CHECK(waitUntil([&] {
        return panel.trayItems().first().toMap().value("title") == QFileInfo(QCoreApplication::applicationFilePath()).fileName();
    }, 1500));
}
#include "test_session.moc"
