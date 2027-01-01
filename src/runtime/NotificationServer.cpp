// SPDX-License-Identifier: MIT
#include "runtime/NotificationServer.hpp"
#include "runtime/DesktopStatus.hpp"
#include <QDBusAbstractAdaptor>
#include <QDBusConnectionInterface>
#include <QFileInfo>
#include <QSettings>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrl>
#include <utility>

namespace {
constexpr auto service = "org.freedesktop.Notifications";
constexpr auto path = "/org/freedesktop/Notifications";

// Use the same directed watcher calls as Plasma so sibling panels never
// need to monitor unrelated session traffic or create duplicate banners.
class WatcherAdaptor final : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.NotificationManager")
  public:
    explicit WatcherAdaptor(NotificationServer* server) : QDBusAbstractAdaptor(server) {}
  public slots:
    void RegisterWatcher(const QDBusMessage& request) {
        static_cast<NotificationServer*>(parent())->watch(request.service());
    }
};

class ControlsAdaptor final : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.akpt.NotificationControls")
    NotificationServer* server;
  public:
    explicit ControlsAdaptor(NotificationServer* target) : QDBusAbstractAdaptor(target), server(target) {}
  public slots:
    void Invoke(uint id, const QString& key, const QDBusMessage& request) {
        if (server->isPeer(request.service()))
            server->invoke(id, key);
    }
    void TestSound(const QDBusMessage& request) {
        if (server->isPeer(request.service()))
            server->testSound();
    }
    void Preferences(bool quiet, bool sounds, bool systemChannel, const QDBusMessage& request) {
        if (server->isPeer(request.service()))
            server->preferences(quiet, sounds, systemChannel);
    }
};
}

NotificationServer::NotificationServer(NotificationFeed& target) : feed(target), portal(*this) {
    new WatcherAdaptor(this);
    new ControlsAdaptor(this);
    sound.setStandardOutputFile(QProcess::nullDevice());
    sound.setStandardErrorFile(QProcess::nullDevice());
    connect(&sound, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        if (code != 0 || status != QProcess::NormalExit)
            startNextSoundPlayer();
        else
            soundPlayers.clear();
    });
    connect(&sound, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            startNextSoundPlayer();
    });
    peers.setConnection(QDBusConnection::sessionBus());
    peers.setWatchMode(QDBusServiceWatcher::WatchForUnregistration);
    connect(&peers, &QDBusServiceWatcher::serviceUnregistered, this,
            [this](const QString& sender) { peers.removeWatchedService(sender); });
}

NotificationServer::~NotificationServer() {
    release();
}

bool NotificationServer::claim() {
    if (serving)
        return true;
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected() || !bus.registerObject(path, this, QDBusConnection::ExportAllSlots |
            QDBusConnection::ExportAllSignals | QDBusConnection::ExportAdaptors))
        return false;
    using Bus = QDBusConnectionInterface;
    const auto reply = bus.interface()->registerService(service, Bus::DontQueueService, Bus::AllowReplacement);
    serving = reply.isValid() && reply.value() == Bus::ServiceRegistered;
    if (!serving) {
        bus.unregisterObject(path);
    } else {
        portal.start();
        QSettings settings("AKPT", "Tray");
        feed.quiet = quiet = settings.value("notifications/quiet", false).toBool();
        feed.systemChannel = settings.value("notifications/systemChannel", false).toBool();
        feed.sounds = sounds = settings.value("notifications/sounds", true).toBool();
    }
    return serving;
}

void NotificationServer::release() {
    if (!serving)
        return;
    serving = false;
    portal.stop();
    stopSound();
    auto bus = QDBusConnection::sessionBus();
    bus.unregisterObject(path);
    bus.unregisterService(service);
    peers.setWatchedServices({});
    for (auto alert : std::as_const(alerts))
        delete alert.timer;
    alerts.clear();
    order.clear();
}

void NotificationServer::watch(const QString& sender) {
    if (!serving || !sender.startsWith(':'))
        return;
    // Registration grants access to messages and action dispatch. Accept
    // sibling AKPT processes only, using the bus identity rather than an
    // application-supplied name. The service watcher removes departed peers.
    if (!isPeer(sender)) {
        const auto pid = QDBusConnection::sessionBus().interface()->servicePid(sender);
        if (!pid.isValid() || !pid.value())
            return;
        const QFileInfo executable(QStringLiteral("/proc/%1/exe").arg(pid.value()));
        const auto own = QFileInfo("/proc/self/exe").canonicalFilePath();
        if (own.isEmpty() || executable.canonicalFilePath() != own)
            return;
        peers.addWatchedService(sender);
    }
    sendPreferences(sender);
}

