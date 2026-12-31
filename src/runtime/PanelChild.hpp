// SPDX-License-Identifier: MIT
#pragma once
#include <QElapsedTimer>
#include <QProcess>
#include <QTimer>
#include <csignal>
#include <functional>
#include <sys/prctl.h>
#include <unistd.h>

// One retry budget per logical panel or mirrored output. The owner decides
// whether a delayed retry still belongs to the current layout.
class PanelChild final : public QObject {
    QProcess process;
    QTimer retry, stopDeadline;
    bool desired = true;
    QString phase = "Stopped";
    std::function<void()> changed;

    void transition(const QString& next) {
        phase = next;
        if (changed)
            changed();
    }
    QElapsedTimer clock;
    QList<qint64> failures;
    std::function<bool()> wanted;
    std::function<void()> done;

    void finished(bool failed) {
        stopDeadline.stop();
        if (phase == "Stopping" && desired) {
            // A start arrived during shutdown. Wait for the old PID to exit.
            failures.clear();
            retry.start(0);
            transition("Starting");
            return;
        }
        if (failed && desired) {
            const auto now = clock.elapsed();
            while (!failures.empty() && now - failures.first() >= 30000)
                failures.removeFirst();
            failures.append(now);
            if (failures.size() < 5) {
                transition("Recovering");
                retry.start(2000);
                return;
            }
            qWarning() << "Too many panel failures. Restart from Panel Studio." << process.arguments();
        }
        const bool exhausted = failed && desired;
        desired = false;
        transition(exhausted ? "Failed" : "Stopped");
        done();
    }

  public:
    PanelChild(QObject* owner, const QString& program, const QStringList& arguments,
               std::function<bool()> stillWanted, std::function<void()> stopped)
        : QObject(owner), wanted(std::move(stillWanted)), done(std::move(stopped)) {
        process.setProgram(program);
        process.setArguments(arguments);
        process.setProcessChannelMode(QProcess::ForwardedChannels);
        // Bind only the panel to its owner. Apps launched by the panel must
        // survive a supervisor restart, including detached desktop launchers.
        process.setChildProcessModifier([parent = getpid()] {
            if (prctl(PR_SET_PDEATHSIG, SIGTERM) != 0 || getppid() != parent)
                _exit(1);
        });
        clock.start();
        stopDeadline.setSingleShot(true);
        connect(&stopDeadline, &QTimer::timeout, this, [this] { process.kill(); });
        connect(&process, &QProcess::started, this, [this] {
            if (phase == "Stopping")
                process.terminate();
            else
                transition("Running");
        });
        retry.setSingleShot(true);
        connect(&retry, &QTimer::timeout, this, [this] {
            if (desired && wanted())
                start();
            else
                finished(false);
        });
        connect(&process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
            finished(status == QProcess::CrashExit || code != 0);
        });
        connect(&process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart)
                finished(true);
        });
    }

    bool requested() const { return desired; }
    QString state() const { return phase; }
    void observe(std::function<void()> callback) { changed = std::move(callback); }

    void start() {
        desired = true;
        if (phase == "Stopping") {
            transition("Stopping");
            return;
        }
        transition("Starting");
        process.start();
    }

    void stop(bool restart = false) {
        desired = restart;
        retry.stop();
        transition("Stopping");
        if (process.state() == QProcess::NotRunning) {
            finished(false);
            return;
        }
        // The caller requests a clean exit first. Escalation is scoped to
        // this QProcess, never an application launched from the panel.
        if (!stopDeadline.isActive())
            stopDeadline.start(2500);
    }

    ~PanelChild() override {
        process.disconnect(this);
        if (process.state() != QProcess::NotRunning) {
            process.terminate();
            if (!process.waitForFinished(500))
                process.kill();
        }
    }
};
