// SPDX-License-Identifier: MIT
#include "manager/PlasmaBanners.hpp"
#include <QProcess>
#include <QStandardPaths>
#include <QTimer>

QStringList PlasmaBanners::positions() const {
    // Keep the order of PopupPosition in Plasma's notificationsettings.kcfg.
    return {"CloseToWidget", "TopLeft", "TopCenter", "TopRight", "BottomLeft", "BottomCenter", "BottomRight"};
}

void PlasmaBanners::refresh() {
    if (!busy_)
        run(false, {});
}

void PlasmaBanners::apply(const QString& position) {
    if (!busy_ && positions().contains(position) && position != position_)
        run(true, position);
}

void PlasmaBanners::run(bool write, const QString& requested) {
    error_.clear();
    const auto reader = QStandardPaths::findExecutable("kreadconfig6");
    const auto writer = QStandardPaths::findExecutable("kwriteconfig6");
    if (reader.isEmpty() || writer.isEmpty()) {
        busy_ = false;
        error_ = tr("Use Plasma’s Notifications settings. Studio needs kreadconfig6 and kwriteconfig6.");
        emit changed();
        return;
    }
    busy_ = true;
    emit changed();
    QStringList args{"--file", "plasmanotifyrc", "--group", "Notifications", "--key", "PopupPosition"};
    if (write)
        args << "--notify" << requested;
    else
        args << "--default" << "CloseToWidget";

    auto* process = new QProcess(this);
    auto complete = [this, process, write, requested](bool ok) {
        process->deleteLater();
        if (write && ok) {
            // Read back the effective value in case a desktop policy locked it.
            run(false, requested);
            return;
        }
        busy_ = false;
        if (!ok) {
            error_ = write ? tr("Couldn’t save the Plasma banner position.")
                           : tr("Couldn’t read the Plasma banner position.");
        } else {
            const auto value = QString::fromUtf8(process->readAllStandardOutput()).trimmed();
            bool numeric = false;
            const int index = value.toInt(&numeric);
            position_ = numeric ? positions().value(index) : value;
            if (!positions().contains(position_))
                error_ = tr("Plasma uses an unrecognized position.");
            else if (!requested.isEmpty() && requested != position_)
                error_ = tr("Plasma didn’t accept that position. Check System Settings.");
        }
        emit changed();
    };
    connect(process, &QProcess::errorOccurred, this, [complete](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            complete(false);
    });
    connect(process, &QProcess::finished, this, [complete](int code, QProcess::ExitStatus status) {
        complete(status == QProcess::NormalExit && code == 0);
    });
    QTimer::singleShot(3000, process, &QProcess::kill);
    process->start(write ? writer : reader, args);
}
