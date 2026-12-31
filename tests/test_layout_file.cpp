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
    CHECK(LayoutFile::validOptions("tray", {{"iconSize", 17}, {"limit", 0}, {"desktop", true}}));
    CHECK(!LayoutFile::validOptions("tray", {{"iconSize", 99}}));
    CHECK(LayoutFile::validOptions("launchers", {{"iconSpacing", 8}, {"iconSizes", QVariantMap{{"app.desktop", 28}}}}));
    CHECK(!LayoutFile::validOptions("launchers", {{"iconSizes", QVariantMap{{"app.desktop", 0}}}}));
    CHECK(!LayoutFile::validOptions("tray", {{"iconSpacing", -1}}));
    CHECK(LayoutFile::validOptions("tray", {{"notificationView", "sidebar"}}));
    CHECK(LayoutFile::validOptions("tray", {{"notificationView", "popover"}}));
    CHECK(!LayoutFile::validOptions("tray", {{"notificationView", "other"}}));
    CHECK(!LayoutFile::validOptions("launchers", {{"notificationView", "sidebar"}}));
    CHECK(!LayoutFile::validOptions("tray", {{"desktop", "false"}}));
    CHECK(LayoutFile::validOptions("tray", {{"bluetooth", false}}));
    CHECK(!LayoutFile::validOptions("tray", {{"bluetooth", "yes"}}));
    CHECK(LayoutFile::validOptions("tray", {{"collapser", true}}));
    CHECK(!LayoutFile::validOptions("tray", {{"collapser", "true"}}));
    CHECK(LayoutFile::validOptions("menu", {{"header", QVariantMap{{"showTitle", false}}}}));
    CHECK(!LayoutFile::validOptions("tray", {{"header", QVariantMap{{"showTitle", "false"}}}}));
    CHECK(!LayoutFile::validOptions("menu", {{"favoritesLayout", "bad"}}));
    CHECK(!LayoutFile::validOptions("menu", {{"searchBottom", 1}}));
    CHECK(!LayoutFile::validOptions("menu", {{"columns", 2.5}}));
    CHECK(!LayoutFile::validOptions("menu", {{"entry", QVariantMap{{"type", "script"}}}}));
    CHECK(LayoutFile::validOptions("menu", {{"header", QVariantMap{{"pictureSide", "free"}, {"pictureX", 10000},
        {"pictureY", 0}, {"pictureZ", -1}, {"initials", true}, {"accountPicture", true}}}}));
    CHECK(!LayoutFile::validOptions("menu", {{"header", QVariantMap{{"pictureX", 10001}}}}));
    CHECK(!LayoutFile::validOptions("menu", {{"sessionActions", QVariantList{"unknown"}}}));
    CHECK(!LayoutFile::validOptions("menu", {{"sectionImages", QVariantMap{{"grid", "https://example.invalid/image.png"}}}}));
    CHECK(!LayoutFile::validOptions("launchers", {{"previewWidth", 5200}}));
    CHECK(LayoutFile::validOptions("launchers", {{"activeUnderlineColor", "#3daee9"}}));
    CHECK(!LayoutFile::validOptions("launchers", {{"activeUnderlineColor", "invalid"}}));
    CHECK(LayoutFile::validOptions("launchers", {{"highlightActive", false}, {"showAudioBadge", true}}));
    CHECK(!LayoutFile::validOptions("launchers", {{"showAudioBadge", 1}}));
    CHECK(LayoutFile::validOptions("launchers", {{"showWindowCount", true}}));
    CHECK(!LayoutFile::validOptions("launchers", {{"showWindowCount", 1}}));
    CHECK(LayoutFile::validOptions("launchers", {{"previewDirection", "vertical"}, {"showPreviews", false}}));
    CHECK(!LayoutFile::validOptions("launchers", {{"previewDirection", "diagonal"}}));
    CHECK(!LayoutFile::validOptions("clock", {{"columns", 2}}));
    const auto path = dir.filePath("layout.json");
    LayoutFile manager(path), panel(path);
    akpt::PanelState state, live;
    CHECK(state.addPanel({"p", "Main", "HDMI", "bottom", 44, {"a.desktop"}}));
    CHECK(state.addElement("p", {"menu", "menu", "Applications", "", "left"}));
    CHECK(state.addElement("p", {"tasks", "launchers", "Tasks", "", "center"}));
    auto configured = state.layout();
    configured.panels.front().elements.back().options = R"({"closedHover":"glow","openHover":"tab"})";
    CHECK(!LayoutFile::validOptions("launchers", {{"openHover", "unknown"}}));
    CHECK(!LayoutFile::validOptions("launchers", {{"closedHover", true}}));
    CHECK(!LayoutFile::validOptions("tray", {{"openHover", "tab"}}));
    configured.panels.front().style.distributed = true;
    configured.panels.front().style.adaptiveFloat = true;
    configured.panels.front().style.glass = true;
    configured.panels.front().style.slidePopups = true;
    auto& surface = configured.panels.front().style;
    surface.secondary = "#334433";
    surface.tertiary = "#ff234567";
    CHECK(LayoutFile::validOptions("tray", {{"secondary", "#112233"}}));
    CHECK(!LayoutFile::validOptions("clock", {{"background", "invalid"}}));
    CHECK(!LayoutFile::setArtwork(surface, QVariantMap{{"image", "https://invalid/a.gif"}}));
    CHECK(!LayoutFile::setArtwork(surface, QVariantMap{{"slice", 500}}));
    CHECK(LayoutFile::setArtwork(surface, QVariantMap{{"image", "file:///tmp/test.gif"},
        {"frame", "file:///tmp/edge.png"}, {"slice", 6}, {"follow", true}}));
    CHECK(LayoutFile::validOptions("launchers", {{"displayMode", "icons and names"}, {"hoverEffect", "glow"}}));
    CHECK(LayoutFile::validOptions("launchers", {{"hoverEffect", "brighten"}, {"hoverOpacity", 32}}));
    CHECK(LayoutFile::validOptions("tray", {{"hoverEffect", "brighten"}}));
    CHECK(!LayoutFile::validOptions("tray", {{"hoverEffect", "glow"}}));
    CHECK(!LayoutFile::validOptions("launchers", {{"hoverEffect", "invalid"}}));
    CHECK(!LayoutFile::validOptions("launchers", {{"displayMode", "invalid"}}));
    configured.panels.front().mirrorDisplays = true;
    configured.panels.front().allDisplayTasks = true;
    configured.panels.front().excludedDisplays = {"Dock"};
    configured.panels.front().visibility="overlay";
    configured.panels.front().revealDelay=200;
    configured.panels.front().concealDelay=900;
    auto& menu = configured.panels.front().elements.front();
    CHECK(menu.type == "menu");
    menu.options = R"({"columns":3,"entry":{"type":"text","field":"name","provider":"item"},"favoritesLayout":"side","searchBottom":true})";
    menu.syncId = "menu-link";
    auto peer = configured.panels.front();
    peer.id = "peer";
    configured.panels.push_back(peer);
    configured.groups.push_back({"desk", "Desk", {"p", "peer"}, {}, {"menu-link"}});
    CHECK(manager.write(configured));
    CHECK(panel.read(live));
    CHECK(live.layout().panels.front().elements.back().options == R"({"closedHover":"glow","openHover":"tab"})");
    CHECK(live.layout().panels.back().elements.front().syncId == "menu-link");
    CHECK(live.layout().groups.front().linkIds == std::vector<std::string>{"menu-link"});
    auto conflict = live.layout();
    conflict.panels.back().elements.front().options.clear();
    CHECK(!live.loadLayout(conflict));
    conflict = live.layout();
    auto duplicate = peer.elements.front();
    duplicate.id = "another";
    conflict.panels.back().elements.push_back(duplicate);
    CHECK(!live.loadLayout(conflict));
    CHECK(live.layout().panels.front().style.distributed);
    CHECK(live.layout().panels.front().style.adaptiveFloat);
    CHECK(live.layout().panels.front().style.glass);
    CHECK(live.layout().panels.front().style.slidePopups);
    CHECK(live.layout().panels.front().style.secondary == "#334433");
    CHECK(live.layout().panels.front().style.tertiary == "#ff234567");
    CHECK(live.layout().panels.front().style.artwork == configured.panels.front().style.artwork);
    CHECK(live.layout().panels.front().mirrorDisplays);
    CHECK(live.layout().panels.front().allDisplayTasks);
    CHECK(live.layout().panels.front().excludedDisplays == std::vector<std::string>{"Dock"});
    CHECK(live.layout().panels.front().visibility=="overlay");
    CHECK(live.layout().panels.front().revealDelay==200 && live.layout().panels.front().concealDelay==900);
    CHECK(live.layout().panels.front().elements.front().options ==
          R"({"columns":3,"entry":{"field":"name","provider":"item","type":"text"},"favoritesLayout":"side","searchBottom":true})");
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
