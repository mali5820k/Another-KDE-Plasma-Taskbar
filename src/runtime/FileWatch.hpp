// SPDX-License-Identifier: MIT
#pragma once
#include <QFileSystemWatcher>
#include <QHash>
#include <QSet>
#include <memory>

// The layouts, widget library and providers all live on the GUI thread.
// Share one OS watcher and release each path with its last subscriber.
class FileWatch final : public QObject {
    struct Pool {
        QFileSystemWatcher watcher;
        QHash<QString, int> references;
    };
    static std::shared_ptr<Pool> acquire() {
        static std::weak_ptr<Pool> current;
        auto pool = current.lock();
        if (!pool)
            current = pool = std::make_shared<Pool>();
        return pool;
    }
    std::shared_ptr<Pool> pool = acquire();
    QSet<QString> paths;

  public:
    ~FileWatch() override { setPaths({}); }

    template <class Callback> void observe(Callback callback) {
        auto deliver = [this, callback](const QString& path) {
            if (paths.contains(path))
                callback();
        };
        connect(&pool->watcher, &QFileSystemWatcher::fileChanged, this, deliver);
        connect(&pool->watcher, &QFileSystemWatcher::directoryChanged, this, deliver);
    }

    void setPaths(const QSet<QString>& next) {
        auto& watcher = pool->watcher;
        auto& refs = pool->references;
        for (const auto& path : paths - next) {
            if (--refs[path] == 0) {
                refs.remove(path);
                watcher.removePath(path);
            }
        }
        for (const auto& path : next - paths)
            ++refs[path];
        paths = next;
        // Atomic replacement drops the watch even if the path is unchanged.
        const auto existing = watcher.directories() + watcher.files();
        for (const auto& path : next)
            if (!existing.contains(path))
                watcher.addPath(path);
    }
};
