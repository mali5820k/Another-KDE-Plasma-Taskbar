// SPDX-License-Identifier: MIT
#pragma once
#include "runtime/FileWatch.hpp"
#include <QDateTime>
#include <QDBusContext>
#include <QDBusServiceWatcher>
#include <QProcess>
#include <QTimer>
#include <QVariantMap>

// Session history only. Never persist or log notification contents.
class NotificationFeed final : public QObject, protected QDBusContext {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.NotificationWatcher")
  public:
    void start();
    QVariantList history() const;
    void dismiss(qint64 id);
    QString editCapture(qint64 id) const;
    void clear();
    bool available = false;
  signals:
    void changed();
  public slots:
    Q_NOREPLY void Notify(uint id, const QString& app, uint, const QString&, const QString&, const QString&,
                          const QStringList&, const QVariantMap&, int);
    Q_NOREPLY void CloseNotification(uint id);
    Q_NOREPLY void NotificationClosed(uint id, uint);

  private:
    Q_SLOT void screenshotTaken(const QString& fileName);
    QDBusServiceWatcher service;
    // Negative keys never collide with notification-server IDs.
    qint64 nextCapture = -1;
    QString owner;
    struct Notice {
        qint64 id;
        QVariantMap content;
        QDateTime received;
        bool transient;
        QString capturePath;
    };
    QList<Notice> notices;
    void subscribe(const QString&);
};

class DesktopStatus final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringList excluded READ excluded NOTIFY placementChanged)
    Q_PROPERTY(QStringList collapsed READ collapsed NOTIFY placementChanged)
    Q_PROPERTY(QStringList itemOrder READ itemOrder NOTIFY placementChanged)
    Q_PROPERTY(QStringList promoted READ promoted NOTIFY placementChanged)
    Q_PROPERTY(QVariantMap state READ state NOTIFY changed)
    Q_PROPERTY(QVariantMap launcherCounts READ launcherCounts NOTIFY launcherCountsChanged)
    Q_PROPERTY(QVariantList notices READ notices NOTIFY noticesChanged)
  public:
    explicit DesktopStatus(QObject* parent = nullptr);
    ~DesktopStatus() override;
    QStringList itemOrder() const { return order; }
    Q_INVOKABLE void reorder(QStringList ids);
    QStringList promoted() const { return preferred; }
    QStringList excluded() const { return omitted; }
    Q_INVOKABLE void excludeApp(QString id, bool exclude) { updatePlacement({}, id, exclude, true); }
    QStringList collapsed() const { return hidden; }
    Q_INVOKABLE void setTrayPlacement(QString id, QString visibilityId, QString destination);
    Q_INVOKABLE void collapse(QString id, bool value);
    Q_INVOKABLE void place(QStringList ids, QString id, bool hide);
    void setAudioBadges(bool enabled);
    void setPanel(const QString& panel, const QStringList& peers = {});
    void start();
    QVariantMap state() const { return data; }
    QVariantMap launcherCounts() const;
    QVariantList notices() const { return feed.history(); }
    Q_INVOKABLE QString editCapture(qint64 id) const { return feed.editCapture(id); }
    Q_INVOKABLE void dismissNotice(qint64 id) { feed.dismiss(id); }
    Q_INVOKABLE void clearNotices() { feed.clear(); }
    void startNotifications() { feed.start(); }
    Q_INVOKABLE void view(const QString& section);
    Q_INVOKABLE void audio(const QString& kind, int index, const QString& operation, int value = 0);
    Q_INVOKABLE void connectNetwork(const QString& accessPoint);
    Q_INVOKABLE void joinPersonal(const QString& path, const QString& name, const QString& security, const QString& password);
    Q_INVOKABLE QVariantList wifiCounters(const QString& path) const;
    Q_INVOKABLE void disconnectWifi(const QString& path);
    Q_INVOKABLE void setPowerProfile(const QString& profile);
    Q_INVOKABLE void wireless(bool enabled);
    Q_INVOKABLE void radio(const QString& option);
    Q_INVOKABLE void brightness(int percent);
    Q_INVOKABLE void rescan();
    Q_INVOKABLE void showClipboardHistory();
    Q_INVOKABLE void refreshSessionActions();
    Q_INVOKABLE void requestSessionAction(const QString& action);
  signals:
    void passwordRequested(const QString& path, const QString& name, const QString& security);
    void launcherCountsChanged();
    void noticesChanged();
    void placementChanged();
    void clipboardUnavailable();
    void sessionResult(const QString& error);
    void changed();
  private slots:
    void launcherUpdate(const QString&, const QVariantMap&, const QDBusMessage&);
    void onNetworkChange(const QString&, const QVariantMap&, const QStringList&);
    void readProfiles();
    void readBrightness();
    void readBluetooth();

  private:
    struct LauncherBadge {
        QString owner;
        int count = 0;
        bool visible = false;
    };
    QMap<QString, LauncherBadge> badges;
    QDBusServiceWatcher launcherOwners;
    QDBusServiceWatcher clipboardService;
    QStringList hidden, preferred, order, omitted;
    void updatePlacement(QStringList ids, QString id, bool hide, bool exclusion, QString restoreId = {});
    QStringList placementKeys;
    FileWatch placementWatch;
    void reloadPlacement();
    NotificationFeed feed;
    QVariantMap data;
    QString page, adapter, hotspotUuid;
    QDBusServiceWatcher bluez;
    int bluetoothGeneration = 0;
    void readRadios(int generation);
    QProcess events;
    QTimer audioRefresh, networkRefresh, connectionDeadline;
    int audioGeneration = 0, networkGeneration = 0, brightnessMax = 0, brightnessMin = 0;
    bool audioBadges = false;
    bool enabled = false;
    void set(const QString&, const QVariant&);
    void refreshAudio();
    int profileGeneration = 0;
    void activateNetwork(const QVariantMap& ap, const QString& password);
    void refreshNetwork();
    void run(QString program, QStringList args, std::function<void(bool, QByteArray)> callback);
};
