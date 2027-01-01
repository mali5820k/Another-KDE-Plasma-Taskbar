// SPDX-License-Identifier: MIT
#include "runtime/DesktopStatus.hpp"
#include <QDBusConnectionInterface>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSettings>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QUrl>
#include <QLockFile>
#include <QStandardPaths>
#include <QTextDocumentFragment>
#include <signal.h>
#include <sys/prctl.h>
#include <unistd.h>
namespace {
const auto klipper = "org.kde.klipper";
const auto notificationService = "org.freedesktop.Notifications";
const auto nm = "org.freedesktop.NetworkManager";
const auto nmPath = "/org/freedesktop/NetworkManager";
const auto profiles = "org.freedesktop.UPower.PowerProfiles";
const auto profilePath = "/org/freedesktop/UPower/PowerProfiles";
const auto power = "org.kde.Solid.PowerManagement";
const auto lightPath = "/org/kde/Solid/PowerManagement/Actions/BrightnessControl";
const auto lightInterface = "org.kde.Solid.PowerManagement.Actions.BrightnessControl";
using Settings = QMap<QString, QVariantMap>;
using Objects = QMap<QDBusObjectPath, Settings>;
template <class F>
void call(QObject* receiver, QDBusConnection bus, QString service, QString path, QString interface,
          QString method, QVariantList arguments, F callback, int timeout = 3000) {
    auto msg = QDBusMessage::createMethodCall(service, path, interface, method);
    msg.setAutoStartService(false);
    msg.setArguments(arguments);
    auto* watcher = new QDBusPendingCallWatcher(bus.asyncCall(msg, timeout), receiver);
    QObject::connect(watcher, &QDBusPendingCallWatcher::finished, receiver, [callback](auto* done) {
        done->deleteLater();
        callback(done->reply());
    });
}
void prepareChild(QProcess* process) {
    auto env = QProcessEnvironment::systemEnvironment();
    env.insert("LC_ALL", "C");
    process->setProcessEnvironment(env);
    const auto parent = getpid();
    // Tether status helpers to this panel. The parent can disappear between
    // fork and prctl, so verify it again after installing the death signal.
    process->setChildProcessModifier([parent] {
        if (prctl(PR_SET_PDEATHSIG, SIGKILL) != 0 || getppid() != parent)
            _exit(1);
    });
}
} // namespace
void NotificationFeed::start() {
    auto bus = QDBusConnection::sessionBus();
    if (!bus.registerObject("/NotificationWatcher", this, QDBusConnection::ExportAllSlots))
        return;
    bus.connect("org.kde.Spectacle", "/", "org.kde.Spectacle", "ScreenshotTaken",
                this, SLOT(screenshotTaken(QString)));
    started = true;
    service.setConnection(bus);
    service.addWatchedService(notificationService);
    connect(&service, &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](auto, auto, auto next) { subscribe(next); });
    subscribe(bus.interface()->serviceOwner(notificationService).value());
}
void NotificationFeed::setFallback(bool enabled) {
    if (fallback == enabled)
        return;
    fallback = enabled;
    if (!started)
        return;
    if (!enabled && server.active()) {
        server.release();
        subscribe({});
    } else if (enabled && owner.isEmpty()) {
        subscribe({});
    }
}

void NotificationFeed::subscribe(const QString& next) {
    const auto bus = QDBusConnection::sessionBus();
    if (server.active() && next != bus.baseService())
        server.release();
    QString current = next;
    if (current.isEmpty() && fallback && server.claim())
        current = bus.baseService();
    if (owner != current) {
        localControls = false;
        // Each server has its own ID namespace. Keep past messages readable
        // without letting a new owner replace them using a recycled ID.
        notices.removeIf([](const auto& n) { return n.transient && !n.content.value("critical").toBool(); });
        for (auto& notice : notices)
            if (notice.id > 0) {
                notice.id = nextCapture--;
                notice.content.remove("actions");
            }
    }
    owner = current;
    available = server.active();
    emit changed();
    if (owner.isEmpty() || available)
        return;
    call(this, QDBusConnection::sessionBus(), owner, "/org/freedesktop/Notifications",
         "org.kde.NotificationManager", "RegisterWatcher", {}, [this, next](const QDBusMessage& reply) {
             if (owner == next) {
                 available = reply.type() == QDBusMessage::ReplyMessage;
                 emit changed();
             }
         });
}
void NotificationFeed::AKPTPreferences(bool quietMode, bool playSounds, bool useSystemChannel) {
    if (!calledFromDBus() || message().service() != owner)
        return;
    localControls = true;
    quiet = quietMode;
    sounds = playSounds;
    systemChannel = useSystemChannel;
    emit changed();
}

void NotificationFeed::invoke(uint id, const QString& key) {
    if (server.active())
        server.invoke(id, key);
    else if (localControls)
        call(this, QDBusConnection::sessionBus(), owner, "/org/freedesktop/Notifications",
             "org.akpt.NotificationControls", "Invoke", {id, key}, [](const auto&) {});
}

void NotificationFeed::testSound() {
    if (server.active())
        server.testSound();
    else if (localControls)
        call(this, QDBusConnection::sessionBus(), owner, "/org/freedesktop/Notifications",
             "org.akpt.NotificationControls", "TestSound", {}, [](const auto&) {});
}

void NotificationFeed::preferences(bool quietMode, bool playSounds, bool useSystemChannel) {
    if (server.active())
        server.preferences(quietMode, playSounds, useSystemChannel);
    else if (localControls)
        call(this, QDBusConnection::sessionBus(), owner, "/org/freedesktop/Notifications",
             "org.akpt.NotificationControls", "Preferences", {quietMode, playSounds, useSystemChannel}, [](const auto&) {});
}

QVariantList NotificationFeed::history() const {
    QVariantList rows;
    QList<QVariantMap> seen;
    for (const auto& entry : notices) {
        if (entry.capturePath.isEmpty()) {
            if (seen.contains(entry.content))
                continue;
            seen.append(entry.content);
        }
        auto row = entry.content;
        row["id"] = entry.id;
        row["received"] = entry.received;
        rows.append(row);
    }
    return rows;
}

