// SPDX-License-Identifier: MIT
#include "runtime/ProviderBridge.hpp"
#include <QCoreApplication>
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
    int stage = 0;
    QObject::connect(&bridge, &ProviderBridge::changed, &app, [&] {
        const auto value = bridge.data(id).value("text").toString();
        if (stage == 0 && value == "Count: 0") {
            ++stage;
            if (!bridge.invoke(id, "increment", ""))
                app.exit(4);
        } else if (stage == 1 && value == "Count: 1") {
            ++stage;
            service.terminate();
        } else if (stage == 2 && value.isEmpty()) {
            ++stage;
            service.start(argv[1], {});
        } else if (stage == 3 && value == "Count: 0") {
            ++stage;
            QFile::remove(file);
        } else if (stage == 4 && bridge.ids().isEmpty()) {
            app.exit(bridge.invoke(id, "increment", "") ? 5 : 0);
        }
    });
    service.start(argv[1], {});
    QTimer::singleShot(12000, &app, [&] {
        qWarning() << "Timeout at stage" << stage;
        app.exit(6);
    });
    const auto result = app.exec();
    service.terminate();
    service.waitForFinished(1000);
    return result;
}
