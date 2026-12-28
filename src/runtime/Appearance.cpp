// SPDX-License-Identifier: MIT
#include "runtime/Appearance.hpp"
#include <QGuiApplication>
#include <QPalette>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
Appearance::Appearance(QObject* parent)
    : QObject(parent), accent_(QGuiApplication::palette().highlight().color()) {
    auto bus = QDBusConnection::sessionBus();
    bus.connect("org.freedesktop.portal.Desktop", "/org/freedesktop/portal/desktop",
                "org.freedesktop.portal.Settings", "SettingChanged", this,
                SLOT(settingChanged(QString, QString, QDBusVariant)));
    auto request =
        QDBusMessage::createMethodCall("org.freedesktop.portal.Desktop", "/org/freedesktop/portal/desktop",
                                       "org.freedesktop.portal.Settings", "Read");
    request.setAutoStartService(false);
    request << "org.freedesktop.appearance" << "accent-color";
    auto* watcher = new QDBusPendingCallWatcher(bus.asyncCall(request, 1200), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](auto* w) {
        QDBusPendingReply<QDBusVariant> reply = *w;
        if (!reply.isError())
            settingChanged("org.freedesktop.appearance", "accent-color", reply.value());
        w->deleteLater();
    });
}
void Appearance::settingChanged(const QString& group, const QString& key, const QDBusVariant& value) {
    if (group != "org.freedesktop.appearance" || key != "accent-color")
        return;
    auto v = value.variant();
    if (v.canConvert<QDBusVariant>())
        v = v.value<QDBusVariant>().variant();
    if (v.metaType() != QMetaType::fromType<QDBusArgument>())
        return;
    const auto a = v.value<QDBusArgument>();
    if (a.currentSignature() != "(ddd)")
        return;
    double r, g, b;
    a.beginStructure();
    a >> r >> g >> b;
    a.endStructure();
    if (r >= 0 && r <= 1 && g >= 0 && g <= 1 && b >= 0 && b <= 1) {
        accent_ = QColor::fromRgbF(r, g, b);
        emit changed();
    }
}
