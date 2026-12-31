// SPDX-License-Identifier: MIT
#include "runtime/ProviderBridge.hpp"
#include <QCoreApplication>
#include <cstdio>
#include <QDir>
#include <QProcess>
#include <QTemporaryDir>
#include <QTimer>

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QTemporaryDir dir;
    if (!dir.isValid() || argc != 3)
        return 1;
    qputenv("XDG_CONFIG_HOME", dir.path().toUtf8());
    const auto root = dir.filePath("akpt/providers");
    const auto file = root + "/example.json";
    if (!QDir().mkpath(root) || !QFile::copy(argv[2], file))
        return 2;
    ProviderBridge bridge;
    QProcess service;
    const QString id = "ext.example";
    if (!bridge.ids().contains(id) || bridge.invoke(id, "unknown", "") ||
        bridge.invoke(id, "increment", QString(1025, 'x')))
        return 3;
    if (bridge.invoke(id, "increment", "unexpected") || bridge.invoke(id, "set", "bad") ||
        !bridge.setEnabled(id, false) || !bridge.ids().isEmpty() || bridge.invoke(id, "increment", ""))
        return 7;
    ProviderBridge observer;
    if (!observer.ids().isEmpty() || observer.extensions().size() != 1 || !bridge.setEnabled(id, true))
        return 8;
    const auto duplicate = root + "/duplicate.json";
    if (!QFile::copy(file, duplicate))
        return 9;
    bridge.reload();
    if (!bridge.ids().isEmpty() || bridge.extensions().first().toMap()["issue"].toString().isEmpty())
        return 10;
    QFile::remove(duplicate);
    bridge.reload();
    int stage = 0;
    // D-Bus can announce owner loss before QProcess reaps the previous child.
    const auto restart = [&] {
        if (stage == 3 && bridge.data(id).isEmpty() && service.state() == QProcess::NotRunning) {
            ++stage;
            service.start(argv[1], {});
        }
    };
    QObject::connect(&service, &QProcess::finished, &app, restart, Qt::QueuedConnection);
    QObject::connect(&bridge, &ProviderBridge::changed, &app, [&] {
        const auto value = bridge.data(id).value("text").toString();
        if (stage == 0 && value == "Count: 0") {
            ++stage;
            if (bridge.invoke(id, "increment", "unexpected") || bridge.invoke(id, "set", "bad") ||
                !bridge.invoke(id, "increment", ""))
                app.exit(4);
        } else if (stage == 1 && value == "Count: 1") {
            ++stage;
            if (!bridge.invoke(id, "set", "42"))
                app.exit(11);
        } else if (stage == 2 && value == "Count: 42") {
            ++stage;
            service.terminate();
        } else if (stage == 3 && value.isEmpty()) {
            restart();
        } else if (stage == 4 && value == "Count: 0") {
            ++stage;
            QFile::remove(file);
        } else if (stage == 5 && bridge.ids().isEmpty()) {
            app.exit(bridge.invoke(id, "increment", "") ? 5 : 0);
        }
    });
    service.start(argv[1], {});
    QTimer::singleShot(12000, &app, [&] {
        std::fprintf(stderr, "Provider timeout at stage %d, process state %d\n", stage, int(service.state()));
        app.exit(6);
    });
    const auto result = app.exec();
    service.terminate();
    service.waitForFinished(1000);
    return result;
}
