// SPDX-License-Identifier: MIT
#pragma once

#include <QDir>
#include <QFile>
#include <QImageReader>
#include <QSettings>
#include <QVariantMap>
#include <unistd.h>

namespace AppImage {
inline bool executable(const QString& path) {
    const QFileInfo info(path);
    if (!info.isAbsolute() || !info.isFile() || !info.isExecutable())
        return false;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const auto header = file.read(11);
    return header.size() == 11 && header.startsWith("\177ELF") && header.mid(8, 2) == "AI" &&
           (header[10] == 1 || header[10] == 2);
}

// An unrelated child process can inherit APPIMAGE. Require the window's
// executable to belong to the same bundle before suggesting a launcher.
inline QVariantMap inspect(uint pid) {
    const auto proc = QString("/proc/%1/").arg(pid);
    if (!pid || QFileInfo(proc).ownerId() != geteuid())
        return {};
    const auto exe = QFileInfo(proc + "exe").canonicalFilePath();
    if (exe.isEmpty())
        return {};
    // Only inspect launch hints for executables inside an AppDir.
    QDir parent = QFileInfo(exe).absoluteDir();
    while (!parent.exists("AppRun")) {
        if (!parent.cdUp())
            return {};
    }
    QFile environment(proc + "environ");
    if (!environment.open(QIODevice::ReadOnly))
        return {};
    QString path, root;
    const auto bytes = environment.read(256 * 1024);
    for (qsizetype pos = 0; pos < bytes.size();) {
        const auto end = bytes.indexOf('\0', pos);
        if (end < 0)
            break;
        const auto field = QByteArrayView(bytes).sliced(pos, end - pos);
        if (field.startsWith("APPIMAGE="))
            path = QFile::decodeName(field.sliced(9).toByteArray());
        if (field.startsWith("APPDIR="))
            root = QFile::decodeName(field.sliced(7).toByteArray());
        pos = end + 1;
    }
    if (!QFileInfo(path).isAbsolute() || !QFileInfo(root).isAbsolute())
        return {};
    root = QFileInfo(root).canonicalFilePath();
    if (root.isEmpty() || root == "/" || !exe.startsWith(root + "/") || path.startsWith(root + "/") ||
        !QFileInfo(root + "/AppRun").isFile())
        return {};
    const bool available = executable(path);
    if (!available && !path.endsWith(".appimage", Qt::CaseInsensitive))
        return {};
    QVariantMap result{{"file", available ? path : QString{}}, {"name", QFileInfo(path).completeBaseName()},
                       {"missing", !available}, {"reportedPath", path}, {"exists", QFileInfo(path).exists()}};
    auto bundled = [&](const QString& relative) -> QString {
        const QFileInfo info(root + "/" + relative);
        const auto resolved = info.canonicalFilePath();
        return resolved.startsWith(root + "/") && info.isFile() && info.size() <= 4 * 1024 * 1024
                   ? resolved : QString{};
    };
    QString icon;
    const auto entries = QDir(root).entryList({"*.desktop"}, QDir::Files);
    if (entries.size() == 1) {
        const auto entry = bundled(entries.first());
        if (!entry.isEmpty()) {
            QSettings desktop(entry, QSettings::IniFormat);
            desktop.beginGroup("Desktop Entry");
            const auto name = desktop.value("Name").toString().trimmed();
            if (!name.isEmpty())
                result["name"] = name;
            icon = desktop.value("Icon").toString();
            result["identity"] = desktop.value("StartupWMClass").toString();
        }
    }
    QStringList candidates{".DirIcon"};
    if (!icon.isEmpty() && !icon.contains('/')) {
        const auto png = icon.endsWith(".png") ? icon : icon + ".png";
        for (int size : {256, 128, 512, 64, 48, 32})
            candidates << QString("usr/share/icons/hicolor/%1x%1/apps/").arg(size) + png;
        candidates << png << icon << icon + ".svg" << "usr/share/icons/hicolor/scalable/apps/" + icon + ".svg";
    }
    for (const auto& candidate : candidates) {
        const auto file = bundled(candidate);
        if (file.isEmpty())
            continue;
        QImageReader reader(file);
        const auto size = reader.size();
        if (size.isValid() && !size.isEmpty() && size.width() <= 4096 && size.height() <= 4096) {
            result["icon"] = file;
            break;
        }
    }
    return result;
}
} // namespace AppImage
