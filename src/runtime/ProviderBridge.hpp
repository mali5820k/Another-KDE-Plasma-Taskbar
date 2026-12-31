// SPDX-License-Identifier: MIT
#pragma once
#include "runtime/FileWatch.hpp"
#include <QDBusConnection>
#include <QDBusServiceWatcher>
#include <QObject>
#include <functional>
#include <QSet>
#include <QTimer>
#include <QVariantMap>
// Opt-in, data-only external providers; never starts a program from widget JSON.
class ProviderBridge final : public QObject {
    Q_OBJECT
  public:
    explicit ProviderBridge(QObject* parent = nullptr);
    QVariantMap data(const QString& id) const;
    QStringList ids() const;
    bool invoke(const QString& id, const QString& action, const QString& argument,
                std::function<void(bool)> completion = {});
    QVariantMap metadata(const QString& id) const { return manifests_.value(id).toMap(); }
    void reload();
    QVariantList extensions() const;
    bool setEnabled(const QString& id, bool enabled);
  signals:
    void invalidated(const QString& id);
    void registryChanged();
    void changed();

  private:
    QDBusServiceWatcher owners_;
    // Associate each pending reply with the exact registration and service lifetime.
    QVariantMap discovered_;
    QHash<QString, quint64> epochs_;
    quint64 serial_ = 0;
    QVariantMap snapshots_;
    QVariantMap manifests_;
    QSet<QString> pending_;
    QTimer timer_;
    FileWatch files_;
    QSet<QString> dirty_;
    void fetchAgain(const QString& id);
  private slots:
    void refresh();
};
