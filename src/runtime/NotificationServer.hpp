// SPDX-License-Identifier: MIT
#pragma once
#include "runtime/NotificationPortal.hpp"
#include <QDBusMessage>
#include <QDBusServiceWatcher>
#include <QTimer>
#include <QProcess>
#include <QVariantMap>

class NotificationFeed;

// Only the elected panel exports this object. D-Bus arbitrates simultaneous
// starts and lets Plasma replace us without restarting either process.
class NotificationServer final : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.Notifications")
  public:
    explicit NotificationServer(NotificationFeed& feed);
    ~NotificationServer() override;
    bool claim();
    void release();
    bool active() const { return serving; }
    void watch(const QString& sender);
    void invoke(uint id, const QString& key);
    void preferences(bool quiet, bool sounds, bool systemChannel);
    void testSound();
    bool isPeer(const QString& name) const { return peers.watchedServices().contains(name); }
    void finish(uint id, uint reason);
    QVariantList banners() const;

  public slots:
    QStringList GetCapabilities() const;
    QString GetServerInformation(QString& vendor, QString& version, QString& spec) const;
    uint Notify(const QString& app, uint replaces, const QString& icon, const QString& summary,
                const QString& body, const QStringList& actions, const QVariantMap& hints, int timeout,
                const QDBusMessage& request);
    void CloseNotification(uint id, const QDBusMessage& request);
  signals:
    void ActionInvoked(uint id, const QString& key);
    void NotificationClosed(uint id, uint reason);
  private:
    void playSound(const QVariantMap& hints);
    void startNextSoundPlayer();
    void stopSound();
    void sendPreferences(const QString& recipient);
    void forward(const QString& method, const QVariantList& arguments);
    struct Alert {
        QString sender;
        QTimer* timer;
        QStringList keys;
        bool resident = false;
        bool silent = false;
    };
    NotificationFeed& feed;
    NotificationPortal portal;
    QDBusServiceWatcher peers;
    QProcess sound;
    QList<QStringList> soundPlayers;
    bool serving = false;
    bool quiet = false;
    bool sounds = true;
    uint sequence = 0;
    QList<uint> order;
    QHash<uint, Alert> alerts;
};