void NotificationFeed::dismiss(qint64 id) {
    for (const auto& entry : std::as_const(notices)) {
        if (entry.id != id)
            continue;
        const auto content = entry.content;
        QList<uint> closing;
        notices.removeIf([&](const auto& notice) {
            if (notice.content != content)
                return false;
            if (notice.id > 0)
                closing.append(uint(notice.id));
            return true;
        });
        for (uint key : closing)
            server.finish(key, 2);
        emit changed();
        return;
    }
}

void NotificationFeed::clear() {
    if (server.active()) {
        const auto entries = notices;
        for (const auto& n : entries)
            if (n.id > 0)
                server.finish(uint(n.id), 2);
    }
    if (notices.removeIf([](const auto& n) { return n.capturePath.isEmpty(); }))
        emit changed();
}

void NotificationFeed::screenshotTaken(const QString& fileName) {
    // Clipboard-only captures have no durable file to reopen.
    const QFileInfo file(fileName.startsWith("file:") ? QUrl(fileName).toLocalFile() : fileName);
    if (!file.isAbsolute() || !file.isFile() || !file.isReadable() || !QImageReader(file.filePath()).canRead())
        return;
    const auto path = file.absoluteFilePath();
    notices.removeIf([&](const auto& n) { return n.capturePath == path; });
    QVariantMap content{{"app", "Spectacle"}, {"summary", file.fileName()},
                        {"capture", QUrl::fromLocalFile(path)}};
    notices.prepend({nextCapture--, content, QDateTime::currentDateTime(), false, path});
    emit changed();
}

QString NotificationFeed::editCapture(qint64 id) const {
    for (const auto& notice : notices) {
        if (notice.id != id || notice.capturePath.isEmpty())
            continue;
        const QFileInfo file(notice.capturePath);
        if (!file.isFile() || !file.isReadable() || !QImageReader(file.filePath()).canRead())
            return "This screenshot was moved, deleted or is unreadable.";
        if (!QProcess::startDetached("spectacle", {"--edit-existing", file.absoluteFilePath()}))
            return "Could not start Spectacle.";
        return {};
    }
    return "Screenshot no longer available.";
}

void NotificationFeed::Notify(uint id, const QString& app, uint replaces, const QString&,
                              const QString& summary, const QString& body, const QStringList& actions,
                              const QVariantMap& hints, int) {
    if (!calledFromDBus() || message().service() != owner)
        return;
    receive(id, app, replaces, summary, body, hints, localControls ? actions : QStringList{});
}

void NotificationFeed::receive(uint id, const QString& app, uint replaces, const QString& summary,
                               const QString& body, const QVariantMap& hints, const QStringList& actions) {
    notices.removeIf([&](const auto& n) { return n.id == id || (replaces && n.id == replaces); });
    // A background save may also produce a Plasma popup. Only merge it with
    // a capture already reported by Spectacle itself, never launch a hint URL.
    if (hints.value("desktop-entry") == "org.kde.spectacle" &&
        hints.value("x-kde-eventId") == "newScreenshotSaved") {
        const auto urls = hints.value("x-kde-urls").toStringList();
        for (const auto& url : urls) {
            const auto path = QUrl(url).toLocalFile();
            if (!path.isEmpty() && std::any_of(notices.cbegin(), notices.cend(),
                                               [&](const auto& n) { return n.capturePath == path; })) {
                emit changed();
                return;
            }
        }
    }
    auto text = body.left(4096).trimmed();
    if (Qt::mightBeRichText(text))
        text = QTextDocumentFragment::fromHtml(text).toPlainText();
    QVariantMap content{{"app", app.left(120)}, {"summary", summary.left(320).trimmed()}, {"body", text}};
    QVariantList buttons;
    for (int i = 0; i + 1 < actions.size(); i += 2)
        buttons.append(QVariantMap{{"key", actions[i]}, {"label", actions[i + 1]}});
    if (!buttons.isEmpty())
        content["actions"] = buttons;
    // The desktop entry is stable across localized names and changing window titles.
    content["desktopId"] = hints.value("desktop-entry").toString().trimmed().left(512);
    // Crash reporters can revoke a popup when the reporting process
    // exits. Keep critical alerts in history until the user dismisses them.
    const auto category = hints.value("category").toString().toLower();
    const auto event = hints.value("x-kde-eventId").toString().toLower();
    content["critical"] = hints.value("urgency").toInt() == 2 ||
                          category == "error" || category.endsWith(".error") ||
                          category.endsWith(".crash") || event.contains("crash") || event.endsWith("error");
    notices.prepend({id, content, QDateTime::currentDateTime(), hints.value("transient").toBool(), {}});
    if (notices.size() > 100) {
        int ordinary = 0;
        notices.removeIf([&](const auto& n) { return n.capturePath.isEmpty() && ++ordinary > 100; });
    }
    emit changed();
}
void NotificationFeed::CloseNotification(uint id) {
    // KDE watcher calls carry only the ID of the revoked notification.
    NotificationClosed(id, 3);
}
void NotificationFeed::NotificationClosed(uint id, uint reason) {
    if (!calledFromDBus() || message().service() != owner)
        return;
    closed(id, reason);
}

