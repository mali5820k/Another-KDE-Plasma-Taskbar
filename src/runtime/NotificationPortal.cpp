// SPDX-License-Identifier: MIT
#include "runtime/NotificationPortal.hpp"
#include "runtime/NotificationServer.hpp"
#include <QDBusArgument>
#include <QDBusConnectionInterface>
#include <QRegularExpression>
#include <utility>

namespace {
constexpr auto frontend = "org.freedesktop.portal.Desktop";
constexpr auto backend = "org.freedesktop.impl.portal.desktop.plasmanotify";
constexpr auto path = "/org/freedesktop/portal/desktop";
constexpr auto interfaceName = "org.freedesktop.impl.portal.Notification";

bool owns(const QString& name, const QString& sender) {
    const auto bus = QDBusConnection::sessionBus();
    return bus.interface() && !sender.isEmpty() && bus.interface()->serviceOwner(name).value() == sender;
}
}

NotificationPortal::NotificationPortal(NotificationServer& target)
    : server(target), watcher(backend, QDBusConnection::sessionBus(), QDBusServiceWatcher::WatchForOwnerChange) {
    connect(&watcher, &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](const QString&, const QString& old, const QString& next) {
        if (!server.active())
            return;
        if (old == QDBusConnection::sessionBus().baseService() && registered)
            stop();
        if (next.isEmpty())
            start();
    });
}

void NotificationPortal::start() {
    auto bus = QDBusConnection::sessionBus();
    if (registered || !server.active() || !owns("org.freedesktop.Notifications", bus.baseService()))
        return;
    if (!bus.registerObject(path, this, QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllProperties |
                                        QDBusConnection::ExportAllSignals))
        return;
    using Bus = QDBusConnectionInterface;
    const auto reply = bus.interface()->registerService(backend, Bus::DontQueueService, Bus::AllowReplacement);
    registered = reply.isValid() && reply.value() == Bus::ServiceRegistered;
    if (!registered)
        bus.unregisterObject(path);
}

void NotificationPortal::stop() {
    if (!registered)
        return;
    registered = false;
    auto bus = QDBusConnection::sessionBus();
    bus.unregisterObject(path);
    bus.unregisterService(backend);
    // Only a portal-only handoff needs individual expiry. During full
    // server teardown the feed may already have destroyed its history.
    if (server.active()) {
        for (uint id : std::as_const(recent))
            server.finish(id, 1);
    }
    recent.clear();
    entries.clear();
}

bool NotificationPortal::authorized(const QDBusMessage& request) const {
    if (registered && server.active() && owns(frontend, request.service()))
        return true;
    request.setDelayedReply(true);
    QDBusConnection::sessionBus().send(request.createErrorReply(QDBusError::AccessDenied, "Desktop portal required"));
    return false;
}

uint NotificationPortal::lookup(const QString& app, const QString& id) const {
    for (auto it = entries.cbegin(); it != entries.cend(); ++it)
        if (it->app == app && it->id == id)
            return it.key();
    return 0;
}

void NotificationPortal::AddNotification(const QString& app, const QString& id, const QVariantMap& data,
                                         const QDBusMessage& request) {
    if (!authorized(request))
        return;
    Entry entry{app, id, request.service(), {}};
    QStringList buttons;
    auto add = [&](const QString& action, const QString& label, const QVariant& target) {
        if (action.isEmpty() || buttons.size() >= 16)
            return;
        const auto key = QString::number(entry.actions.size());
        entry.actions.insert(key, {action, target});
        buttons << key << label;
    };
    add(data.value("default-action").toString(), tr("Open"), data.value("default-action-target"));
    const auto wire = data.value("buttons").value<QDBusArgument>();
    if (data.value("buttons").canConvert<QDBusArgument>() && wire.currentSignature() == "aa{sv}") {
        wire.beginArray();
        while (!wire.atEnd()) {
            QVariantMap button;
            wire >> button;
            add(button.value("action").toString(), button.value("label").toString(), button.value("target"));
        }
        wire.endArray();
    }

    const bool urgent = data.value("priority") == "urgent";
    const QVariantMap hints{{"desktop-entry", app}, {"urgency", urgent ? 2 : 1},
                            {"suppress-sound", data.value("sound") == "silent"}};
    const auto old = lookup(app, id);
    const auto name = app.isEmpty() ? tr("Application") : app.section('.', -1);
    const auto number = server.Notify(name, old, {}, data.value("title").toString(), data.value("body").toString(),
                                      buttons, hints, -1, request);
    if (!number)
        return;
    if (old && old != number)
        server.finish(old, 3);
    recent.removeOne(number);
    recent.prepend(number);
    entries.insert(number, entry);
    // Keep IDs for withdrawal after banner expiry, bounded like the bell.
    if (recent.size() > 100)
        entries.remove(recent.takeLast());
}

void NotificationPortal::RemoveNotification(const QString& app, const QString& id, const QDBusMessage& request) {
    if (!authorized(request))
        return;
    if (const auto number = lookup(app, id))
        server.finish(number, 3);
}

bool NotificationPortal::closed(uint id, uint reason) {
    auto it = entries.find(id);
    if (it == entries.end())
        return false;
    if (reason == 1)
        it->actions.clear();
    else {
        recent.removeOne(id);
        entries.erase(it);
    }
    return true;
}

bool NotificationPortal::invoke(uint id, const QString& key) {
    const auto it = entries.constFind(id);
    if (it == entries.cend())
        return false;
    if (!registered || !it->actions.contains(key) || !owns(frontend, it->sender))
        return true;
    const auto action = it->actions.value(key);
    QVariantList parameters;
    if (action.target.isValid())
        parameters << action.target;
    QDBusMessage msg;
    if (action.name.startsWith("app.")) {
        // Exported actions belong to the authenticated application only.
        static const QRegularExpression valid(R"(^[A-Za-z_][A-Za-z0-9_-]*(\.[A-Za-z_][A-Za-z0-9_-]*)+$)");
        if (!valid.match(it->app).hasMatch() || it->app.size() > 255)
            return true;
        auto object = it->app;
        msg = QDBusMessage::createMethodCall(it->app, "/" + object.replace('.', '/').replace('-', '_'),
                                             "org.freedesktop.Application", "ActivateAction");
        msg << action.name.mid(4) << parameters << QVariantMap{};
    } else {
        msg = QDBusMessage::createTargetedSignal(it->sender, path, interfaceName, "ActionInvoked");
        msg << it->app << it->id << action.name << parameters;
    }
    QDBusConnection::sessionBus().send(msg);
    return true;
}
