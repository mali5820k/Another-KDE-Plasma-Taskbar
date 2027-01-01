// SPDX-License-Identifier: MIT
#include "runtime/PlasmaWorkArea.hpp"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>

namespace {
constexpr auto shell = "org.kde.plasmashell";
}

PlasmaWorkArea::PlasmaWorkArea(const QString& service) : service_(service) {
    if (service_.isEmpty())
        return;
    qDBusRegisterMetaType<QList<QRect>>();
    // Plasma drops a panel's reservations when its D-Bus name disappears.
    // Reannounce after shell startup, when the screen list may still be loading.
    retry_.setSingleShot(true);
    retry_.setInterval(1500);
    connect(&retry_, &QTimer::timeout, this, [this] { publish(screen_, available_); });
    watcher_.setConnection(QDBusConnection::sessionBus());
    watcher_.setWatchMode(QDBusServiceWatcher::WatchForRegistration);
    watcher_.addWatchedService(shell);
    connect(&watcher_, &QDBusServiceWatcher::serviceRegistered, this, [this] {
        publish(screen_, available_);
        retry_.start();
    });
}

void PlasmaWorkArea::update(const QString& screen, const QRect& available) {
    if (service_.isEmpty())
        return;
    const auto next = available.isValid() ? screen : QString{};
    if (next == screen_ && available == available_)
        return;
    if (next != screen_)
        publish(screen_, {});
    screen_ = next;
    available_ = available;
    publish(screen_, available_);
    if (screen_.isEmpty())
        retry_.stop();
    else
        retry_.start();
}

void PlasmaWorkArea::publish(const QString& screen, const QRect& available) {
    if (screen.isEmpty())
        return;
    const auto send = [&](const QString& method, const QVariant& value) {
        auto message = QDBusMessage::createMethodCall(shell, "/StrutManager",
                                                       "org.kde.PlasmaShell.StrutManager", method);
        message.setAutoStartService(false);
        message << service_ << screen << value;
        QDBusConnection::sessionBus().send(message);
    };
    send("setAvailableScreenRect", available);
    QList<QRect> region;
    if (available.isValid())
        region.append(available);
    send("setAvailableScreenRegion", QVariant::fromValue(region));
}
