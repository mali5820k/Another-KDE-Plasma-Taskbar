// SPDX-License-Identifier: MIT
#include "runtime/PanelController.hpp"

#include <QDBusArgument>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDBusUnixFileDescriptor>
#include <QDBusVariant>
#include <QFile>
#include <QFileInfo>
#include <QElapsedTimer>
#include <QProcess>
#include <QRegularExpression>
#include <QSocketNotifier>
#include <QXmlStreamReader>
#include <algorithm>
#include <cerrno>
#include <csignal>
#include <poll.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <utility>

namespace {
constexpr auto backgroundPrefix = QLatin1StringView("background:");
// Allow slow session saves to finish before rechecking the original Flatpak instance.
constexpr int quitGraceMs = 3000;
constexpr int flatpakTimeoutMs = 6000;
constexpr auto backgroundService = "org.freedesktop.background.Monitor";
constexpr auto backgroundPath = "/org/freedesktop/background/monitor";

// Flatpak's child-pid can still be the sandbox init or a launch script.
// Follow only an unambiguous chain of wrappers, never a tree of app workers.
int applicationProcess(int pid) {
    for (int depth = 0; depth < 6 && pid > 1; ++depth) {
        const auto base = QString("/proc/%1/").arg(pid);
        QFile comm(base + "comm");
        if (!comm.open(QIODevice::ReadOnly))
            return 0;
        const auto name = comm.readAll().trimmed();
        if (name != "bwrap" && name != "sh" && name != "bash" && name != "dash")
            return pid;
        QFile children(base + QString("task/%1/children").arg(pid));
        if (!children.open(QIODevice::ReadOnly))
            return 0;
        // toInt rejects multiple space-separated child PIDs.
        pid = children.readAll().trimmed().toInt();
    }
    return 0;
}

QString applicationPath(QString id) {
    return "/" + id.replace('.', '/').replace('-', '_');
}

bool supportsActivation(const QString& xml) {
    QXmlStreamReader reader(xml);
    bool application = false;
    while (!reader.atEnd()) {
        reader.readNext();
        if (reader.name() == u"interface")
            application = reader.isStartElement() &&
                          reader.attributes().value("name") == u"org.freedesktop.Application";
        if (application && reader.isStartElement() && reader.name() == u"method" &&
            reader.attributes().value("name") == u"Activate")
            return true;
    }
    return false;
}

} // namespace

