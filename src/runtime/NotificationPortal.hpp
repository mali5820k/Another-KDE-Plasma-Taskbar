// SPDX-License-Identifier: MIT
#pragma once
#include <QDBusMessage>
#include <QDBusServiceWatcher>
#include <QVariantMap>

class NotificationServer;

// KDE's notification backend is separate from the public portal frontend.
// Never register the frontend name or bypass its app permission checks.
class NotificationPortal final : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.impl.portal.Notification")
    Q_PROPERTY(uint version READ version CONSTANT)
  public:
    explicit NotificationPortal(NotificationServer& server);
    uint version() const { return 1; }
    void start();
    void stop();
    bool invoke(uint id, const QString& key);
    bool closed(uint id, uint reason);

  public slots:
    void AddNotification(const QString& app, const QString& id, const QVariantMap& data, const QDBusMessage& request);
    void RemoveNotification(const QString& app, const QString& id, const QDBusMessage& request);
  signals:
    void ActionInvoked(const QString& app, const QString& id, const QString& action, const QVariantList& parameters);

  private:
    struct Action {
        QString name;
        QVariant target;
    };
    struct Entry {
        QString app, id, sender;
        QHash<QString, Action> actions;
    };
    NotificationServer& server;
    QDBusServiceWatcher watcher;
    bool registered = false;
    QHash<uint, Entry> entries;
    QList<uint> recent;
    bool authorized(const QDBusMessage& request) const;
    uint lookup(const QString& app, const QString& id) const;
};