void NotificationFeed::closed(uint id, uint reason) {
    // Expiration ends the popup. Keep ordinary messages until dismissed.
    const bool removed = notices.removeIf([&](const auto& n) {
            if (n.id != id || (reason != 2 && n.content.value("critical").toBool()))
                return false;
            return reason != 1 || n.transient;
        });
    bool stripped = false;
    for (auto& notice : notices)
        if (notice.id == id)
            stripped = notice.content.remove("actions") > 0;
    if (removed || stripped || server.active())
        emit changed();
}
DesktopStatus::DesktopStatus(QObject* parent) : QObject(parent) {
    launcherOwners.setConnection(QDBusConnection::sessionBus());
    launcherOwners.setWatchMode(QDBusServiceWatcher::WatchForUnregistration);
    connect(&launcherOwners, &QDBusServiceWatcher::serviceUnregistered, this, [this](const QString& owner) {
        launcherOwners.removeWatchedService(owner);
        if (badges.removeIf([&](auto it) { return it.value().owner == owner; }))
            emit launcherCountsChanged();
    });
    placementWatch.observe([this] { reloadPlacement(); });
    connectionDeadline.setSingleShot(true);
    connect(&connectionDeadline, &QTimer::timeout, this, [this] {
        set("pending", "");
        set("networkError", "Connection timed out. Check Network Settings.");
    });
    audioRefresh.setSingleShot(true);
    networkRefresh.setSingleShot(true);
    connect(&audioRefresh, &QTimer::timeout, this, &DesktopStatus::refreshAudio);
    connect(&networkRefresh, &QTimer::timeout, this, &DesktopStatus::refreshNetwork);
    connect(&feed, &NotificationFeed::changed, this, [this] {
        data["notificationControls"] = feed.serving() || feed.localControls;
        data["notificationQuiet"] = feed.quiet;
        data["notificationSounds"] = feed.sounds;
        data["notificationSystemChannel"] = feed.systemChannel;
        data["notificationFallbackActive"] = feed.serving();
        data["notificationServerPresent"] = feed.hasServer();
        data["notificationsAvailable"] = feed.available;
        emit noticesChanged();
        emit changed();
    });
}
DesktopStatus::~DesktopStatus() {
    events.disconnect(this);
    if (events.state() != QProcess::NotRunning) {
        events.kill();
        events.waitForFinished(500);
    }
    for (auto* p : findChildren<QProcess*>()) {
        p->disconnect(this);
        p->kill();
        p->waitForFinished(500);
    }
}
void DesktopStatus::set(const QString& key, const QVariant& value) {
    if (data.value(key) != value) {
        data[key] = value;
        emit changed();
    }
}
namespace {
QString trayKey(const QString& id) {
    return "collapsed/" + QString::fromLatin1(id.toUtf8().toHex());
}

// New panels inherit the first participating panel's saved placement.
// Existing panels retain their own history for absent or disconnected apps.
QString placementSource(const QSettings& settings, const QStringList& keys) {
    for (const auto& key : keys)
        if (settings.contains(key) || settings.contains(key + "/order") || settings.contains(key + "/preferred"))
            return key;
    return keys.first();
}
}

void DesktopStatus::setPanel(const QString& panel, const QStringList& peers) {
    QStringList keys{trayKey(panel)};
    for (const auto& peer : peers)
        if (peer != panel)
            keys.append(trayKey(peer));
    if (keys == placementKeys)
        return;
    placementKeys = keys;
    reloadPlacement();
}

void DesktopStatus::reloadPlacement() {
    QSettings settings("AKPT", "Tray");
    // Re-arm after atomic replacement, including the first save on a peer.
    QFileInfo path(settings.fileName());
    while (!path.exists() && path.absolutePath() != path.absoluteFilePath())
        path.setFile(path.absolutePath());
    placementWatch.setPaths({path.absoluteFilePath()});
    settings.sync();
    const auto key = placementSource(settings, placementKeys);
    auto nextOrder = settings.value(key + "/order").toStringList();
    nextOrder.removeDuplicates();
    const auto nextHidden = settings.value(key).toStringList();
    const auto nextPreferred = settings.value(key + "/preferred").toStringList();
    const auto nextOmitted = settings.value(key + "/excluded").toStringList();
    if (order == nextOrder && hidden == nextHidden && preferred == nextPreferred && omitted == nextOmitted)
        return;
    order = nextOrder;
    hidden = nextHidden;
    preferred = nextPreferred;
    omitted = nextOmitted;
    emit placementChanged();
}

void DesktopStatus::reorder(QStringList ids) {
    place(ids, {}, false);
}

void DesktopStatus::collapse(QString id, bool value) {
    place({}, id, value);
}

void DesktopStatus::place(QStringList ids, QString id, bool hide) {
    updatePlacement(ids, id, hide, false);
}

void DesktopStatus::setTrayPlacement(QString id, QString visibilityId, QString destination) {
    if (id.isEmpty() || visibilityId.isEmpty())
        return;
    if (destination == "Hide")
        excludeApp(visibilityId, true);
    else if (destination == "Panel" || destination == "Menu")
        updatePlacement({}, id, destination == "Menu", false, visibilityId);
}

void DesktopStatus::updatePlacement(QStringList ids, QString id, bool hide, bool exclusion, QString restoreId) {
    if (placementKeys.isEmpty() || (ids.isEmpty() && id.isEmpty()) || ids.contains(QString{}) || ids.removeDuplicates())
        return;
    // Serialize read/modify/write across panel processes. A drop can change
    // visibility and position together and must produce just one file update.
    QSettings settings("AKPT", "Tray");
    QLockFile lock(settings.fileName() + ".placement-lock");
    if (!QDir().mkpath(QFileInfo(settings.fileName()).absolutePath()) || !lock.tryLock(250)) {
        qWarning("Could not lock tray preferences");
        return;
    }
    settings.sync();
    const auto source = placementSource(settings, placementKeys);
    for (const auto& key : placementKeys) {
        const auto base = placementSource(settings, {key, source});
        auto positions = settings.value(base + "/order").toStringList();
        positions.removeDuplicates();
        for (const auto& item : ids)
            if (!positions.contains(item))
                positions.append(item);
        // Only replace slots shared with the edited strip. Apps absent on
        // this monitor keep their positions for the next time they appear.
        int index = 0;
        for (auto& item : positions)
            if (ids.contains(item))
                item = ids.at(index++);

        auto collapsed = settings.value(base).toStringList();
        auto promoted = settings.value(base + "/preferred").toStringList();
        auto excluded = settings.value(base + "/excluded").toStringList();
        if (!restoreId.isEmpty())
            excluded.removeAll(restoreId);
        if (exclusion) {
            excluded.removeAll(id);
            if (hide)
                excluded.append(id);
        } else if (!id.isEmpty()) {
            collapsed.removeAll(id);
            promoted.removeAll(id);
            if (hide)
                collapsed.append(id);
            else
                promoted.prepend(id);
        }
        settings.setValue(key + "/excluded", excluded);
        settings.setValue(key, collapsed);
        settings.setValue(key + "/preferred", promoted);
        settings.setValue(key + "/order", positions);
    }
    settings.sync();
    lock.unlock();
    if (settings.status() != QSettings::NoError)
        qWarning("Could not save tray placement");
    reloadPlacement();
}
namespace {
constexpr auto displayManager = "org.freedesktop.DisplayManager";
constexpr auto seatInterface = "org.freedesktop.DisplayManager.Seat";
QString seatPath() {
    return qEnvironmentVariable("XDG_SEAT_PATH");
}
const QMap<QString, QString> prompts{{"logout", "promptLogout"}, {"restart", "promptReboot"}, {"shutdown", "promptShutDown"}};
const QMap<QString, QString> sleepModes{{"sleep", "Suspend"}, {"hibernate", "Hibernate"}};
constexpr auto loginService = "org.freedesktop.login1";
constexpr auto loginPath = "/org/freedesktop/login1";
constexpr auto loginInterface = "org.freedesktop.login1.Manager";
}