void PanelController::watchBackgroundApps() {
    auto bus = QDBusConnection::sessionBus();
    auto* monitor =
        new QDBusServiceWatcher(backgroundService, bus, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(monitor, &QDBusServiceWatcher::serviceOwnerChanged, this,
            &PanelController::refreshBackgroundApps);
    bus.connect(backgroundService, backgroundPath, "org.freedesktop.DBus.Properties", "PropertiesChanged",
                this, SLOT(refreshBackgroundApps()));
    refreshBackgroundApps();
}

// The portal can report a background application even when its toolkit
// exports no StatusNotifierItem. Only offer an existing, activatable app.
void PanelController::refreshBackgroundApps() {
    const auto revision = ++backgroundRevision_;
    auto query = QDBusMessage::createMethodCall(backgroundService, backgroundPath,
                                                "org.freedesktop.DBus.Properties", "Get");
    query.setAutoStartService(false);
    query << backgroundService << "BackgroundApps";
    auto* watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(query, 1000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, revision](auto* done) {
        QDBusPendingReply<QDBusVariant> reply = *done;
        done->deleteLater();
        if (revision != backgroundRevision_)
            return;
        QMap<QString, QVariantMap> candidates;
        QMap<QString, QSet<QString>> instances;
        if (reply.isValid()) {
            static const QRegularExpression serviceName(
                R"(^[a-zA-Z_][a-zA-Z_0-9-]*(\.[a-zA-Z_][a-zA-Z_0-9-]*)+$)");
            const auto rows = qdbus_cast<QList<QVariantMap>>(reply.value().variant());
            for (const auto& row : rows) {
                const auto id = row.value("app_id").toString();
                instances[id].insert(row.value("instance").toString());
                if (id.size() > 255 || !serviceName.match(id).hasMatch() || candidates.contains(id))
                    continue;
                const auto app = applications_.taskMetadata(id);
                if (app.value("id").toString() == id + ".desktop")
                    candidates.insert(id, app);
            }
        }
        // Portal updates can lag behind process exit. Only suppress the exact
        // instance we signalled, and forget it once the portal drops it.
        closingInstances_.removeIf([&](auto it) { return !instances.value(it.key()).contains(it.value()); });
        backgroundApps_.removeIf([&](auto it) { return !candidates.contains(it.key()); });
        publishTray();
        for (const auto& [id, app] : std::as_const(candidates).asKeyValueRange()) {
            const auto instance = instances[id].size() == 1 ? *instances[id].cbegin() : QString{};
            auto probe = QDBusMessage::createMethodCall(id, applicationPath(id),
                                                        "org.freedesktop.DBus.Introspectable", "Introspect");
            probe.setAutoStartService(false);
            auto* pending =
                new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(probe, 1000), this);
            connect(pending, &QDBusPendingCallWatcher::finished, this,
                    [this, revision, id, app, instance](auto* call) {
                        QDBusPendingReply<QString> xml = *call;
                        call->deleteLater();
                        if (revision != backgroundRevision_)
                            return;
                        if (xml.isValid() && supportsActivation(xml.value())) {
                            backgroundApps_[id] = {{"key", backgroundPrefix + id},
                                                   {"identity", id},
                                                   {"instance", instance},
                                                   {"visibilityId", id},
                                                   {"title", app.value("name")},
                                                   {"iconName", app.value("iconName")},
                                                   {"iconSource", app.value("iconSource")},
                                                   {"status", "Active"}};
                        } else {
                            backgroundApps_.remove(id);
                        }
                        publishTray();
                    });
        }
    });
}

void PanelController::activateTrayItem(const QString& key, int x, int y) {
    if (key.startsWith(backgroundPrefix)) {
        const auto id = key.mid(backgroundPrefix.size());
        if (!backgroundApps_.contains(id))
            return;
        auto message = QDBusMessage::createMethodCall(id, applicationPath(id), "org.freedesktop.Application",
                                                      "Activate");
        message.setAutoStartService(false);
        message << QVariantMap{};
        QDBusConnection::sessionBus().asyncCall(message, 1000);
        return;
    }
    callTray(key, "Activate", x, y);
}
// A menu label identifies the user's intent, never the process to signal.
// Keep the original menu event as the graceful request. Only escalate for a
// directly launched app whose desktop entry and unique bus owner agree.
void PanelController::beginTrayQuit(const QString& owner) {
    const auto key = menuKey_;
    if (preview_ || !owner.startsWith(':') || traySenders_.value(key) != owner ||
        closingTrayOwners_.value(key) == owner)
        return;
    const auto identity = trayCache_.value(key).value("identity").toString();
    closingTrayOwners_.insert(key, owner);
    publishTray();
    const auto* bus = QDBusConnection::sessionBus().interface();
    const auto pid = bus ? bus->servicePid(owner).value() : 0u;
    QDBusUnixFileDescriptor handle;
    if (pid > 1 && pid != uint(getpid()))
        handle.giveFileDescriptor(syscall(SYS_pidfd_open, pid, 0));
    const auto path = QString("/proc/%1/exe").arg(pid);
    const auto executable = QFileInfo(path).canonicalFilePath();
    const bool verified = handle.isValid() && applications_.matchesTrayExecutable(identity, executable);
    QTimer::singleShot(quitGraceMs, Qt::PreciseTimer, this, [this, key, owner, pid, handle, verified, path, executable] {
        if (closingTrayOwners_.value(key) != owner)
            return;
        closingTrayOwners_.remove(key);
        const auto* bus = QDBusConnection::sessionBus().interface();
        if (traySenders_.value(key) == owner && trayCache_.contains(key) && bus &&
            bus->servicePid(owner).value() == pid && verified &&
            QFileInfo(path).canonicalFilePath() == executable &&
            syscall(SYS_pidfd_send_signal, handle.fileDescriptor(), SIGKILL, nullptr, 0) == 0) {
            // Keep the stale icon out until the watcher observes disconnection.
            trayCache_.remove(key);
            refreshTrayItems();
        } else if (traySenders_.value(key) == owner && trayCache_.contains(key)) {
            emit backgroundQuitResult("App still running. Quit from its window.");
        }
        publishTray();
    });
}