void NotificationServer::forward(const QString& method, const QVariantList& arguments) {
    for (const auto& peer : peers.watchedServices()) {
        auto msg = QDBusMessage::createMethodCall(peer, "/NotificationWatcher", "org.kde.NotificationWatcher", method);
        msg.setArguments(arguments);
        QDBusConnection::sessionBus().send(msg);
    }
}

QStringList NotificationServer::GetCapabilities() const {
    QStringList capabilities{"body", "actions"};
    if (!QStandardPaths::findExecutable("canberra-gtk-play").isEmpty() ||
        !QStandardPaths::findExecutable("pw-play").isEmpty())
        capabilities.append("sound");
    return capabilities;
}

QString NotificationServer::GetServerInformation(QString& vendor, QString& version, QString& spec) const {
    vendor = "Another KDE Plasma Taskbar";
    version = AKPT_VERSION;
    spec = "1.2";
    return "AKPT";
}

uint NotificationServer::Notify(const QString& app, uint replaces, const QString&, const QString& summary,
                                const QString& body, const QStringList& actions, const QVariantMap& hints, int timeout,
                                const QDBusMessage& request) {
    if (!serving)
        return 0;
    if (!alerts.contains(replaces) || alerts.value(replaces).sender != request.service())
        replaces = 0;
    uint id = replaces;
    if (!id) {
        if (order.size() >= 100)
            finish(order.last(), 1);
        do {
            id = ++sequence;
        } while (!id || alerts.contains(id));
        auto* timer = new QTimer(this);
        timer->setSingleShot(true);
        timer->setTimerType(Qt::PreciseTimer);
        connect(timer, &QTimer::timeout, this, [this, id] { finish(id, 1); });
        alerts.insert(id, {request.service(), timer, {}});
    }
    order.removeOne(id);
    order.prepend(id);
    auto& alert = alerts[id];
    alert.keys.clear();
    alert.resident = hints.value("resident").toBool();
    alert.silent = quiet;
    QStringList buttons;
    for (int i = 0; i + 1 < actions.size() && buttons.size() < 16; i += 2) {
        const auto& key = actions[i];
        if (key.isEmpty() || key.size() > 256 || alert.keys.contains(key))
            continue;
        alert.keys.append(key);
        const auto label = actions[i + 1].trimmed().left(100);
        buttons << key << (label.isEmpty() ? QStringLiteral("Open") : label);
    }
    auto* timer = alert.timer;
    timer->stop();
    if (timeout < 0)
        timeout = hints.value("urgency").toInt() == 2 ? 0 : 6000;
    if (timeout > 0)
        timer->start(timeout);
    if (!replaces && !quiet && sounds && !hints.value("suppress-sound").toBool())
        playSound(hints);
    feed.receive(id, app, replaces, summary, body, hints, buttons);
    // Only forward metadata used by the bell. Hints can include large
    // bitmap payloads and app-private data unrelated to notification history.
    QVariantMap metadata;
    for (const auto* key : {"desktop-entry", "transient", "urgency", "category", "x-kde-eventId", "x-kde-urls"})
        if (hints.contains(key))
            metadata.insert(key, hints.value(key));
    forward("Notify", {id, app.left(120), replaces, QString(), summary.left(320), body.left(4096),
                       buttons, metadata, timeout});
    return id;
}

void NotificationServer::sendPreferences(const QString& recipient) {
    auto msg = QDBusMessage::createMethodCall(recipient, "/NotificationWatcher",
                                               "org.kde.NotificationWatcher", "AKPTPreferences");
    msg << quiet << sounds << feed.systemChannel;
    QDBusConnection::sessionBus().send(msg);
}

void NotificationServer::testSound() {
    if (serving && sounds && !quiet)
        playSound({});
}

void NotificationServer::preferences(bool quietMode, bool playSounds, bool systemChannel) {
    if (!serving)
        return;
    feed.quiet = quiet = quietMode;
    feed.sounds = sounds = playSounds;
    feed.systemChannel = systemChannel;
    QSettings settings("AKPT", "Tray");
    settings.setValue("notifications/quiet", quiet);
    settings.setValue("notifications/sounds", sounds);
    settings.setValue("notifications/systemChannel", systemChannel);
    settings.sync();
    if (quiet)
        for (auto& alert : alerts)
            alert.silent = true; // Leaving DND must not replay old banners.
    if (quiet || !sounds)
        stopSound();
    for (const auto& peer : peers.watchedServices())
        sendPreferences(peer);
    emit feed.changed();
}

void NotificationServer::invoke(uint id, const QString& key) {
    const auto alert = alerts.value(id);
    if (!serving || !alert.keys.contains(key))
        return;
    if (portal.invoke(id, key)) {
        finish(id, 2);
        return;
    }
    // Action identifiers are opaque. Only the sending application interprets them.
    auto msg = QDBusMessage::createTargetedSignal(alert.sender, path, service, "ActionInvoked");
    msg << id << key;
    QDBusConnection::sessionBus().send(msg);
    if (!alert.resident)
        finish(id, 2);
}