void DesktopStatus::refreshSessionActions() {
    if (!enabled)
        return;
    if (!seatPath().isEmpty())
        call(this, QDBusConnection::systemBus(), displayManager, seatPath(),
             "org.freedesktop.DBus.Properties", "Get", {seatInterface, "CanSwitch"},
             [this](const QDBusMessage& reply) {
                 set("switchUser", reply.type() == QDBusMessage::ReplyMessage &&
                     reply.arguments().value(0).value<QDBusVariant>().variant().toBool());
             });
    for (auto it = sleepModes.cbegin(); it != sleepModes.cend(); ++it)
        call(this, QDBusConnection::systemBus(), loginService, loginPath, loginInterface, "Can" + it.value(), {},
             [this, key = it.key()](const QDBusMessage& reply) {
                 const auto answer = reply.arguments().value(0).toString();
                 set(key, reply.type() == QDBusMessage::ReplyMessage && (answer == "yes" || answer == "challenge"));
             });
}

void DesktopStatus::requestSessionAction(const QString& action) {
    if (!enabled)
        return;
    if (action == "lock" || action == "switchUser") {
        const bool switching = action == "switchUser";
        if (switching && (!data.value(action).toBool() || seatPath().isEmpty())) {
            emit sessionResult("Switch User is unavailable on this display.");
            return;
        }
        // Secure the current session before handing off to the login screen.
        call(this, QDBusConnection::sessionBus(), "org.freedesktop.ScreenSaver", "/ScreenSaver",
             "org.freedesktop.ScreenSaver", "Lock", {}, [this, switching](const QDBusMessage& reply) {
                 if (reply.type() != QDBusMessage::ReplyMessage || !switching) {
                     emit sessionResult(reply.errorMessage());
                     return;
                 }
                 call(this, QDBusConnection::systemBus(), displayManager, seatPath(), seatInterface,
                      "SwitchToGreeter", {}, [this](const QDBusMessage& result) {
                          emit sessionResult(result.errorMessage());
                      });
             });
        return;
    }
    const bool prompt = prompts.contains(action);
    if (!prompt && (!sleepModes.contains(action) || !data.value(action).toBool())) {
        emit sessionResult("Session action unavailable");
        return;
    }
    auto bus = prompt ? QDBusConnection::sessionBus() : QDBusConnection::systemBus();
    auto message = prompt ? QDBusMessage::createMethodCall("org.kde.LogoutPrompt", "/LogoutPrompt",
                                                             "org.kde.LogoutPrompt", prompts.value(action))
                          : QDBusMessage::createMethodCall(loginService, loginPath, loginInterface, sleepModes.value(action));
    if (!prompt)
        message << true;
    auto* pending = new QDBusPendingCallWatcher(bus.asyncCall(message), this);
    connect(pending, &QDBusPendingCallWatcher::finished, this, [this](auto* done) {
        done->deleteLater();
        emit sessionResult(done->isError() ? done->error().message() : QString{});
    });
}

void DesktopStatus::showClipboardHistory() {
    // Keep both the history and selection of non-text items inside Klipper.
    call(this, QDBusConnection::sessionBus(), klipper, "/klipper", "org.kde.klipper.klipper",
         "showKlipperPopupMenu", {}, [this](const QDBusMessage& reply) {
             if (reply.type() == QDBusMessage::ErrorMessage)
                 emit clipboardUnavailable();
         });
}

QVariantMap DesktopStatus::launcherCounts() const {
    QVariantMap counts;
    for (auto it = badges.cbegin(); it != badges.cend(); ++it)
        counts.insert(it.key(), it->visible ? it->count : 0);
    return counts;
}

// LauncherEntry updates are partial. A progress-only update must leave
// the count and its visibility alone. Never claim the desktop's Unity name.
void DesktopStatus::launcherUpdate(const QString& uri, const QVariantMap& changes, const QDBusMessage& msg) {
    if (!uri.startsWith("application://") || uri.size() > 526 ||
        (!changes.contains("count") && !changes.contains("count-visible")))
        return;
    const auto id = QUrl::fromPercentEncoding(uri.mid(14).toUtf8()).toLower();
    if (id.isEmpty() || id.contains('/') || (!badges.contains(id) && badges.size() >= 512))
        return;
    auto& badge = badges[id];
    if (badge.owner != msg.service()) {
        const auto previous = badge.owner;
        badge = {msg.service()};
        if (!previous.isEmpty() && std::none_of(badges.cbegin(), badges.cend(),
                [&](const auto& b) { return b.owner == previous; }))
            launcherOwners.removeWatchedService(previous);
        launcherOwners.addWatchedService(badge.owner);
    }
    if (changes.contains("count"))
        badge.count = int(qBound(0LL, changes.value("count").toLongLong(), 1000000LL));
    if (changes.contains("count-visible"))
        badge.visible = changes.value("count-visible").toBool();
    emit launcherCountsChanged();
}

