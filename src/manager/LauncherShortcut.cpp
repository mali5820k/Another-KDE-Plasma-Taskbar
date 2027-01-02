// SPDX-License-Identifier: MIT
#include "manager/LauncherShortcut.hpp"

#include "manager/KdeShortcut.hpp"
#include <QtConcurrent/QtConcurrentRun>
#include <QFutureWatcher>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingReply>
#include <QDir>
#include <QCoreApplication>
#include <cstdio>
#include <QFile>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>

namespace {
const QString plugin = QStringLiteral("akpt-launcher");

bool installScript() {
    const auto data = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (data.isEmpty())
        return false;
    QDir scripts(data + "/kwin/scripts");
    if (!scripts.mkpath("."))
        return false;

    // Publish both files together. Never overwrite or enable a different
    // script that happens to use our plugin ID.
    const auto target = scripts.filePath(plugin);
    const bool exists = QFileInfo::exists(target);
    QTemporaryDir staging(scripts.filePath(".akpt-XXXXXX"));
    if (!exists && (!staging.isValid() || !QDir(staging.path()).mkpath("contents/code")))
        return false;
    for (const QString& name : {QStringLiteral("metadata.json"), QStringLiteral("contents/code/main.js")}) {
        QFile source(":/packaging/kwin-launcher/" + name);
        if (!exists) {
            if (!source.copy(staging.filePath(name)))
                return false;
        } else {
            QFile current(target + "/" + name);
            if (!source.open(QIODevice::ReadOnly) || !current.open(QIODevice::ReadOnly) ||
                current.size() != source.size() || current.readAll() != source.readAll())
                return false;
        }
    }
    if (exists)
        return true;
    if (!scripts.rename(staging.path(), target))
        return false;
    staging.setAutoRemove(false);
    return true;
}

QDBusMessage scripting(const QString& method) {
    auto request = QDBusMessage::createMethodCall("org.kde.KWin", "/Scripting", "org.kde.kwin.Scripting", method);
    request.setAutoStartService(false);
    return request;
}
} // namespace

LauncherShortcut::LauncherShortcut(QObject* parent) : QObject(parent) {
    // The same action can also be edited in KDE System Settings.
    QDBusConnection::sessionBus().connect("org.kde.kglobalaccel", "/kglobalaccel", "org.kde.KGlobalAccel",
                                          "yourShortcutsChanged", this, SLOT(bindingChanged(QStringList)));
}

void LauncherShortcut::bindingChanged(const QStringList& action) {
    if (action.value(0) == "kwin" && action.value(1) == "AKPT Toggle Launcher")
        refresh();
}

void LauncherShortcut::finish(const QString& message) {
    busy_ = false;
    message_ = message;
    emit changed();
}

QString LauncherShortcut::label(int key) const {
    return KdeShortcut::label(key);
}

void LauncherShortcut::refresh() {
    if (!busy_ && !conflict())
        update(false);
}

void LauncherShortcut::cancel() {
    if (!busy_) {
        owner_.clear();
        finish({});
    }
}

int LauncherShortcut::runInstaller(bool restore) {
    const auto record = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
                        + "/akpt/installer-meta";
    if (restore) {
        const auto result = KdeShortcut::restoreMeta(record);
        if (!result.error.isEmpty())
            std::fprintf(stderr, "%s\n", qPrintable(result.error));
        return result.error.isEmpty() ? 0 : 1;
    }
    if (QFileInfo::exists(record) || !QDir().mkpath(QFileInfo(record).absolutePath()))
        return 1;
    LauncherShortcut shortcut;
    shortcut.installRecord_ = record;
    QObject::connect(&shortcut, &LauncherShortcut::changed, &shortcut, [&] {
        if (shortcut.busy())
            return;
        if (!shortcut.message().isEmpty())
            std::fprintf(stderr, "%s\n", qPrintable(shortcut.message()));
        QCoreApplication::exit(shortcut.message().isEmpty() ? 0 : 1);
    });
    QTimer::singleShot(0, &shortcut, [&] { shortcut.configure(Qt::Key_Meta); });
    return QCoreApplication::exec();
}

