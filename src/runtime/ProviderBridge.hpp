// SPDX-License-Identifier: MIT
#pragma once
#include <QObject>
#include <QFileSystemWatcher>
#include <QVariantMap>
#include <QDBusConnection>
#include <QTimer>
#include <QSet>
// Opt-in, data-only external providers; never starts a program from widget JSON.
class ProviderBridge final : public QObject {
    Q_OBJECT
public:
    explicit ProviderBridge(QObject* parent = nullptr);
    QVariantMap data(const QString& id) const;
    QStringList ids() const;
    bool invoke(const QString& id, const QString& action, const QString& argument);
    QVariantMap metadata(const QString& id) const { return manifests_.value(id).toMap(); }
    void reload();
signals:
    void registryChanged();
    void changed();

private:
    QVariantMap snapshots_;
    QVariantMap manifests_;
    QSet<QString> pending_;
    QTimer timer_;
    QFileSystemWatcher files_;
    QSet<QString> dirty_;
    void fetchAgain(const QString& id);
private slots:
    void refresh();
};