void DesktopStatus::start() {
    QDBusConnection::sessionBus().connect({}, {}, "com.canonical.Unity.LauncherEntry", "Update",
        this, SLOT(launcherUpdate(QString,QVariantMap,QDBusMessage)));
    if (enabled)
        return;
    enabled = true;
    const auto sessionBus = QDBusConnection::sessionBus();
    clipboardService.setConnection(sessionBus);
    clipboardService.setWatchMode(QDBusServiceWatcher::WatchForOwnerChange);
    connect(&clipboardService, &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](const QString&, const QString&, const QString& owner) {
                set("clipboardAvailable", !owner.isEmpty());
            });
    clipboardService.addWatchedService(klipper);
    if (sessionBus.interface())
        set("clipboardAvailable", sessionBus.interface()->isServiceRegistered(klipper).value());
    feed.start();
    qDBusRegisterMetaType<Settings>();
    qDBusRegisterMetaType<Objects>();
    prepareChild(&events);
    connect(&events, &QProcess::readyReadStandardOutput, this, [this] {
        const auto text = events.readAllStandardOutput();
        if (text.contains("sink") || text.contains("source") || text.contains("server"))
            audioRefresh.start(90);
    });
    connect(&events, &QProcess::finished, this, [this] {
        set("volume", -1);
        set("audioTasks", QVariantMap{});
    });
    events.start("pactl", {"subscribe"});
    refreshAudio();
    auto bus = QDBusConnection::systemBus();
    bus.connect("org.bluez", QString(), "org.freedesktop.DBus.Properties", "PropertiesChanged", this,
                SLOT(onNetworkChange(QString, QVariantMap, QStringList)));
    connect(&bluez, &QDBusServiceWatcher::serviceOwnerChanged, this, &DesktopStatus::readBluetooth);
    bluez.setConnection(bus);
    bluez.addWatchedService("org.bluez");
    for (const auto signal : {"InterfacesAdded", "InterfacesRemoved"})
        bus.connect("org.bluez", "/", "org.freedesktop.DBus.ObjectManager", signal, this, SLOT(readBluetooth()));
    readBluetooth();
    bus.connect(profiles, profilePath, "org.freedesktop.DBus.Properties", "PropertiesChanged",
                this, SLOT(readProfiles()));
    bus.connect(nm, QString(), "org.freedesktop.DBus.Properties", "PropertiesChanged", this,
                SLOT(onNetworkChange(QString, QVariantMap, QStringList)));
    refreshNetwork();
    QDBusConnection::sessionBus().connect(power, lightPath, lightInterface, "brightnessChanged", this,
                                          SLOT(readBrightness()));
    readBrightness();
}
void DesktopStatus::view(const QString& section) {
    page = section;
    if (!enabled)
        return;
    if (page == "power")
        readProfiles();
    if (page == "sound")
        refreshAudio();
    if (page == "network")
        refreshNetwork();
    if (page == "bluetooth")
        readBluetooth();
    if (page == "brightness")
        readBrightness();
}
void DesktopStatus::readProfiles() {
    if (!enabled || page != "power")
        return;
    const int generation = ++profileGeneration;
    call(this, QDBusConnection::systemBus(), profiles, profilePath, "org.freedesktop.DBus.Properties",
         "GetAll", {profiles}, [this, generation](const QDBusMessage& reply) {
             if (generation != profileGeneration)
                 return;
             QStringList modes;
             QVariantMap props;
             if (reply.type() == QDBusMessage::ReplyMessage) {
                 props = qdbus_cast<QVariantMap>(reply.arguments().value(0));
                 const auto rows = qdbus_cast<QList<QVariantMap>>(props.value("Profiles"));
                 for (const auto& row : rows) {
                     const auto id = row.value("Profile").toString();
                     if (!id.isEmpty() && !modes.contains(id))
                         modes.append(id);
                 }
             }
             data["profiles"] = modes;
             data["profile"] = props.value("ActiveProfile").toString();
             emit changed();
         });
}

void DesktopStatus::setPowerProfile(const QString& profile) {
    if (!enabled || page != "power" || data.value("profileBusy").toBool() ||
        !data.value("profiles").toStringList().contains(profile))
        return;
    set("profileBusy", true);
    call(this, QDBusConnection::systemBus(), profiles, profilePath, "org.freedesktop.DBus.Properties",
         "Set", {profiles, "ActiveProfile", QVariant::fromValue(QDBusVariant(profile))},
         [this](const QDBusMessage& reply) {
             set("profileBusy", false);
             set("profileError", reply.type() == QDBusMessage::ErrorMessage ? "Could not change power profile" : "");
             readProfiles();
         });
}

void DesktopStatus::run(QString program, QStringList args, std::function<void(bool, QByteArray)> callback) {
    auto* proc = new QProcess(this);
    prepareChild(proc);
    auto complete = [proc, callback](bool ok) {
        proc->disconnect();
        proc->deleteLater();
        callback(ok, proc->readAllStandardOutput());
    };
    connect(proc, &QProcess::finished, this, [complete](int code, QProcess::ExitStatus status) {
        complete(code == 0 && status == QProcess::NormalExit);
    });
    connect(proc, &QProcess::errorOccurred, this, [complete](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            complete(false);
    });
    QTimer::singleShot(6000, proc, [proc] { proc->kill(); });
    proc->start(program, args);
}
void DesktopStatus::setAudioBadges(bool show) {
    if (audioBadges == show)
        return;
    audioBadges = show;
    if (!show)
        set("audioTasks", QVariantMap{});
    else if (enabled)
        refreshAudio();
}

