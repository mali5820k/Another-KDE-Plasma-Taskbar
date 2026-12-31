// SPDX-License-Identifier: MIT
#include "runtime/DesktopStatus.hpp"
#include <QCoreApplication>
#include <QJsonDocument>
#include <QImage>
#include <QUrl>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusVariant>

using Properties = QMap<QString, QVariantMap>;
using ObjectTree = QMap<QDBusObjectPath, Properties>;
class ClipboardFixture final : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.klipper.klipper")
  public:
    int opens = 0;
  public slots:
    void showKlipperPopupMenu() { ++opens; }
};

class ProfilesFixture : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.UPower.PowerProfiles")
    Q_PROPERTY(QString ActiveProfile MEMBER active)
    Q_PROPERTY(QList<QVariantMap> Profiles READ profiles)
  public:
    QString active = "balanced";
    QList<QVariantMap> profiles() const {
        return {{{"Profile", "balanced"}}, {{"Profile", "power-saver"}}};
    }
};

class WifiFixture : public QObject, protected QDBusContext {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.NetworkManager")
  public:
    bool received = false;
  public slots:
    QDBusObjectPath GetDeviceByIpIface(const QString&) { return QDBusObjectPath("/fixture/device"); }
    void ActivateConnection(QDBusObjectPath, QDBusObjectPath, QDBusObjectPath) {
        sendErrorReply("org.freedesktop.NetworkManager.UnknownConnection", "No saved profile");
    }
    void AddAndActivateConnection(Properties settings, QDBusObjectPath, QDBusObjectPath ap) {
        const auto security = settings["802-11-wireless-security"];
        received = ap.path().endsWith("/14") && security["key-mgmt"] == "sae" &&
                   security["psk"] == "example-pass" && settings["802-11-wireless"]["ssid"].toByteArray() == "Lab";
        sendErrorReply("org.freedesktop.NetworkManager.Failed", "Fixture finished");
    }
};

class LockFixture : public QObject, protected QDBusContext {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.ScreenSaver")
  public:
    int locks = 0;
    bool reject = false;
  public slots:
    void Lock() {
        if (reject) sendErrorReply(QDBusError::Failed, "Cannot lock");
        else ++locks;
    }
};
class SeatFixture : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.DisplayManager.Seat")
    Q_PROPERTY(bool CanSwitch MEMBER allowed)
  public:
    bool allowed = true;
    int switches = 0;
  public slots:
    void SwitchToGreeter() { ++switches; }
};
class LoginFixture : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.login1.Manager")
  public:
    bool suspended = false;
  public slots:
    QString CanSuspend() { return "challenge"; }
    QString CanHibernate() { return "no"; }
    void Suspend(bool interactive) { suspended = interactive; }
};
class PromptFixture : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.LogoutPrompt")
  public:
    QStringList calls;
  public slots:
    void promptLogout() { calls.append("logout"); }
    void promptReboot() { calls.append("restart"); }
    void promptShutDown() { calls.append("shutdown"); }
};
class RadioFixture : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.DBus.ObjectManager")
  public:
    bool powered = false;
  public slots:
    ObjectTree GetManagedObjects() {
        return {{QDBusObjectPath("/org/bluez/hci7"), {{"org.bluez.Adapter1", {{"Powered", powered}}}}}};
    }
};
class AdapterFixture : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.bluez.Adapter1")
    Q_PROPERTY(bool Powered READ powered WRITE setPowered)
  public:
    RadioFixture radio;
    bool powered() const { return radio.powered; }
    void setPowered(bool power) { radio.powered = power; }
};
class WatcherFixture : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.NotificationManager")
  public slots:
    void RegisterWatcher() {}
};

#include <QElapsedTimer>
#include <QFile>
#include <QTemporaryDir>
#include <QThread>
#include <signal.h>