void NotificationServer::playSound(const QVariantMap& hints) {
    if (sound.state() != QProcess::NotRunning)
        return;
    QString file = hints.value("sound-file").toString();
    if (file.startsWith("file:"))
        file = QUrl(file).toLocalFile();
    if (!file.isEmpty()) {
        // Never pass a URI, option, device or pipe to an audio helper.
        const QFileInfo info(file);
        if (!info.isAbsolute() || !info.isFile() || !info.isReadable() || info.size() > 8 * 1024 * 1024 ||
            !QStringList{"wav", "ogg", "oga", "flac"}.contains(info.suffix().toLower()))
            return;
        file = info.canonicalFilePath();
        if (file.isEmpty())
            return;
    }
    const auto name = hints.value("sound-name", "message-new-instant").toString();
    static const QRegularExpression validName("^[A-Za-z0-9_-]{1,96}$");
    if (file.isEmpty() && !validName.match(name).hasMatch())
        return;
    const bool defaultTone = file.isEmpty() && !hints.contains("sound-name");
    auto clip = file;
    if (defaultTone)
        clip = QStandardPaths::locate(QStandardPaths::GenericDataLocation, "sounds/ocean/stereo/" + name + ".oga");
    if (clip.isEmpty()) {
        for (const auto* suffix : {".oga", ".ogg", ".wav"}) {
            clip = QStandardPaths::locate(QStandardPaths::GenericDataLocation,
                                          "sounds/freedesktop/stereo/" + name + suffix);
            if (!clip.isEmpty())
                break;
        }
    }
    // Keep retries on the selected channel, including when the theme helper
    // is the only player. Standard audio uses pw-play's ordinary media role.
    soundPlayers.clear();
    const auto canberra = QStandardPaths::findExecutable("canberra-gtk-play");
    const auto pipewire = QStandardPaths::findExecutable("pw-play");
    if (!canberra.isEmpty()) {
        const auto selected = defaultTone ? clip : file;
        soundPlayers.append(QStringList{canberra, selected.isEmpty() ? "--id=" + name : "--file=" + selected,
                                        feed.systemChannel ? "--property=media.role=event" : "--property=media.role=music"});
    }
    if (!clip.isEmpty() && !pipewire.isEmpty()) {
        QStringList command{pipewire};
        if (feed.systemChannel)
            command << "--media-role" << "Notification";
        command << clip;
        if (defaultTone)
            soundPlayers.prepend(command);
        else
            soundPlayers.append(command);
    }
    startNextSoundPlayer();
}

void NotificationServer::startNextSoundPlayer() {
    if (soundPlayers.isEmpty() || !serving || quiet || !sounds)
        return;
    auto command = soundPlayers.takeFirst();
    const auto player = command.takeFirst();
    sound.start(player, command);
}

void NotificationServer::stopSound() {
    // An intentional stop also emits finished(). Cancel the retry first.
    soundPlayers.clear();
    if (sound.state() != QProcess::NotRunning)
        sound.kill();
}

void NotificationServer::CloseNotification(uint id, const QDBusMessage& request) {
    if (alerts.contains(id) && alerts.value(id).sender == request.service())
        finish(id, 3);
}

void NotificationServer::finish(uint id, uint reason) {
    const bool fromPortal = portal.closed(id, reason);
    if (!alerts.contains(id)) {
        if (fromPortal && reason != 1) {
            feed.closed(id, reason);
            forward("NotificationClosed", {id, reason});
        }
        return;
    }
    auto* timer = alerts.take(id).timer;
    timer->stop();
    timer->deleteLater();
    order.removeOne(id);
    feed.closed(id, reason);
    forward("NotificationClosed", {id, reason});
    if (!fromPortal)
        emit NotificationClosed(id, reason);
}

QVariantList NotificationServer::banners() const {
    QVariantList result;
    if (quiet || alerts.isEmpty())
        return result;
    for (const auto& item : feed.history()) {
        auto row = item.toMap();
        const auto id = row.value("id").toLongLong();
        const auto alert = alerts.constFind(uint(id));
        if (id <= 0 || alert == alerts.cend() || alert->silent)
            continue;
        // A stack change rebuilds delegates. Resume from the expiry timer
        // so an older banner doesn't restart its countdown.
        if (alert->timer->isActive()) {
            row["durationMs"] = alert->timer->interval();
            row["remainingMs"] = alert->timer->remainingTime();
        }
        result.append(row);
        if (result.size() == 3)
            break;
    }
    return result;
}

#include "NotificationServer.moc"
