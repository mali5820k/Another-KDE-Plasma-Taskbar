// SPDX-License-Identifier: MIT
#include "runtime/TrayMenu.hpp"
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusPendingCallWatcher>
#include <QDBusVariant>

namespace {
constexpr auto interfaceName = "com.canonical.dbusmenu";
struct Level {
    int id = 0;
    QVariantMap properties;
    QVariantList children;
};
bool decode(const QVariant& value, Level& level) {
    const auto arg = value.value<QDBusArgument>();
    if (arg.currentSignature() != "(ia{sv}av)")
        return false;
    arg.beginStructure();
    arg >> level.id >> level.properties >> level.children;
    arg.endStructure();
    return true;
}

QVariantList menuItems(const QDBusMessage& reply, int parent) {
    Level root;
    if (reply.signature() != "u(ia{sv}av)" || !decode(reply.arguments().at(1), root) || root.id != parent)
        return {};
    QVariantList result;
    for (const auto& value : root.children) {
        Level child;
        if (!decode(value, child))
            continue;
        const auto& p = child.properties;
        if (!p.value("visible", true).toBool())
            continue;
        auto label = p.value("label").toString().left(512);
        label.replace("__", "\x1f").remove('_').replace('\x1f', '_');
        const bool submenu = p.value("children-display") == "submenu" || !child.children.isEmpty();
        // D-Bus menus have no standard quit role. Only recognize explicit
        // top-level exit actions, never submenus or labels like “Close tab”.
        const auto verb = label.trimmed().remove('&').toCaseFolded();
        const bool quit = !parent && !submenu && p.value("toggle-type").toString().isEmpty() &&
            (verb == "quit" || verb == "exit" || verb == "close" || p.value("icon-name") == "application-exit");
        result.append(QVariantMap{{"id", child.id},
                                  {"quit", quit},
                                  {"toggle", !p.value("toggle-type").toString().isEmpty()},
                                  {"text", label},
                                  {"submenu", submenu},
                                  {"icon", p.value("icon-name").toString()},
                                  {"enabled", p.value("enabled", true).toBool()},
                                  {"checked", p.value("toggle-state").toInt() == 1},
                                  {"separator", p.value("type") == "separator"}});
        if (result.size() == 512)
            break;
    }
    return result;
}
} // namespace

TrayMenu::TrayMenu(QObject* parent) : QObject(parent) {
    refresh_.setSingleShot(true);
    refresh_.setInterval(60);
    connect(&refresh_, &QTimer::timeout, this, [this] { load(false); });
}
void TrayMenu::scheduleRefresh() {
    if (!parents_.isEmpty() && !refresh_.isActive())
        refresh_.start();
}
QDBusMessage TrayMenu::request(const QString& method) const {
    auto call = QDBusMessage::createMethodCall(service_, path_, interfaceName, method);
    call.setAutoStartService(false);
    return call;
}
void TrayMenu::clear() {
    ++generation_;
    refresh_.stop();
    if (!service_.isEmpty()) {
        auto bus = QDBusConnection::sessionBus();
        for (auto name : {"LayoutUpdated", "ItemsPropertiesUpdated"})
            bus.disconnect(service_, path_, interfaceName, name, this, SLOT(scheduleRefresh()));
    }
    service_.clear();
    parents_.clear();
    items_.clear();
    emit changed();
}
void TrayMenu::open(const QString& service, const QString& path) {
    clear();
    service_ = service;
    path_ = path;
    auto bus = QDBusConnection::sessionBus();
    for (auto name : {"LayoutUpdated", "ItemsPropertiesUpdated"})
        bus.connect(service_, path_, interfaceName, name, this, SLOT(scheduleRefresh()));
    parents_ = {0};
    load(true);
}
void TrayMenu::load(bool announce) {
    if (parents_.isEmpty())
        return;
    auto bus = QDBusConnection::sessionBus();
    const int parent = parents_.last();
    const auto generation = ++generation_;
    if (announce) {
        auto show = request("AboutToShow");
        show << parent;
        bus.asyncCall(show, 800);
    }
    auto query = request("GetLayout");
    query << parent << 1 << QStringList{};
    auto* watcher = new QDBusPendingCallWatcher(bus.asyncCall(query, 1000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, generation, parent](auto* done) {
        done->deleteLater();
        if (generation != generation_)
            return;
        items_ = menuItems(done->reply(), parent);
        if (items_.isEmpty()) {
            if (canGoBack()) {
                back();
                return;
            }
            clear();
            emit failed();
            return;
        }
        emit changed();
        emit ready();
    });
}
int TrayMenu::showIndex(const QStringList& names) const {
    // D-Bus menus have no standard "show window" role. Never assume
    // the first action is safe, or match partial labels like "Open File".
    QStringList labels{"show", "open", "restore", "show window", "open window"};
    for (const auto& name : names) {
        const auto app = name.trimmed().toCaseFolded();
        if (!app.isEmpty())
            labels << "show " + app << "open " + app << "restore " + app;
    }
    for (int i = 0; i < items_.size(); ++i) {
        const auto item = items_.at(i).toMap();
        if (item.value("enabled").toBool() && !item.value("submenu").toBool() &&
            !item.value("separator").toBool() && !item.value("toggle").toBool() &&
            !item.value("quit").toBool() &&
            labels.contains(item.value("text").toString().trimmed().remove('&').toCaseFolded()))
            return i;
    }
    return -1;
}

void TrayMenu::select(int index) {
    const auto item = items_.value(index).toMap();
    if (!item.value("enabled").toBool() || item.value("separator").toBool())
        return;
    const int id = item.value("id").toInt();
    if (item.value("submenu").toBool()) {
        if (parents_.size() >= 16 || parents_.contains(id))
            return;
        parents_.append(id);
        load(true);
        return;
    }
    auto event = request("Event");
    if (item.value("quit").toBool())
        emit quitRequested(service_);
    event << id << "clicked" << QVariant::fromValue(QDBusVariant(0)) << uint(0);
    QDBusConnection::sessionBus().asyncCall(event, 1000);
    clear();
    emit dismissed();
}
void TrayMenu::back() {
    if (!canGoBack())
        return;
    parents_.removeLast();
    load(true);
}
