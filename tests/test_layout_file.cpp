// SPDX-License-Identifier: MIT
#include "config/LayoutFile.hpp"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QTimer>
#include <QLockFile>
#include <QFile>

#define CHECK(test)                                                                                               \
    do {                                                                                                          \
        if (!(test)) {                                                                                            \
            qCritical() << #test << __LINE__;                                                                     \
            return 1;                                                                                             \
        }                                                                                                         \
    } while (false)

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QTemporaryDir dir;
    CHECK(dir.isValid());
    const auto path = dir.filePath("layout.json");
    LayoutFile manager(path), panel(path);
    akpt::PanelState state, live;
    CHECK(state.addPanel({"p", "Main", "HDMI", "bottom", 44, {"a.desktop"}}));
    CHECK(manager.write(state.layout()));
    CHECK(panel.read(live));
    CHECK(state.setPanelGeometry("p", "right", 58));
    CHECK(manager.write(state.layout()));
    CHECK(!panel.write(live.layout()));
    CHECK(panel.updatePins("p", {"a.desktop"}, {"b.desktop"}));
    CHECK(!manager.write(state.layout()));
    CHECK(!panel.updatePins("p", {"a.desktop"}, {"c.desktop"}));
    CHECK(manager.read(state));
    CHECK(state.layout().panels.front().edge == "right");
    CHECK(state.layout().panels.front().launchers.front() == "b.desktop");
    QLockFile lock(path + ".lock");
    CHECK(lock.tryLock());
    CHECK(!manager.write(state.layout()));
    lock.unlock();
    int notifications = 0;
    QObject::connect(&manager, &LayoutFile::modified, &app, [&] {
        if (manager.read(state))
            ++notifications;
        app.quit();
    });
    for (const auto& name : {"one", "two"}) {
        CHECK(panel.read(live));
        CHECK(live.renamePanel("p", name));
        CHECK(panel.write(live.layout()));
        QTimer timeout;
        timeout.setSingleShot(true);
        QObject::connect(&timeout, &QTimer::timeout, &app, &QCoreApplication::quit);
        timeout.start(1000);
        app.exec();
        CHECK(state.layout().panels.front().name == name);
    }
    CHECK(notifications == 2);
    QFile file(path);
    CHECK(file.open(QIODevice::WriteOnly));
    file.write("{broken");
    file.close();
    CHECK(!manager.read(state));
    CHECK(!manager.write(state.layout()));
    CHECK(state.layout().panels.front().name == "two");
    CHECK(file.open(QIODevice::ReadOnly));
    CHECK(file.readAll() == "{broken");
    file.close();
    CHECK(file.open(QIODevice::WriteOnly));
    file.write(
        R"({"format":"akpt-mock","version":1,"groups":[],"panels":[{"id":"old","name":"Old","edge":"top","display":"DP","height":36,"launchers":[]}]})");
    file.close();
    CHECK(manager.read(state));
    CHECK(manager.write(state.layout()));
    CHECK(panel.read(live));
    CHECK(live.layout().panels.front().regions.size() == 3);
}
