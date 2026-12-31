// SPDX-License-Identifier: MIT
#include "config/LayoutFile.hpp"
#include "runtime/WidgetStore.hpp"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QImage>
#include <QLockFile>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QThread>

#define CHECK(expr)                                                                                          \
    do {                                                                                                     \
        if (!(expr)) {                                                                                       \
            qCritical() << __LINE__ << #expr << store.error();                                               \
            return 1;                                                                                        \
        }                                                                                                    \
    } while (false)

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QTemporaryDir dir;
    qputenv("XDG_CONFIG_HOME", dir.path().toUtf8());
    WidgetStore store, panel;
    int notices = 0;
    QObject::connect(&panel, &WidgetStore::filesChanged, [&] { ++notices; });
    CHECK(dir.isValid());
    const QString id = "sample.clock";
    const auto url = QUrl::fromLocalFile(dir.filePath("sample.akptwidget"));
    const auto image = dir.filePath("clock.png");
    QImage pic(32, 32, QImage::Format_RGB32);
    pic.fill(Qt::cyan);
    CHECK(pic.save(image));
    QVariantMap icon{{"type", "image"}, {"source", QUrl::fromLocalFile(image).toString()}};
    QVariantMap field{{"type", "text"}, {"provider", "ext.example"}, {"field", "text"}};
    QVariantMap action{{"type", "button"},
                       {"action", "provider"},
                       {"actionProvider", "ext.example"},
                       {"target", "increment"}};
    QVariantMap root{{"type", "row"}, {"backgroundImage", QUrl::fromLocalFile(image).toString()}, {"children", QVariantList{icon, field, action}}};
    CHECK(store.exportPackage(url, id, root));
    CHECK(!store.exportPackage(url, id, root));
    CHECK(QFile::remove(image));
    const auto review = store.reviewPackage(url);
    CHECK(review["images"] == 1 && review["providers"].toStringList().contains("ext.example"));
    CHECK(review["actions"].toStringList().size() == 1 && !review["update"].toBool());
    CHECK(!store.installPackage(url, "wrong"));
    QElapsedTimer elapsed;
    elapsed.start();
    CHECK(store.installPackage(url, review["token"].toString()));
    while (!notices && elapsed.elapsed() < 2000) {
        app.processEvents();
        QThread::msleep(2);
    }
    CHECK(notices && panel.ids().contains(id));
    qInfo() << "Package activation to discovery (ms)" << elapsed.elapsed();
    const auto original = panel.runtimeDocument(id);
    auto installed = original["root"].toMap();
    auto path = installed["children"].toList().first().toMap()["source"].toUrl().toLocalFile();
    CHECK(QImage(path) == pic);
    CHECK(installed["backgroundImage"].toUrl().toLocalFile() == path);
    akpt::PanelState state;
    CHECK(state.addPanel({"p", "Main", "HDMI", "bottom", 44, {}}));
    CHECK(state.addElement("p", {"instance", "widget", "Clock", id.toStdString(), "left"}));
    LayoutFile layout(dir.filePath("layout.json"));
    CHECK(layout.write(state.layout()));
    CHECK(!store.installPackage(url, review["token"].toString()));
    installed["spacing"] = 9;
    const auto updated = QUrl::fromLocalFile(dir.filePath("v2.akptwidget"));
    CHECK(store.exportPackage(updated, id, installed));
    const auto update = store.reviewPackage(updated);
    CHECK(update["update"].toBool());
    CHECK(store.create("unfinished") && store.addNode("", "icon"));
    const auto draft = store.document();
    {
        QLockFile busy(dir.filePath("akpt/widgets/" + id + ".json.lock"));
        CHECK(busy.tryLock());
        CHECK(!store.installPackage(updated, update["token"].toString()));
        CHECK(store.error().contains("busy") && store.document() == draft && store.canUndo());
    }
    CHECK(store.installPackage(updated, update["token"].toString()));
    CHECK(!store.canUndo() && !store.canRedo());
    CHECK(panel.runtimeDocument(id)["root"].toMap()["spacing"] == 9 && store.previous(id) == original);
    CHECK(!store.uninstall(id, original));
    const auto current = store.load(id);
    QFile package(updated.toLocalFile());
    CHECK(package.open(QIODevice::ReadOnly));
    auto envelope = QJsonDocument::fromJson(package.readAll()).toVariant().toMap();
    package.close();
    const auto write = [&](const QVariantMap& data) {
        if (!package.open(QIODevice::WriteOnly))
            return false;
        const auto bytes = QJsonDocument::fromVariant(data).toJson();
        const bool success = package.write(bytes) == bytes.size();
        package.close();
        return success;
    };
    auto bad = envelope;
    bad["akptWidget"] = 2;
    CHECK(write(bad) && store.reviewPackage(updated).isEmpty());
    bad = envelope;
    bad["assets"] = QVariantMap{{"../outside", "YQ=="}};
    CHECK(write(bad) && store.reviewPackage(updated).isEmpty());
    bad["assets"] = QVariantMap{{envelope["assets"].toMap().firstKey(), "YWJj"}};
    CHECK(write(bad) && store.reviewPackage(updated).isEmpty());
    CHECK(!store.installPackage(updated, update["token"].toString()) && store.load(id) == current);
    CHECK(package.open(QIODevice::WriteOnly | QIODevice::Truncate));
    CHECK(package.resize(12 * 1024 * 1024 + 1));
    package.close();
    CHECK(store.reviewPackage(updated).isEmpty() && store.load(id) == current);
    CHECK(store.uninstall(id, current) && panel.runtimeDocument(id).isEmpty());
    CHECK(layout.read(state) && state.layout().panels.front().elements.front().plugin == id.toStdString());
    CHECK(QDir().mkpath(dir.filePath("dev/assets")));
    CHECK(QFile::copy(path, dir.filePath("dev/assets/a.png")));
    package.setFileName(dir.filePath("dev/widget.json"));
    const auto folder = QUrl::fromLocalFile(dir.filePath("dev"));
    for (const auto& ref : QStringList{"../clock.png", "assets/../a.png", "file:///tmp/a.png",
                                       "https://invalid/a.png", "assets/link.png"}) {
        if (ref == "assets/link.png")
            CHECK(QFile::link(path, dir.filePath("dev/assets/link.png")));
        icon["source"] = ref;
        CHECK(write({{"id", id}, {"version", 1}, {"root", icon}}) && store.reviewPackage(folder).isEmpty());
    }
    icon["source"] = "assets/a.png";
    CHECK(write({{"id", id}, {"version", 1}, {"root", icon}}));
    CHECK(store.installPackage(folder, store.reviewPackage(folder)["token"].toString()));
    CHECK(panel.runtimeDocument(id)["root"].toMap()["source"].toUrl().toLocalFile() == path);
    QFile gif(dir.filePath("animated.gif"));
    CHECK(gif.open(QIODevice::WriteOnly));
    const auto frames = QByteArray::fromBase64("R0lGODlhBAAEAPAAAP8AAAAAACH/C05FVFNDQVBFMi4wAwEAAAAh+QQAFAAAACwAAAAABAAEAAACBISPCQUAIfkEABQAAAAsAAAAAAQABACAAAD/AAAAAgSEjwkFADs=");
    CHECK(gif.write(frames) == frames.size());
    gif.close();
    const auto animated = QUrl::fromLocalFile(dir.filePath("animated.akptwidget"));
    CHECK(store.exportPackage(animated, "sample.animated", {{"type", "text"}, {"text", "Test"},
        {"backgroundImage", QUrl::fromLocalFile(gif.fileName()).toString()}}));
    CHECK(store.reviewPackage(animated)["images"].toInt() == 1);
    return 0;
}