// Each request owns its timer and pidfd. Closing the menu or quitting another
// app cannot cancel an in-flight shutdown or redirect it to a new selection.
class PanelController::BackgroundQuit final : public QObject {
  public:
    BackgroundQuit(PanelController& panel, const QVariantMap& target)
        : QObject(&panel), panel_(panel), quitTarget_(target) { elapsed_.start(); }
    void start();

  private:
    enum class QuitStep { Identify, Terminate, Force };
    PanelController& panel_;
    const QVariantMap quitTarget_;
    QDBusUnixFileDescriptor quitProcess_;
    QSocketNotifier* quitExit_ = nullptr;
    QElapsedTimer elapsed_;
    int quitPid_ = 0;
    bool finished_ = false;
    bool nativeSent_ = false;
    int remainingGrace() const { return int(std::max<qint64>(0, quitGraceMs - elapsed_.elapsed())); }
    bool quitProcessExited() const;
    void verifyBackgroundInstance(QuitStep step);
    bool currentQuitTarget() const;
    void nativeQuitSent();
    void finishBackgroundQuit(const QString& error = {});
};

void PanelController::requestBackgroundQuit(const QString& key) {
    const auto id = key.mid(backgroundPrefix.size());
    const auto target = backgroundApps_.value(id);
    if (preview_ || target.isEmpty() || target.value("key") != key || !trayItems_.contains(target))
        return emit backgroundQuitResult("This background app is no longer available.");
    if (pendingQuits_.contains(id))
        return;
    // Remove the icon in the click handler, before any D-Bus or Flatpak work.
    // Keep the portal entry intact so a rejected request can restore it.
    pendingQuits_.insert(id, target.value("instance").toString());
    publishTray();
    auto* request = new BackgroundQuit(*this, target);
    QTimer::singleShot(0, request, &BackgroundQuit::start);
}

void PanelController::BackgroundQuit::finishBackgroundQuit(const QString& error) {
    if (finished_)
        return;
    if (nativeSent_ && !error.isEmpty() && remainingGrace() > 0) {
        // The native action may still be saving, even if Flatpak is unavailable.
        nativeSent_ = false;
        QTimer::singleShot(remainingGrace(), Qt::PreciseTimer, this, [this, error] {
            finishBackgroundQuit(currentQuitTarget() && !quitProcessExited() ? error : QString{});
        });
        return;
    }
    finished_ = true;
    if (quitExit_)
        quitExit_->setEnabled(false);
    const auto id = quitTarget_.value("identity").toString();
    panel_.pendingQuits_.remove(id);
    if (!error.isEmpty())
        panel_.closingInstances_.remove(id);
    panel_.publishTray();
    deleteLater();
    emit panel_.backgroundQuitResult(error);
}

bool PanelController::BackgroundQuit::currentQuitTarget() const {
    const auto app = panel_.backgroundApps_.constFind(quitTarget_.value("identity").toString());
    // A shutdown can remove the portal row before the process has finished.
    if (app == panel_.backgroundApps_.cend())
        return quitProcess_.isValid();
    return app->value("instance") == quitTarget_.value("instance");
}

