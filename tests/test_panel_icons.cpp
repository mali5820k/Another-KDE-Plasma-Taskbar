// SPDX-License-Identifier: MIT
#include "runtime/IconTheme.hpp"
#include <QGuiApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QProcess>
#include <QTemporaryDir>

int main(int argc, char** argv) {
    QGuiApplication app(argc, argv);
    QTemporaryDir home;
    const auto root = home.path();
    if (!home.isValid() || !QDir().mkpath(root + "/applications") ||
        !QDir().mkpath(root + "/icons/breeze/24x24/apps"))
        return 1;
    auto write = [](QString path, QByteArray bytes) {
        QFile file(path);
        return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
    };
    if (!write(root + "/icons/breeze/index.theme", "[Icon "
                                                   "Theme]\nName=Breeze\nDirectories=24x24/apps\n[24x24/"
                                                   "apps]\nSize=24\nType=Fixed\nContext=Applications\n"))
        return 2;
    // The fixture pins these two applications. Give each icon two distinct
    // colors so a monochrome mask cannot satisfy either check.
    const QStringList ids{"org.kde.dolphin.desktop", "org.mozilla.firefox.desktop"};
    const QList<QColor> colors{Qt::red, Qt::green, Qt::blue, Qt::yellow};
    for (int i = 0; i < 2; ++i) {
        const auto path = i ? root + "/file icon.png" : root + "/icons/breeze/24x24/apps/fixture.png";
        QImage icon(24, 24, QImage::Format_RGB32);
        for (int y = 0; y < 24; ++y)
            for (int x = 0; x < 24; ++x)
                icon.setPixelColor(x, y, colors[i * 2 + (x >= 12)]);
        if (!icon.save(path) || !write(root + "/applications/" + ids[i],
                                       "[Desktop Entry]\nName=Fixture\nType=Application\nExec=/bin/true\nIcon=" +
                                           (i ? path.toUtf8() : QByteArray("fixture")) + "\n"))
            return 3;
    }
    // Simulate reopening a themed launcher with different window artwork.
    QIcon::setThemeSearchPaths({root + "/icons"});
    QIcon::setThemeName("breeze");
    const auto artwork = root + "/file icon.png";
    using akpt::runtime::taskIcon;
    if (taskIcon("fixture", "app", {}, {}) != "fixture" ||
        taskIcon("fixture", "app", artwork, {}) != "fixture" ||
        taskIcon("fixture", "app", {}, "other") != "fixture" ||
        taskIcon(artwork, "fixture", {}, {}) != artwork ||
        taskIcon("missing", "fixture", artwork, {}) != "fixture" ||
        taskIcon("missing", "unknown", artwork, {}) != artwork ||
        taskIcon({}, "unknown", {}, "fixture") != "fixture")
        return 10;
    // The pixmaps fallback must preserve light artwork in the item template.
    QImage light(64, 64, QImage::Format_RGB32);
    light.fill(QColor("#f9f8f7"));
    if (!QDir().mkpath(root + "/pixmaps") || !light.save(root + "/pixmaps/fixture-light.png") ||
        !write(root + "/applications/light.desktop",
               "[Desktop Entry]\nName=Light\nType=Application\nExec=/bin/true\nIcon=fixture-light\n"))
        return 6;
    const auto capture = root + "/panel.png";
    qputenv("AKPT_CAPTURE", capture.toUtf8());
    qputenv("XDG_DATA_HOME", root.toUtf8());
    qputenv("XDG_DATA_DIRS", root.toUtf8());
    qputenv("QT_QUICK_CONTROLS_STYLE", "Basic");
    if (QProcess::execute(app.arguments().at(1),
                          {"--preview-window", "--check-render", "--layout", app.arguments().at(2), "--panel-id",
                           "integration-panel", "--exit-after-ms", "300"}) != 0)
        return 4;
    const QImage panel(capture);
    for (const auto& color : colors) {
        int count = 0;
        for (int y = 0; y < panel.height(); ++y)
            for (int x = panel.width() / 4; x < 3 * panel.width() / 4; ++x)
                if (panel.pixelColor(x, y) == color)
                    ++count;
        if (count < 12) {
            qCritical() << "Missing icon color" << color << "in frame" << panel.size();
            return 5;
        }
    }
    QFile layout(app.arguments().at(2));
    if (!layout.open(QIODevice::ReadOnly))
        return 7;
    auto contents = layout.readAll();
    contents.replace("org.kde.dolphin.desktop", "light.desktop");
    contents.replace(R"("type": "launchers")",
                     R"("type": "launchers", "presentation":{"type":"icon","provider":"item","size":24})");
    if (!write(root + "/layout.json", contents) ||
        QProcess::execute(app.arguments().at(1),
                          {"--preview-window", "--check-render", "--layout", root + "/layout.json",
                           "--panel-id", "integration-panel", "--exit-after-ms", "300"}) != 0)
        return 8;
    const QImage rendered(capture);
    int white = 0;
    for (int y = 0; y < rendered.height(); ++y)
        for (int x = rendered.width() / 4; x < 3 * rendered.width() / 4; ++x)
            white += rendered.pixelColor(x, y) == QColor("#f9f8f7");
    return white >= 100 ? 0 : 9;
}