namespace {
// Multiple streams can belong to a single task. Audible takes precedence over muted.
void indexStream(QVariantMap& tasks, const QVariantMap& stream, const QVariantMap& props) {
    if (stream.value("corked").toBool())
        return;
    const int state = stream.value("mute").toBool() ? 1 : 2;
    auto remember = [&](const QString& key) {
        tasks[key] = qMax(state, tasks.value(key).toInt());
    };
    auto id = props.value("application.id").toString().trimmed().toLower();
    if (id.endsWith(".desktop"))
        id.chop(8);
    if (!id.isEmpty())
        remember("app:" + id);
    uint pid = props.value("application.process.id").toUInt();
    // Browsers often host audio in a helper running the same executable.
    // Stop at the executable boundary so a launcher does not inherit the badge.
    for (int depth = 0; pid > 1 && depth < 6; ++depth) {
        remember("pid:" + QString::number(pid));
        const auto proc = QString("/proc/%1/").arg(pid);
        const auto exe = QFileInfo(proc + "exe").symLinkTarget();
        QFile stat(proc + "stat");
        if (exe.isEmpty() || !stat.open(QIODevice::ReadOnly))
            break;
        const auto record = stat.read(4096);
        const auto end = record.lastIndexOf(')');
        if (end < 0)
            break;
        pid = record.mid(end + 2).split(' ').value(1).toUInt();
        if (QFileInfo(QString("/proc/%1/exe").arg(pid)).symLinkTarget() != exe)
            break;
    }
}
} // namespace

