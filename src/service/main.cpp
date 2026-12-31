// SPDX-License-Identifier: MIT
#include "core/Version.hpp"
#include "config/LayoutFile.hpp"
#include "runtime/PanelChild.hpp"
#include "runtime/RuntimeIdentity.hpp"
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>
#include <QThread>

class Supervisor final : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.akpt.Supervisor")
    const QString path = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/akpt/layout.json";
    const QString program = QCoreApplication::applicationDirPath() + "/akpt-panel";
    const QString recovery;
    QHash<QString, PanelChild*> children;
    QTimer idle;
    QVariantMap states;
    bool shuttingDown = false;
    bool restoring = false;

    // systemd preserves this private runtime directory only across restarts.
    // A fresh login always uses the saved panels, including previously stopped ones.
    void checkpoint() {
        if (recovery.isEmpty() || restoring)
            return;
        QSaveFile file(recovery);
        QStringList requested;
        for (auto it = children.cbegin(); it != children.cend(); ++it)
            if (it.value()->requested())
                requested.append(it.key());
        const auto data = QJsonDocument(QJsonArray::fromStringList(requested)).toJson();
        if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit())
            qWarning() << "Cannot save session recovery state:" << file.errorString();
    }

    bool configured(const QString& id) const {
        LayoutFile layout(path);
        akpt::PanelState state;
        if (!layout.read(state))
            return false;
        for (const auto& panel : state.layout().panels)
            if (panel.id == id.toStdString())
                return true;
        return false;
    }

  public:
    explicit Supervisor(const QString& file) : recovery(file) {
        idle.setSingleShot(true);
        connect(&idle, &QTimer::timeout, qApp, &QCoreApplication::quit);
        idle.start(5000);
    }

    void restore() {
        QFile file(recovery);
        if (recovery.isEmpty() || !file.open(QIODevice::ReadOnly))
            return;
        const auto ids = QJsonDocument::fromJson(file.readAll()).array();
        // Commit the recovered set together. A second crash mid-restore
        // must not lose the panels that have yet to be started.
        restoring = true;
        for (const auto& id : ids)
            start(id.toString(), path);
        restoring = false;
        checkpoint();
    }

  signals:
    Q_SCRIPTABLE void statesChanged(const QVariantMap& states);

  public slots:
    Q_SCRIPTABLE QVariantMap panelStates() const { return states; }

    Q_SCRIPTABLE bool stop(const QString& id) { return stopChild(id, false); }

    Q_SCRIPTABLE void stopAll() {
        const auto ids = children.keys();
        for (const auto& id : ids)
            stop(id);
    }

    Q_SCRIPTABLE bool restart(const QString& id) {
        if (!configured(id))
            return false;
        return children.contains(id) ? stopChild(id, true) : start(id, path);
    }

    Q_SCRIPTABLE bool start(const QString& id, const QString& layout) {
        if (shuttingDown || layout != path || !configured(id))
            return false;
        if (auto* existing = children.value(id)) {
            if (!existing->requested())
                existing->start();
            return true;
        }
        idle.stop();
        auto* child = new PanelChild(this, program, {"--layout", path, "--panel-id", id},
            [this, id] { return configured(id); },
            [this, id] {
                children.take(id)->deleteLater();
                if (children.isEmpty())
                    idle.start(1500);
            });
        children.insert(id, child);
        child->observe([this, id, child] {
            // Persist intent before acknowledging a stop, even if the child
            // crashes while processing its quit request.
            const auto phase = child->state();
            if (phase == "Stopped")
                states.remove(id);
            else
                states.insert(id, phase);
            if (phase != "Running" && phase != "Recovering")
                checkpoint();
            emit statesChanged(states);
        });
        child->start();
        return true;
    }

    Q_SCRIPTABLE void shutdown() {
        shuttingDown = true;
        stopAll();
        QCoreApplication::quit();
    }

  private:
    bool stopChild(const QString& id, bool restart) {
        auto* child = children.value(id);
        if (!child)
            return false;
        const bool active = child->state() == "Running";
        child->stop(restart);
        if (active) {
            auto bus = QDBusConnection::sessionBus();
            bus.send(QDBusMessage::createMethodCall(akpt::runtime::serviceNameForPanel(id),
                     "/PanelRuntime", "org.akpt.PanelRuntime", "quit"));
        }
        return true;
    }
};

int main(int argc, char** argv) {
    if (akpt::printVersionIfRequested(argc, argv))
        return 0;
    QCoreApplication::setApplicationVersion(QStringLiteral(AKPT_VERSION));
    QCoreApplication app(argc, argv);
    auto bus = QDBusConnection::sessionBus();
    if (app.arguments().contains("--stop")) {
        if (!bus.isConnected())
            return 0;
        const auto owner = bus.interface()->serviceOwner("org.akpt.Supervisor").value();
        if (owner.isEmpty())
            return 0;
        const auto pid = bus.interface()->servicePid(owner).value();
        const auto executable = QFileInfo(QString("/proc/%1/exe").arg(pid)).symLinkTarget();
        if (executable != app.applicationFilePath() && executable != app.applicationFilePath() + " (deleted)")
            return 0;
        bus.call(QDBusMessage::createMethodCall(owner, "/Supervisor", "org.akpt.Supervisor", "shutdown"),
                 QDBus::Block, 1500);
        QDeadlineTimer deadline(4000);
        while (bus.interface()->isServiceRegistered(owner).value() && !deadline.hasExpired())
            QThread::msleep(20);
        return deadline.hasExpired() ? 1 : 0;
    }
    const auto directory = qEnvironmentVariable("RUNTIME_DIRECTORY");
    // The supervisor's systemd metadata must not reach desktop applications.
    if (app.arguments().contains("--managed")) {
        for (const auto* key : {"RUNTIME_DIRECTORY", "INVOCATION_ID", "SYSTEMD_EXEC_PID", "NOTIFY_SOCKET"})
            qunsetenv(key);
    }
    Supervisor supervisor(directory.isEmpty() || !app.arguments().contains("--managed")
                              ? QString{} : directory + "/running.json");
    if (!bus.registerObject("/Supervisor", &supervisor, QDBusConnection::ExportScriptableSlots |
                            QDBusConnection::ExportScriptableSignals) ||
        !bus.registerService("org.akpt.Supervisor"))
        return bus.isConnected() ? 0 : 1;
    bus.connect({}, "/org/freedesktop/DBus/Local", "org.freedesktop.DBus.Local", "Disconnected",
                &app, SLOT(quit()));
    supervisor.restore();
    return app.exec();
}
#include "main.moc"