void LauncherShortcut::configure(int key) {
    if (busy_)
        return;
    key_ = key;
    owner_.clear();
    if (!key) {
        update(true);
        return;
    }
    writer_ = QStandardPaths::findExecutable("kwriteconfig6");
    if (writer_.isEmpty()) {
        finish(tr("Setup needs KDE’s kwriteconfig6 utility."));
        return;
    }
    busy_ = true;
    message_.clear();
    emit changed();
    checkScript(false);
}

void LauncherShortcut::reassign() {
    if (!busy_ && conflict())
        update(true);
}

void LauncherShortcut::update(bool write) {
    busy_ = true;
    emit changed();
    auto* watch = new QFutureWatcher<KdeShortcut::Result>(this);
    connect(watch, &QFutureWatcherBase::finished, this, [this, watch, write] {
        const auto result = watch->result();
        watch->deleteLater();
        current_ = result.current;
        owner_ = result.conflict;
        if (!result.error.isEmpty()) {
            finish(result.error);
        } else if (conflict()) {
            finish(tr("%1 already runs %2 — %3. Move it to the Start menu?")
                       .arg(label(key_), owner_.value(2), owner_.value(3)));
        } else {
            finish({});
            if (write)
                emit saved();
        }
    });
    watch->setFuture(QtConcurrent::run([write, key = key_, owner = owner_, record = installRecord_] {
        if (write && !record.isEmpty())
            return KdeShortcut::installMeta(record);
        return write ? KdeShortcut::assign(key, owner) : KdeShortcut::read();
    }));
}

void LauncherShortcut::checkScript(bool afterStart) {
    auto request = scripting("isScriptLoaded");
    request << plugin;
    auto* watch = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(request, 3000), this);
    connect(watch, &QDBusPendingCallWatcher::finished, this, [this, watch, afterStart] {
        QDBusPendingReply<bool> result = *watch;
        watch->deleteLater();
        if (result.isError()) {
            finish(tr("Cannot reach KWin scripting. Run setup in your Plasma session."));
        } else if (!afterStart) {
            enable(result.value());
        } else if (!result.value()) {
            finish(tr("Enable the AKPT launcher under System Settings → KWin Scripts, then try again."));
        } else {
            update(true);
        }
    });
}

void LauncherShortcut::enable(bool loaded) {
    if (!installScript()) {
        finish(tr("Could not install the launcher. Check permissions or an existing copy in KWin Scripts. "
                  "Studio leaves modified scripts untouched."));
        return;
    }
    auto* process = new QProcess(this);
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            process->deleteLater();
            finish(tr("Could not start kwriteconfig6. Enable the launcher in KWin Scripts."));
        }
    });
    connect(process, &QProcess::finished, this, [this, process, loaded](int code, QProcess::ExitStatus status) {
        process->deleteLater();
        if (code != 0 || status != QProcess::NormalExit) {
            finish(tr("Could not enable the launcher. Check System Settings → KWin Scripts."));
            return;
        }
        if (loaded) {
            checkScript(true);
            return;
        }
        // KWin's package list may predate this installation. Load the
        // verified file explicitly for this session, then start scripts.
        auto load = scripting("loadScript");
        load << QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
                    + "/kwin/scripts/" + plugin + "/contents/code/main.js" << plugin;
        auto* loader = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(load, 3000), this);
        connect(loader, &QDBusPendingCallWatcher::finished, this, [this, loader] {
            loader->deleteLater();
            auto* watch = new QDBusPendingCallWatcher(
                QDBusConnection::sessionBus().asyncCall(scripting("start"), 3000), this);
            connect(watch, &QDBusPendingCallWatcher::finished, this, [this, watch] {
                watch->deleteLater();
                checkScript(true);
            });
        });
    });
    QTimer::singleShot(5000, process, &QProcess::kill);
    process->start(writer_, {"--file", "kwinrc", "--group", "Plugins", "--key", plugin + "Enabled", "true"});
}
