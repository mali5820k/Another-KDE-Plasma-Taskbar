// SPDX-License-Identifier: MIT
#pragma once

#include <QCryptographicHash>
#include <QDBusMessage>
#include <QStandardPaths>

namespace akpt::runtime {
// Mirrors on one Wayland session share Studio. A test profile or a second
// compositor must never forward a pin request into the user's other session.
inline QString studioService() {
    const auto scope = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation).toUtf8()
                       + '\0' + qgetenv("WAYLAND_DISPLAY");
    return "org.akpt.PanelStudio.s" +
           QString::fromLatin1(QCryptographicHash::hash(scope, QCryptographicHash::Sha256).toHex().left(24));
}

inline QDBusMessage studioRequest(const QString& panel, bool pin, const QString& identity, uint pid,
                                  const QString& menu) {
    auto message = QDBusMessage::createMethodCall(studioService(), "/Studio", "org.akpt.PanelStudio", "open");
    message.setAutoStartService(false);
    message << panel << pin << identity.left(255) << pid << menu;
    return message;
}
} // namespace akpt::runtime
