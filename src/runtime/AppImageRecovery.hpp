// SPDX-License-Identifier: MIT
#pragma once

#include "runtime/AppImage.hpp"
#include <QCryptographicHash>
#include <QDirIterator>
#include <QPromise>
#include <QSet>
#include <QStandardPaths>
#include <QStorageInfo>

namespace AppImage {
// A relocation hint, never proof of trust. Avoid hashing multi-gigabyte images on save.
inline QString sample(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const auto size = file.size();
    constexpr qint64 chunk = 16384;
    if (size < 11)
        return {};
    QCryptographicHash hash(QCryptographicHash::Sha256);
    hash.addData(QByteArray::number(size));
    for (auto offset : {qint64(0), size / 2, qMax(qint64(0), size - chunk)}) {
        if (!file.seek(offset))
            return {};
        const auto bytes = file.read(chunk);
        if (bytes.size() != qMin(chunk, size - offset))
            return {};
        hash.addData(bytes);
    }
    return QString::fromLatin1(hash.result().toHex());
}

inline QString runningSample(const QString& original, const QPromise<QVariantList>& request) {
    // A still-mounted AppImage can retain the deleted inode after a cross-device move.
    QDirIterator processes("/proc", QDir::Dirs | QDir::NoDotAndDotDot);
    while (processes.hasNext() && !request.isCanceled()) {
        const auto process = processes.nextFileInfo();
        if (!process.fileName().toUInt() || process.ownerId() != geteuid())
            continue;
        const QFileInfo executable(process.filePath() + "/exe");
        if (executable.symLinkTarget() == original + " (deleted)")
            return sample(executable.filePath());
    }
    return {};
}

inline QVariantList locate(const QString& original, QString fingerprint, const QStringList& known,
                           const QString& folder, const QPromise<QVariantList>& request) {
    const QFileInfo old(original);
    if (!old.isAbsolute() || old.fileName().isEmpty())
        return {};
    if (fingerprint.isEmpty())
        fingerprint = runningSample(original, request);
    QVariantList matches;
    QSet<QString> seen;
    auto consider = [&](const QFileInfo& file) {
        const bool sameName = !file.fileName().compare(old.fileName(), Qt::CaseInsensitive);
        if (!sameName && (fingerprint.isEmpty() || !file.fileName().endsWith(".appimage", Qt::CaseInsensitive)))
            return;
        const auto path = file.absoluteFilePath();
        if (seen.contains(path) || file.isSymLink() || !executable(path))
            return;
        seen.insert(path);
        if (!fingerprint.isEmpty() && sample(path) != fingerprint)
            return;
        matches.append(QVariantMap{{"path", path}, {"sampled", !fingerprint.isEmpty()}});
    };
    struct Root { QString path; int depth; };
    QList<Root> queue;
    if (!folder.isEmpty()) {
        if (QDir::isAbsolutePath(folder))
            queue.append({folder, 6});
    } else {
        for (const auto& path : known)
            consider(QFileInfo(path));
        queue.append({old.absolutePath(), 1});
        queue.append({QDir::homePath() + "/Applications", 1});
        queue.append({QDir::homePath() + "/.local/bin", 0});
        for (auto location : {QStandardPaths::DownloadLocation, QStandardPaths::DesktopLocation})
            queue.append({QStandardPaths::writableLocation(location), 1});
        for (const auto& volume : QStorageInfo::mountedVolumes()) {
            const auto root = volume.rootPath();
            if (volume.device().startsWith("/dev/") && (root.startsWith("/mnt/") ||
                root.startsWith("/media/") || root.startsWith("/run/media/")))
                queue.append({root, 1});
        }
    }
    QSet<QString> visited;
    int remaining = 20000;
    while (!queue.isEmpty() && remaining > 0 && matches.size() < 6 && !request.isCanceled()) {
        const auto root = queue.takeFirst();
        if (root.path.isEmpty() || visited.contains(root.path) || QFileInfo(root.path).isSymLink())
            continue;
        visited.insert(root.path);
        QDirIterator files(root.path, QDir::Dirs | QDir::Files | QDir::NoSymLinks | QDir::NoDotAndDotDot);
        while (remaining > 0 && matches.size() < 6 && !request.isCanceled() && files.hasNext()) {
            --remaining;
            const auto file = files.nextFileInfo();
            if (file.isDir()) {
                if (root.depth > 0)
                    queue.append({file.filePath(), root.depth - 1});
            } else {
                consider(file);
            }
        }
    }
    return matches;
}
} // namespace AppImage
