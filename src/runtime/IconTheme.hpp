// SPDX-License-Identifier: MIT
#pragma once
#include <QIcon>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QPixmapCache>
#include <QSettings>
#include <QStandardPaths>

namespace akpt::runtime {
// Keep the same launcher artwork when a window appears, becomes active
// or returns from the tray. KWin can supply a different, unthemed bitmap.
inline QString taskIcon(const QString& launcher, const QString& appId,
                        const QString& windowArtwork, const QString& windowIcon) {
    const QFileInfo file(launcher);
    if (file.isAbsolute() && file.isFile())
        return launcher;
    if (!launcher.isEmpty() && !file.isAbsolute() && !QIcon::fromTheme(launcher).isNull())
        return launcher;
    if (!appId.isEmpty() && !appId.contains('/') && !QIcon::fromTheme(appId).isNull())
        return appId;
    if (!windowArtwork.isEmpty())
        return windowArtwork;
    return QIcon::fromTheme(windowIcon).isNull() ? QString{} : windowIcon;
}

inline void refreshIconTheme() {
    QSettings settings(QStandardPaths::locate(QStandardPaths::ConfigLocation, "kdeglobals"),
                       QSettings::IniFormat);
    const auto theme = settings.value("Icons/Theme", QIcon::themeName()).toString();
    QPixmapCache::clear();
    QIcon::setThemeName({});
    QIcon::setThemeName(theme);
}
inline void ensureIconTheme() {
    // Some platform plugins expose only the Qt resource tree.
    if (QIcon::themeSearchPaths() == QStringList{":/icons"})
        QIcon::setThemeSearchPaths(QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, "icons",
                                                             QStandardPaths::LocateDirectory) +
                                   QIcon::themeSearchPaths());
    auto paths = QIcon::fallbackSearchPaths();
    const auto localIcons = QCoreApplication::applicationDirPath() + "/icons";
    if (QDir(localIcons).exists())
        paths.append(localIcons);
    paths += QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, "pixmaps",
                                       QStandardPaths::LocateDirectory);
    paths.removeDuplicates();
    QIcon::setFallbackSearchPaths(paths);
    if (QIcon::themeName().isEmpty())
        QIcon::setThemeName("breeze");
}
} // namespace akpt::runtime