void PanelController::BackgroundQuit::nativeQuitSent() {
    // A successful D-Bus reply acknowledges delivery, not process exit.
    // Keep the same deadline even if the app ignores its own quit action.
    nativeSent_ = true;
    if (!quitTarget_.value("instance").toString().isEmpty())
        return verifyBackgroundInstance(QuitStep::Identify);
    panel_.refreshBackgroundApps();
    QTimer::singleShot(remainingGrace(), Qt::PreciseTimer, this,
                       [this] { finishBackgroundQuit(); });
}

void PanelController::BackgroundQuit::start() {
    if (!currentQuitTarget())
        return finishBackgroundQuit("The app changed. Open its menu again.");
    const auto id = quitTarget_.value("identity").toString();
    // Query the original owner, so a restart cannot redirect a pending request.
    auto bus = QDBusConnection::sessionBus();
    const auto owner = bus.interface() ? bus.interface()->serviceOwner(id).value() : QString{};
    if (owner.isEmpty())
        return finishBackgroundQuit("This app is no longer running.");
    const auto path = applicationPath(id);
    auto describe = QDBusMessage::createMethodCall(owner, path, "org.gtk.Actions", "Describe");
    describe.setAutoStartService(false);
    describe << "quit";
    auto* pending = new QDBusPendingCallWatcher(bus.asyncCall(describe, 1200), this);
    connect(pending, &QDBusPendingCallWatcher::finished, this, [this, owner, path, id](auto* done) {
        done->deleteLater();
        if (finished_)
            return;
        if (!currentQuitTarget())
            return finishBackgroundQuit("The app changed. Open its menu again.");
        const auto reply = done->reply();
        if (reply.signature() == "(bgav)") {
            const auto arg = reply.arguments().first().template value<QDBusArgument>();
            bool enabled = false;
            QDBusSignature parameter;
            QVariantList state;
            arg.beginStructure();
            arg >> enabled >> parameter >> state;
            arg.endStructure();
            if (enabled && parameter.signature().isEmpty()) {
                auto quit = QDBusMessage::createMethodCall(owner, path, "org.gtk.Actions", "Activate");
                quit.setAutoStartService(false);
                quit << "quit" << QVariantList{} << QVariantMap{};
                auto* sent =
                    new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(quit, 1500), this);
                connect(sent, &QDBusPendingCallWatcher::finished, this, [this](auto* result) {
                    result->deleteLater();
                    if (finished_)
                        return;
                    if (result->isError())
                        verifyBackgroundInstance(QuitStep::Identify);
                    else
                        nativeQuitSent();
                });
                return;
            }
        }
        const auto actions = panel_.applications_.taskMetadata(id).value("actions").toList();
        for (const auto& action : actions) {
            const auto name = action.toMap().value("id").toString();
            if (name.compare("quit", Qt::CaseInsensitive) == 0 &&
                panel_.applications_.launchAction(id + ".desktop", name))
                return nativeQuitSent();
        }
        verifyBackgroundInstance(QuitStep::Identify);
    });
}

bool PanelController::BackgroundQuit::quitProcessExited() const {
    if (!quitProcess_.isValid())
        return false;
    pollfd descriptor{quitProcess_.fileDescriptor(), POLLIN, 0};
    return poll(&descriptor, 1, 0) > 0 && (descriptor.revents & (POLLIN | POLLHUP));
}