void DesktopStatus::refreshAudio() {
    const int generation = ++audioGeneration;
    run("wpctl", {"get-volume", "@DEFAULT_AUDIO_SINK@"}, [this, generation](bool ok, QByteArray output) {
        if (generation != audioGeneration)
            return;
        bool valid = false;
        const auto level = output.simplified().split(' ').value(1).toDouble(&valid);
        set("volume", ok && valid ? qRound(level * 100) : -1);
        set("muted", output.contains("MUTED"));
    });
    if (page == "sound") {
        run("pactl", {"--format=json", "info"}, [this, generation](bool ok, QByteArray output) {
            if (generation != audioGeneration || page != "sound")
                return;
            const auto info = ok ? QJsonDocument::fromJson(output).toVariant().toMap() : QVariantMap{};
            data["defaultSink"] = info.value("default_sink_name").toString();
            data["defaultSource"] = info.value("default_source_name").toString();
            emit changed();
        });
    }
    for (const QString kind : {"sinks", "sources", "sink-inputs"}) {
        if (page != "sound" && !(audioBadges && kind == "sink-inputs"))
            continue;
        run("pactl", {"--format=json", "list", kind}, [this, generation, kind](bool ok, QByteArray output) {
            if (generation != audioGeneration)
                return;
            const bool badges = audioBadges && kind == "sink-inputs";
            QVariantMap tasks;
            QVariantList rows;
            if (ok)
                for (const auto& v : QJsonDocument::fromJson(output).toVariant().toList()) {
                    const auto m = v.toMap(), props = m.value("properties").toMap(),
                               channels = m.value("volume").toMap();
                    if (badges)
                        indexStream(tasks, m, props);
                    if (page != "sound" || channels.isEmpty() ||
                        (kind == "sources" && m.value("name").toString().endsWith(".monitor")))
                        continue;
                    const int volume =
                        qRound(channels.first().toMap().value("value").toDouble() * 100 / 65536);
                    const QString title =
                        m.value("description",
                                props.value("application.name", props.value("media.name", "Audio stream")))
                            .toString();
                    rows.append(QVariantMap{{"title", title},
                                            {"name", m.value("name")},
                                            {"index", m.value("index")},
                                            {"volume", volume},
                                            {"muted", m.value("mute")},
                                            {"kind", kind}});
                }
            if (badges)
                set("audioTasks", tasks);
            if (page == "sound")
                set(kind, rows);
        });
    }
}
void DesktopStatus::audio(const QString& kind, int index, const QString& operation, int value) {
    if (!enabled || index < 0 || !QStringList{"sinks", "sources", "sink-inputs"}.contains(kind))
        return;
    const auto rows = data.value(kind).toList();
    if (std::none_of(rows.begin(), rows.end(),
                     [index](const QVariant& row) { return row.toMap().value("index").toInt() == index; }))
        return;
    auto target = kind.chopped(1);
    QStringList args;
    if (operation == "volume")
        args = {"set-" + target + "-volume", QString::number(index),
                QString::number(qBound(0, value, 100)) + "%"};
    else if (operation == "mute")
        args = {"set-" + target + "-mute", QString::number(index), "toggle"};
    else if (operation == "default" && target != "sink-input")
        args = {"set-default-" + target, QString::number(index)};
    else
        return;
    run("pactl", args, [this](bool ok, auto) {
        set("audioError", ok ? "" : "Audio device unavailable");
        audioRefresh.start(80);
    });
}
void DesktopStatus::readBrightness() {
    for (const QString method : {"brightnessMax", "brightnessMin", "brightness"})
        call(this, QDBusConnection::sessionBus(), power, lightPath, lightInterface, method, {},
             [this, method](const QDBusMessage& msg) {
                 if (msg.type() != QDBusMessage::ReplyMessage)
                     return;
                 const int value = msg.arguments().value(0).toInt();
                 if (method == "brightnessMax")
                     brightnessMax = value;
                 if (method == "brightnessMin")
                     brightnessMin = value;
                 set(method, value);
             });
}
void DesktopStatus::brightness(int percent) {
    if (!enabled || brightnessMax <= brightnessMin)
        return;
    auto msg = QDBusMessage::createMethodCall(power, lightPath, lightInterface, "setBrightness");
    msg << qBound(qMax(1, brightnessMin), qRound(brightnessMax * qBound(1, percent, 100) / 100.),
                  brightnessMax);
    QDBusConnection::sessionBus().asyncCall(msg);
}
void DesktopStatus::onNetworkChange(const QString& interface, const QVariantMap& props, const QStringList&) {
    if (interface == "org.bluez.Adapter1") {
        if (props.contains("Powered"))
            readBluetooth();
        return;
    }
    if (interface == nm || interface.endsWith(".Device.Wireless") || interface.endsWith(".Device") ||
        (interface.endsWith(".AccessPoint") && props.contains("Strength")))
        if (!networkRefresh.isActive())
            networkRefresh.start(page == "network" ? 450 : 2200);
}
void DesktopStatus::refreshNetwork() {
    const int generation = ++networkGeneration;
    run("nmcli", {"-t", "-f", "WIFI", "general"}, [this, generation](bool ok, QByteArray output) {
        if (generation != networkGeneration)
            return;
        set("wifiAvailable", ok);
        set("wifi", ok && output.trimmed() == "enabled");
    });
    run("nmcli",
        {"-t", "-e", "no", "-f", "IN-USE,SIGNAL,DBUS-PATH,DEVICE,SECURITY,SSID", "device", "wifi", "list", "--rescan",
         "no"},
        [this, generation](bool ok, QByteArray output) {
            if (generation != networkGeneration)
                return;
            QVariantList rows;
            int signal = -1;
            QString current;
            QHash<QString, int> names;
            for (const auto& line : QString::fromUtf8(output).split('\n', Qt::SkipEmptyParts)) {
                auto parts = line.split(':');
                if (parts.size() < 6 || !parts[2].startsWith("/org/freedesktop/NetworkManager/AccessPoint/"))
                    continue;
                const auto name = parts.mid(5).join(':');
                if (name.isEmpty())
                    continue;
                const QString security = parts[4] == "--" ? QString{} : parts[4];
                const QString key = security + QChar::Null + name;
                const int strength = qBound(0, parts[1].toInt(), 100);
                const bool active = parts[0] == "*";
                const int index = names.value(key, -1);
                if (index >= 0 && !active && (rows[index].toMap().value("active").toBool() ||
                                               rows[index].toMap().value("strength").toInt() >= strength))
                    continue;
                if (active) {
                    signal = strength;
                    current = name;
                    if (data.value("pending") == parts[2]) {
                        connectionDeadline.stop();
                        data["pending"] = "";
                        data["networkError"] = "";
                    }
                }
                const QVariantMap row{{"name", name}, {"strength", strength}, {"path", parts[2]},
                                      {"device", parts[3]}, {"active", active}, {"security", security},
                                      {"locked", !security.isEmpty() && !security.startsWith("OWE")},
                                      {"personal", security.contains("WPA") && !security.contains("802.1X") &&
                                                   !security.contains("EAP")}};
                if (index < 0) {
                    names.insert(key, rows.size());
                    rows.append(row);
                } else {
                    rows[index] = row;
                }
            }
            data["wifiName"] = current;
            data["strength"] = signal;
            data["accessPoints"] = rows;
            data["networkAvailable"] = ok;
            emit changed();
        });
    if (page == "network")
        readRadios(generation);
}
void DesktopStatus::readBluetooth() {
    const int generation = ++bluetoothGeneration;
    call(this, QDBusConnection::systemBus(), "org.bluez", "/", "org.freedesktop.DBus.ObjectManager",
         "GetManagedObjects", {}, [this, generation](const QDBusMessage& msg) {
             if (generation != bluetoothGeneration)
                 return;
             adapter.clear();
             if (msg.type() == QDBusMessage::ReplyMessage) {
                 const auto objects = qdbus_cast<Objects>(msg.arguments().value(0));
                 for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
                     const auto props = it->value("org.bluez.Adapter1");
                     if (!props.contains("Powered"))
                         continue;
                     adapter = it.key().path();
                     set("bluetooth", props.value("Powered"));
                     break;
                 }
             }
             set("bluetoothAvailable", !adapter.isEmpty());
             if (adapter.isEmpty())
                 set("bluetooth", false);
         });
}
void DesktopStatus::readRadios(int generation) {
    readBluetooth();
    run("nmcli", {"-t", "-f", "UUID,TYPE", "connection", "show", "--active"},
        [this, generation](bool ok, QByteArray out) {
            if (generation != networkGeneration)
                return;
            if (!ok) {
                set("hotspotAvailable", false);
                return;
            }
            QStringList active;
            for (const auto& line : out.split('\n')) {
                if (!line.endsWith(":802-11-wireless") && !line.endsWith(":wifi"))
                    continue;
                active.append(QString::fromLatin1(line.split(':').first()));
            }
            if (!active.contains(hotspotUuid)) {
                hotspotUuid.clear();
                set("hotspot",false);
            }
            set("hotspotAvailable", true);
            for (const auto& id : active) {
                run("nmcli", {"-g", "802-11-wireless.mode", "connection", "show", "uuid", id},
                    [this, generation, id](bool valid, QByteArray mode) {
                        if (generation != networkGeneration) return;
                        if (!valid) {
                            set("hotspotAvailable", false);
                        } else if (mode.trimmed()=="ap") {
                            hotspotUuid=id;
                            set("hotspot",true);
                        } else if (hotspotUuid==id) {
                            hotspotUuid.clear();
                            set("hotspot",false);
                        }
                    });
            }
        });
}
void DesktopStatus::rescan() {
    if (!enabled || page != "network")
        return;
    run("nmcli", {"device", "wifi", "rescan"}, [this](bool ok, auto) {
        set("networkError", ok ? "" : "Scan unavailable");
        networkRefresh.start(1800);
    });
}
void DesktopStatus::wireless(bool on) {
    if (!enabled)
        return;
    run("nmcli", {"radio", "wifi", on ? "on" : "off"}, [this](bool ok, auto) {
        set("networkError", ok ? "" : "Could not change Wi-Fi");
        refreshNetwork();
    });
}
void DesktopStatus::radio(const QString& option) {
    if (!enabled || (page != "network" && !(page == "bluetooth" && option == "bluetooth")))
        return;
    if (option == "bluetooth" && !adapter.isEmpty() && !data.value("btBusy").toBool()) {
        set("btBusy", true);
        const auto value = QVariant::fromValue(QDBusVariant(!data.value("bluetooth").toBool()));
        call(
            this, QDBusConnection::systemBus(), "org.bluez", adapter, "org.freedesktop.DBus.Properties",
            "Set", {"org.bluez.Adapter1", "Powered", value},
            [this](const QDBusMessage& reply) {
                set("btBusy", false);
                set("bluetoothError", reply.type() == QDBusMessage::ErrorMessage
                                        ? "Bluetooth · " + reply.errorMessage().left(160)
                                        : QString());
                readBluetooth();
            },
            10000);
    }
    if ((option == "startHotspot" || option == "stopHotspot") &&
        data.value("hotspotAvailable").toBool() && !data.value("hotspotBusy").toBool() &&
        (option == "startHotspot") == hotspotUuid.isEmpty()) {
        set("hotspotBusy", true);
        const auto args = hotspotUuid.isEmpty() ? QStringList{"device", "wifi", "hotspot"}
                                                : QStringList{"connection", "down", "uuid", hotspotUuid};
        run("nmcli", args, [this](bool ok, QByteArray) {
            set("hotspotBusy", false);
            set("networkError", ok ? "" : "Hotspot change failed. Check Network Settings.");
            refreshNetwork();
        });
    }
}
void DesktopStatus::connectNetwork(const QString& path) {
    if (!enabled || page != "network" || !data.value("pending").toString().isEmpty())
        return;
    const auto aps = data.value("accessPoints").toList();
    const auto it =
        std::find_if(aps.begin(), aps.end(), [&](const auto& v) { return v.toMap().value("path") == path; });
    if (it == aps.end())
        return;
    activateNetwork(it->toMap(), {});
}

