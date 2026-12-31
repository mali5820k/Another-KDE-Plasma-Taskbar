// SPDX-License-Identifier: MIT
#pragma once

#include <QFileInfo>
#include <QGuiApplication>
#include <QStandardPaths>

namespace akpt::runtime {
// Qt probes the host portal during platform startup. An unpacked build has
// no discoverable desktop entry, even though KWin still needs its app ID.
inline bool prepareDesktopIdentity(const QString& id) {
    QGuiApplication::setDesktopFileName(id);
    const auto entry = QStringLiteral("applications/") + id + QStringLiteral(".desktop");
    const auto directory = QFileInfo(QFileInfo("/proc/self/exe").symLinkTarget()).absolutePath();
    if (qEnvironmentVariableIsSet("QT_NO_XDG_DESKTOP_PORTAL") ||
        !QFileInfo::exists(directory + "/" + entry) ||
        !QStandardPaths::locate(QStandardPaths::GenericDataLocation, entry).isEmpty())
        return false;
    return qputenv("QT_NO_XDG_DESKTOP_PORTAL", "1");
}
} // namespace akpt::runtime