int main(int argc, char** argv) {
    if (!qEnvironmentVariableIsSet("AKPT_PRIVATE_STATUS_BUS"))
        return 77;
    qputenv("DBUS_SYSTEM_BUS_ADDRESS", qgetenv("DBUS_SESSION_BUS_ADDRESS"));
    QCoreApplication app(argc, argv);
    qDBusRegisterMetaType<Properties>();
    qDBusRegisterMetaType<ObjectTree>();
    auto fixtureBus = QDBusConnection::connectToBus(QDBusConnection::SessionBus, "fixture");
    // Only issue requests after the private bus owns the session services.
    LockFixture locker;
    SeatFixture seat;
    qputenv("XDG_SEAT_PATH", "/org/freedesktop/DisplayManager/Seat7");
    if (!fixtureBus.registerService("org.freedesktop.ScreenSaver") ||
        !fixtureBus.registerObject("/ScreenSaver", &locker, QDBusConnection::ExportAllSlots) ||
        !fixtureBus.registerService("org.freedesktop.DisplayManager") ||
        !fixtureBus.registerObject(qEnvironmentVariable("XDG_SEAT_PATH"), &seat,
            QDBusConnection::ExportAllProperties | QDBusConnection::ExportAllSlots))
        return 54;
    LoginFixture login;
    PromptFixture prompt;
    if (!fixtureBus.registerService("org.freedesktop.login1") ||
        !fixtureBus.registerObject("/org/freedesktop/login1", &login, QDBusConnection::ExportAllSlots) ||
        !fixtureBus.registerService("org.kde.LogoutPrompt") ||
        !fixtureBus.registerObject("/LogoutPrompt", &prompt, QDBusConnection::ExportAllSlots))
        return 15;
    ProfilesFixture profiles;
    WifiFixture wifi;
    qDBusRegisterMetaType<QList<QVariantMap>>();
    if (!fixtureBus.registerService("org.freedesktop.UPower.PowerProfiles") ||
        !fixtureBus.registerObject("/org/freedesktop/UPower/PowerProfiles", &profiles, QDBusConnection::ExportAllProperties) ||
        !fixtureBus.registerService("org.freedesktop.NetworkManager") ||
        !fixtureBus.registerObject("/org/freedesktop/NetworkManager", &wifi, QDBusConnection::ExportAllSlots))
        return 32;
    AdapterFixture adapter;
    WatcherFixture watcher;
    if (!fixtureBus.registerService("org.bluez") ||
        !fixtureBus.registerObject("/", &adapter.radio, QDBusConnection::ExportAllSlots) ||
        !fixtureBus.registerObject("/org/bluez/hci7", &adapter, QDBusConnection::ExportAllProperties) ||
        !fixtureBus.registerService("org.freedesktop.Notifications") ||
        !fixtureBus.registerObject("/org/freedesktop/Notifications", &watcher,
                                   QDBusConnection::ExportAllSlots))
        return 8;
    auto send = [&](QString method, QVariantList args) {
        auto msg =
            QDBusMessage::createMethodCall(QDBusConnection::sessionBus().baseService(),
                                           "/NotificationWatcher", "org.kde.NotificationWatcher", method);
        msg.setArguments(args);
        fixtureBus.send(msg);
    };
    auto wait = [](auto ready) {
        QElapsedTimer timer;
        timer.start();
        while (!ready() && timer.elapsed() < 2000) {
            QCoreApplication::processEvents();
            QThread::msleep(5);
        }
        return ready();
    };
    QTemporaryDir dir;
    if (!dir.isValid())
        return 1;
    qputenv("PATH", dir.path().toUtf8());
    qputenv("XDG_CONFIG_HOME", dir.path().toUtf8());
    qputenv("STATUS_PID", dir.filePath("pid").toUtf8());
    auto fixture = [&](const QString& name, const QByteArray& code) {
        QFile file(dir.filePath(name));
        return file.open(QIODevice::WriteOnly) && file.write("#!/bin/sh\n" + code) > 0 &&
               file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    };
    if (!fixture("wpctl", "echo 'Volume: 0.42 [MUTED]'") ||
        !fixture("nmcli",
                 R"(echo ':89:/org/freedesktop/NetworkManager/AccessPoint/11:wlan0:WPA2:Test:Network'
echo '*:73:/org/freedesktop/NetworkManager/AccessPoint/12:wlan0:WPA2:Test:Network'
echo ':37:/org/freedesktop/NetworkManager/AccessPoint/14:wlan0:WPA3:Lab'
echo ':57:/org/freedesktop/NetworkManager/AccessPoint/13:wlan0::Guest')") ||
        !fixture("pactl", R"(if [ "$1" = subscribe ]; then echo $$ >"$STATUS_PID"; exec /usr/bin/sleep 60; fi
if [ "$2" = info ]; then echo '{"default_sink_name":"speakers","default_source_name":"mic"}'; exit 0; fi
if [ "$3" = sink-inputs ]; then
echo '[{"properties":{"application.process.id":"40000001","application.id":"Org.Player.desktop"},"mute":false},
       {"properties":{"application.process.id":"40000001"},"mute":true},
       {"properties":{"application.id":"Org.Muted"},"mute":true},
       {"properties":{"application.id":"Org.Paused"},"corked":true}]'
exit 0
fi
echo '[{"index":42,"name":"speakers","description":"Fixture","volume":{"front":{"value":32768}},"mute":false}]')"))
        return 2;
    qint64 pid = 0;
    {
        ClipboardFixture clipboard;
        if (!fixtureBus.registerService("org.kde.klipper") ||
            !fixtureBus.registerObject("/klipper", &clipboard, QDBusConnection::ExportAllSlots))
            return 51;
        DesktopStatus status;
        status.showClipboardHistory();
        if (!wait([&] { return clipboard.opens == 1; }))
            return 52;
        status.setPanel("test");
        status.setAudioBadges(true);
        status.start();
        if (!status.state()["clipboardAvailable"].toBool() ||
            !fixtureBus.unregisterService("org.kde.klipper") ||
            !wait([&] { return !status.state()["clipboardAvailable"].toBool(); }) ||
            !fixtureBus.registerService("org.kde.klipper") ||
            !wait([&] { return status.state()["clipboardAvailable"].toBool(); }))
            return 53;
        if (!wait([&] {
            return status.state()["audioTasks"].toMap() ==
                   QVariantMap{{"pid:40000001", 2}, {"app:org.player", 2}, {"app:org.muted", 1}};
        }))
            return 25;
        status.setAudioBadges(false);
        if (!status.state()["audioTasks"].toMap().isEmpty())
            return 26;
        status.refreshSessionActions();
        if (!wait([&] { return status.state()["switchUser"].toBool() && status.state()["sleep"].toBool() && status.state().contains("hibernate"); }) ||
            status.state()["hibernate"].toBool())
            return 16;
        int refused = 0;
        QObject::connect(&status, &DesktopStatus::sessionResult, &status, [&](const QString& error) {
            if (!error.isEmpty()) ++refused;
        });
        for (const auto action : {"logout", "restart", "shutdown", "sleep", "hibernate", "unknown"})
            status.requestSessionAction(action);
        if (!wait([&] { return login.suspended && prompt.calls.size() == 3; }) ||
            prompt.calls != QStringList{"logout", "restart", "shutdown"} || refused != 2)
            return 17;
        status.requestSessionAction("lock");
        if (!wait([&] { return locker.locks == 1; }) || seat.switches) return 55;
        status.requestSessionAction("switchUser");
        if (!wait([&] { return seat.switches == 1; }) || locker.locks != 2) return 56;
        locker.reject = true;
        status.requestSessionAction("switchUser");
        if (!wait([&] { return refused == 3; }) || seat.switches != 1) return 57;
        status.view("sound");
        status.reorder({"sound", "network", "example.passive"});
        status.reorder({"example.passive", "sound"});
        status.reorder({"sound", "sound"});
        status.collapse("sound", false);
        status.collapse("sound", true);
        status.collapse("example.passive", true);
        status.collapse("example.passive", false);
        if (status.collapsed() != QStringList{"sound"})
            return 3;
        QElapsedTimer elapsed;
        elapsed.start();
        while (elapsed.elapsed() < 3000) {
            QCoreApplication::processEvents();
            auto state = status.state();
            if (state.value("volume") == 42 && state.value("muted").toBool() &&
                state.value("wifiName") == "Test:Network" && state.value("strength") == 73 &&
                state.value("defaultSink") == "speakers" && state.value("defaultSource") == "mic" &&
                state.value("sinks").toList().value(0).toMap().value("volume") == 50)
                break;
            QThread::msleep(10);
        }
        if (elapsed.elapsed() >= 3000)
            return 4;
        const auto points = status.state()["accessPoints"].toList();
        if (points.size() != 3 || !points.first().toMap()["locked"].toBool() ||
            !points.first().toMap()["active"].toBool() || points.last().toMap()["locked"].toBool())
            return 31;
        if (!status.state()["bluetoothAvailable"].toBool() || status.state()["bluetooth"].toBool())
            return 27;
        status.view("power");
        if (!wait([&] { return status.state()["profile"] == "balanced" &&
                               status.state()["profiles"].toStringList().size() == 2; }))
            return 33;
        status.setPowerProfile("unsupported");
        status.setPowerProfile("power-saver");
        if (!wait([&] { return profiles.active == "power-saver" && status.state()["profile"] == "power-saver"; }))
            return 34;
        status.view("bluetooth");
        status.radio("bluetooth");
        if (!wait([&] { return adapter.powered() && status.state()["bluetooth"].toBool(); }))
            return 28;
        status.radio("bluetooth");
        if (!wait([&] { return !adapter.powered() && !status.state()["bluetooth"].toBool(); }))
            return 29;
        status.view("network");
        if (!wait([&] {
                return status.state()["bluetoothAvailable"].toBool() &&
                       status.state()["notificationsAvailable"].toBool();
            }))
            return 9;
        status.radio("bluetooth");
        if (!wait([&] { return adapter.powered() && status.state()["bluetooth"].toBool(); }))
            return 10;
        bool requested = false;
        QObject::connect(&status, &DesktopStatus::passwordRequested, &status,
                         [&](QString path, QString name, QString security) {
                             requested = name == "Lab" && security == "WPA3";
                             status.joinPersonal(path, name, security, "example-pass");
                         });
        status.connectNetwork(points.at(1).toMap()["path"].toString());
        if (!wait([&] { return requested && wifi.received && !status.state()["pending"].toBool(); }) ||
            QJsonDocument::fromVariant(status.state()).toJson().contains("example-pass"))
            return 35;
        auto notify = [&](uint id, uint replaces, QString body) {
            send("Notify", {id, "Network Management", replaces, "", "Connected", body, QStringList{},
                            QVariantMap{{"desktop-entry", "org.example.Network"}}, -1});
        };
        notify(1, 0, "Home");
        notify(2, 0, "Home");
        notify(3, 0, "Office");
        if (!wait([&] {
                return status.notices().size() == 2 && status.notices().first().toMap()["body"] == "Office" &&
                       status.notices().first().toMap()["desktopId"] == "org.example.Network";
            }))
            return 11;
        notify(4, 3, "New name");
        send("CloseNotification", {1u});
        send("NotificationClosed", {2u, 2u});
        if (!wait([&] {
                return status.notices().size() == 1 && status.notices().first().toMap()["body"] == "New name";
            }))
            return 12;
        send("NotificationClosed", {4u, 1u});
        send("Notify", {5u, "Transient", 0u, "", "Short", "Do not retain", QStringList{},
                        QVariantMap{{"transient", true}}, 1000});
        send("NotificationClosed", {5u, 1u});
        notify(6, 0, "Later");
        if (!wait([&] { return status.notices().size() == 2 &&
                              status.notices().last().toMap()["id"] == 4u &&
                              status.notices().first().toMap()["id"] == 6u; }))
            return 25;
        status.dismissNotice(6);
        if (status.notices().size() != 1)
            return 26;
        status.clearNotices();
        if (!status.notices().isEmpty())
            return 27;
        send("Notify", {9u, "System", 0u, "", "Service Crash", "Example stopped", QStringList{},
                        QVariantMap{{"urgency", uchar(2)}, {"transient", true}}, 1000});
        send("CloseNotification", {9u});
        send("Notify", {10u, "Devices", 0u, "", "Device error", "Unavailable", QStringList{},
                        QVariantMap{{"category", "device.error"}, {"transient", true}}, 1000});
        send("NotificationClosed", {10u, 1u});
        notify(11, 0, "Next");
        if (!wait([&] { return status.notices().size() == 3 &&
                               status.notices().first().toMap()["id"] == 11 &&
                               status.notices().last().toMap()["critical"].toBool(); }))
            return 71;
        status.clearNotices();
        const QString badgeId = "org.example.chat.desktop";
        auto badge = [&](const QVariantMap& changes) {
            auto message = QDBusMessage::createSignal("/example", "com.canonical.Unity.LauncherEntry", "Update");
            message << "application://org.example.Chat.desktop" << changes;
            fixtureBus.send(message);
        };
        badge({{"count", qint64(4)}});
        badge({{"count-visible", true}});
        if (!wait([&] { return status.launcherCounts().value(badgeId).toInt() == 4; }))
            return 72;
        badge({{"count-visible", false}});
        if (!wait([&] { return status.launcherCounts().value(badgeId).toInt() == 0; }))
            return 73;
        // A saved capture survives ordinary notification dismissal and opens
        // through a fixed argument list even when the file name contains spaces.
        const auto shot = dir.filePath("test shot.png");
        QImage image(8, 8, QImage::Format_RGB32);
        image.fill(Qt::blue);
        if (!image.save(shot) || !fixtureBus.registerService("org.kde.Spectacle") ||
            !fixture("spectacle", R"(printf '%s\n' "$@" > "$STATUS_PID.args")"))
            return 36;
        auto capture = [&](const QString& path) {
            auto msg = QDBusMessage::createSignal("/", "org.kde.Spectacle", "ScreenshotTaken");
            msg << path;
            fixtureBus.send(msg);
        };
        capture({});
        capture(shot);
        if (!wait([&] { return status.notices().size() == 1; }))
            return 37;
        const auto id = status.notices().first().toMap()["id"].toLongLong();
        const QVariantMap hints{{"desktop-entry", "org.kde.spectacle"}, {"x-kde-eventId", "newScreenshotSaved"},
                                {"x-kde-urls", QStringList{QUrl::fromLocalFile(shot).toString()}}};
        send("Notify", {7u, "Spectacle", 0u, "", "Screenshot saved", "", QStringList{}, hints, 1000});
        notify(8, 0, "After capture");
        if (!wait([&] { return status.notices().first().toMap()["id"] == 8; }) || status.notices().size() != 2)
            return 38;
        send("NotificationClosed", {7u, 2u});
        status.clearNotices();
        if (id >= 0 || status.notices().size() != 1 || !status.editCapture(id).isEmpty())
            return 39;
        QFile args(dir.filePath("pid.args"));
        if (!wait([&] { return args.size() > 0; }) || !args.open(QIODevice::ReadOnly) ||
            args.readAll() != "--edit-existing\n" + shot.toUtf8() + "\n" || status.notices().size() != 1)
            return 40;
        if (!QFile::rename(shot, shot + ".moved") || status.editCapture(id).isEmpty())
            return 41;
        status.dismissNotice(id);
        if (!status.notices().isEmpty() || status.editCapture(id).isEmpty())
            return 42;
        QFile file(dir.filePath("pid"));
        if (!file.open(QIODevice::ReadOnly) || (pid = file.readAll().trimmed().toLongLong()) <= 1)
            return 5;
    }
    if (kill(pid, 0) == 0)
        return 6;
    // Exercise the shared watcher on atomic saves, including reverse edits,
    // opting out, a new clone, and a panel that was stopped during the drop.
    DesktopStatus left, right, local;
    left.setPanel("left", {"right", "stopped"});
    right.setPanel("right", {"left", "stopped"});
    local.setPanel("local");
    left.reorder({"network", "sound", "passive"});
    if (!wait([&] { return right.itemOrder() == QStringList{"network", "sound", "passive"}; }))
        return 19;
    right.collapse("sound", true);
    if (!wait([&] { return left.collapsed() == QStringList{"sound"}; }))
        return 20;
    left.excludeApp("app/instance", true);
    if (!wait([&] { return right.excluded().contains("app/instance"); }) || !local.excluded().isEmpty())
        return 30;
    right.excludeApp("app/instance", false);
    if (!wait([&] { return left.excluded().isEmpty(); }))
        return 31;
    DesktopStatus clone;
    clone.setPanel("clone", {"left"});
    if (clone.collapsed() != left.collapsed() || clone.itemOrder() != left.itemOrder())
        return 21;
    int updates = 0;
    QObject::connect(&right, &DesktopStatus::placementChanged, &right, [&] { ++updates; });
    left.place({"sound", "network"}, "sound", false);
    if (!wait([&] { return right.promoted() == QStringList{"sound"}; }) || updates != 1 ||
        !right.collapsed().isEmpty() || right.itemOrder() != QStringList{"sound", "network", "passive"})
        return 22;
    DesktopStatus stopped;
    stopped.setPanel("stopped");
    if (stopped.promoted() != right.promoted() || stopped.itemOrder() != right.itemOrder() ||
        !local.itemOrder().isEmpty() || !local.collapsed().isEmpty())
        return 23;
    left.setPanel("left");
    right.setPanel("right");
    right.collapse("network", true);
    left.setPanel("left", {"stopped"});
    if (!left.collapsed().isEmpty())
        return 24;

    DesktopStatus restored;
    restored.setPanel("test");
    if (restored.itemOrder() != QStringList{"example.passive", "network", "sound"})
        return 18;
    if (restored.collapsed() != QStringList{"sound"} || restored.promoted() != QStringList{"example.passive"})
        return 7;
    restored.setPanel("other");
    return restored.itemOrder().isEmpty() && restored.collapsed().isEmpty() && restored.promoted().isEmpty() ? 0 : 14;
}

#include "test_desktop_status.moc"