// Each transition takes a fresh Flatpak snapshot. The pidfd pins process identity,
// while the instance ID scopes the optional final Flatpak command.
void PanelController::BackgroundQuit::verifyBackgroundInstance(QuitStep step) {
    const auto instance = quitTarget_.value("instance").toString();
    const auto id = quitTarget_.value("identity").toString();
    static const QRegularExpression numericId(R"(^[0-9]{1,20}$)");
    if (!currentQuitTarget() || !numericId.match(instance).hasMatch())
        return finishBackgroundQuit("No single Flatpak instance could be verified. Open the app to quit.");
    auto* process = new QProcess(this);
    process->setStandardInputFile(QProcess::nullDevice());
    process->setStandardErrorFile(QProcess::nullDevice());
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        process->deleteLater();
        if (!finished_)
            finishBackgroundQuit(quitProcessExited() ? QString{} : "Flatpak is unavailable.");
    });
    connect(
        process, &QProcess::finished, this,
        [this, process, instance, id, step](int code, QProcess::ExitStatus status) {
            if (finished_)
                return process->deleteLater();
            if (quitProcessExited()) {
                process->deleteLater();
                return finishBackgroundQuit();
            }
            if (code || status != QProcess::NormalExit) {
                process->deleteLater();
                return finishBackgroundQuit("Flatpak could not complete the request.");
            }
            if (process->arguments().first() == "kill") {
                process->deleteLater();
                panel_.refreshBackgroundApps();
                return finishBackgroundQuit();
            }
            const auto rows =
                QString::fromUtf8(process->readAllStandardOutput()).split('\n', Qt::SkipEmptyParts);
            const auto prefix = instance + '\t' + id + '\t';
            QStringList matches;
            for (const auto& row : rows)
                if (row.startsWith(prefix))
                    matches.append(row.mid(prefix.size()));
            const auto pid = matches.size() == 1 ? applicationProcess(matches.first().toInt()) : 0;
            if (step != QuitStep::Identify && quitProcessExited()) {
                process->deleteLater();
                return finishBackgroundQuit();
            }
            if (!currentQuitTarget() || pid <= 1 || pid == getpid() || (quitPid_ && pid != quitPid_)) {
                process->deleteLater();
                return finishBackgroundQuit("The running instance changed. Open the app menu again.");
            }
            if (step == QuitStep::Identify) {
                process->deleteLater();
                // Hold a stable process reference, then verify Flatpak still maps it to this instance.
                quitPid_ = pid;
                quitProcess_.giveFileDescriptor(syscall(SYS_pidfd_open, pid, 0));
                if (!quitProcess_.isValid())
                    return finishBackgroundQuit("Could not verify the app process. Open the app to quit.");
                quitExit_ = new QSocketNotifier(quitProcess_.fileDescriptor(), QSocketNotifier::Read, this);
                connect(quitExit_, &QSocketNotifier::activated, this, [this] {
                    if (!finished_)
                        finishBackgroundQuit();
                });
                return verifyBackgroundInstance(QuitStep::Terminate);
            }
            const int signal = step == QuitStep::Terminate && !nativeSent_ ? SIGTERM : 0;
            if (syscall(SYS_pidfd_send_signal, quitProcess_.fileDescriptor(), signal, nullptr, 0) != 0) {
                const int reason = errno;
                process->deleteLater();
                return finishBackgroundQuit(reason == ESRCH ? QString{} : "Could not signal this app.");
            }
            if (step == QuitStep::Terminate) {
                process->deleteLater();
                panel_.closingInstances_.insert(id, instance);
                QTimer::singleShot(remainingGrace(), Qt::PreciseTimer, this, [this] {
                    if (!finished_)
                        verifyBackgroundInstance(QuitStep::Force);
                });
                return;
            }
            // The timer has elapsed and both the pidfd and Flatpak snapshot
            // still identify the original process. Never stop every instance by app ID.
            // Let the helper finish even when its target exits during the call.
            // Otherwise the pidfd callback could destroy the active QProcess.
            quitExit_->setEnabled(false);
            process->start("flatpak", {"kill", instance});
        });
    QTimer::singleShot(flatpakTimeoutMs, process, [process] {
        if (process->state() != QProcess::NotRunning)
            process->kill();
    });
    process->start("flatpak", {"ps", "--columns=instance,application,child-pid"});
}
