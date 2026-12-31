// SPDX-License-Identifier: MIT
#pragma once
#include <QIcon>
#include <QCoreApplication>
#include <QDir>
#include <QPixmapCache>
#include <QSettings>
#include <QStandardPaths>

namespace akpt::runtime {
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