QVariantList DesktopStatus::wifiCounters(const QString& path) const {
    if (!enabled || page != "network")
        return {};
    const auto rows = data.value("accessPoints").toList();
    for (const auto& row : rows) {
        const auto ap = row.toMap();
        if (!ap.value("active").toBool() || ap.value("path") != path)
            continue;
        const auto device = ap.value("device").toString();
        if (device.isEmpty() || device.contains('/') || device == "." || device == "..")
            return {};
        QVariantList counters;
        for (const auto* file : {"rx_bytes", "tx_bytes"}) {
            QFile counter("/sys/class/net/" + device + "/statistics/" + file);
            if (!counter.open(QIODevice::ReadOnly))
                return {};
            bool ok = false;
            const auto value = counter.readLine().trimmed().toULongLong(&ok);
            if (!ok)
                return {};
            counters.append(value);
        }
        return counters;
    }
    return {};
}

void DesktopStatus::disconnectWifi(const QString& path) {
    if (!enabled || page != "network")
        return;
    const auto rows = data.value("accessPoints").toList();
    for (const auto& row : rows) {
        const auto ap = row.toMap();
        if (ap.value("active").toBool() && ap.value("path") == path) {
            run("nmcli", {"device", "disconnect", ap.value("device").toString()}, [this](bool ok, auto) {
                set("networkError", ok ? "" : "Could not disconnect Wi-Fi");
                refreshNetwork();
            });
            return;
        }
    }
}

void DesktopStatus::joinPersonal(const QString& path, const QString& name, const QString& security,
                                 const QString& password) {
    if (!enabled || page != "network" || password.isEmpty() || !data.value("pending").toString().isEmpty())
        return;
    const auto rows = data.value("accessPoints").toList();
    for (const auto& row : rows) {
        const auto ap = row.toMap();
        if (ap.value("path") == path && ap.value("name") == name && ap.value("security") == security &&
            ap.value("personal").toBool() && !ap.value("active").toBool()) {
            activateNetwork(ap, password);
            return;
        }
    }
    set("networkError", "That access point is no longer available. Scan again.");
}

void DesktopStatus::activateNetwork(const QVariantMap& network, const QString& password) {
    const auto path = network.value("path").toString();
    const auto bus = QDBusConnection::systemBus();
    set("pending", path);
    set("networkError", "");
    connectionDeadline.start(75000);
    call(this, bus, nm, nmPath, nm, "GetDeviceByIpIface", {network.value("device")},
         [this, path, bus, network, password](const QDBusMessage& msg) {
             if (data.value("pending") != path)
                 return;
             if (msg.type() != QDBusMessage::ReplyMessage) {
                 connectionDeadline.stop();
                 set("pending", "");
                 set("networkError", "Wi-Fi adapter unavailable");
                 return;
             }
             const auto device = msg.arguments().first();
             const auto ap = QVariant::fromValue(QDBusObjectPath(path));
             auto finish = [this, path](const QDBusMessage& reply) {
                 if (data.value("pending") != path)
                     return;
                 if (reply.type() != QDBusMessage::ReplyMessage) {
                     connectionDeadline.stop();
                     set("pending", "");
                     set("networkError", "Connection failed. Check the network and try again.");
                 }
                 networkRefresh.start(600);
             };
             // Credentials travel only in the NetworkManager request, never in process arguments or UI state.
             if (!password.isEmpty()) {
                 const auto security = network.value("security").toString();
                 const auto mode = security.contains("WPA3") && !security.contains("WPA2") ? "sae" : "wpa-psk";
                 const Settings settings{{"802-11-wireless-security", {{"key-mgmt", mode}, {"psk", password}}},
                                         {"802-11-wireless", {{"ssid", network.value("name").toString().toUtf8()}}}};
                 call(this, bus, nm, nmPath, nm, "AddAndActivateConnection",
                      {QVariant::fromValue(settings), device, ap}, finish, 60000);
                 return;
             }
             call(
                 this, bus, nm, nmPath, nm, "ActivateConnection",
                 {QVariant::fromValue(QDBusObjectPath("/")), device, ap},
                 [this, bus, device, ap, finish, path, network](const QDBusMessage& reply) {
                     if (data.value("pending") != path)
                         return;
                     if (!reply.errorName().endsWith(".UnknownConnection") &&
                         !reply.errorName().endsWith(".ConnectionNotAvailable")) {
                         finish(reply);
                         return;
                     }
                     if (network.value("personal").toBool()) {
                         connectionDeadline.stop();
                         set("pending", "");
                         if (page == "network")
                             emit passwordRequested(path, network.value("name").toString(),
                                                    network.value("security").toString());
                         return;
                     }
                     qDBusRegisterMetaType<Settings>();
                     call(this, bus, nm, nmPath, nm, "AddAndActivateConnection",
                          {QVariant::fromValue(Settings{}), device, ap}, finish, 60000);
                 },
                 60000);
         });
}
