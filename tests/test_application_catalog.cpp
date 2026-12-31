// SPDX-License-Identifier: MIT
#include "runtime/ApplicationCatalog.hpp"

#include <QCoreApplication>
#include <QEventLoop>
#include <QImage>
#include <QUrl>
#include <QTimer>
#include <QProcess>
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QDebug>
#include <QTemporaryDir>
#include <cstdlib>

int main(int argc, char** argv) {
    QTemporaryDir data;
    if (!data.isValid())
        return EXIT_FAILURE;
    qputenv("XDG_DATA_HOME", data.path().toUtf8());
    qputenv("XDG_DATA_DIRS", (data.path() + "/empty").toUtf8());
    QCoreApplication app(argc, argv);
    if (!QDir().mkpath(data.path() + "/applications"))
        return EXIT_FAILURE;
    QFile desktop(data.path() + "/applications/org.akpt.fixture.desktop");
    if (!desktop.open(QIODevice::WriteOnly))
        return EXIT_FAILURE;
    desktop.write("[Desktop Entry]\nType=Application\nName=Another KDE Plasma Taskbar Fixture\nGenericName=Panel "
                  "Test\nIcon=akpt\nStartupWMClass=vendor-sample\nExec=/bin/"
                  "true\nCategories=Utility;System;\nKeywords=panel;bar;\nActions=Settings;\n\n[Desktop Action "
                  "Settings]\nName=Settings\nIcon=settings-configure\nExec=/bin/true\n");
    desktop.close();
    ApplicationCatalog catalog;
    const auto applications = catalog.applications();
    if (catalog.taskMetadata("ORG.AKPT.FIXTURE").value("id") != "org.akpt.fixture.desktop" ||
        !catalog.taskMetadata("missing").isEmpty())
        return EXIT_FAILURE;
    if (applications.size() != 1) {
        qCritical() << "application count" << applications;
        return EXIT_FAILURE;
    }
    const auto entry = applications.front().toMap();
    if (entry.value("id").toString() != "org.akpt.fixture.desktop" ||
        entry.value("name").toString() != "Another KDE Plasma Taskbar Fixture") {
        qCritical() << entry;
        return EXIT_FAILURE;
    }
    if (entry.value("genericName").toString() != "Panel Test" ||
        !entry.value("categories").toStringList().contains("Utility")) {
        qCritical() << entry;
        return EXIT_FAILURE;
    }
    if (entry.value("actions").toList().size() != 1 || !catalog.categories().contains("System")) {
        qCritical() << entry << catalog.categories();
        return EXIT_FAILURE;
    }
    if (catalog.trayMetadata("sample_status_icon_7").value("iconName") != "akpt" ||
        catalog.taskMetadata("vendor-sample").value("actions").toList().size() != 1 ||
        !catalog.trayMetadata("unknown_status_icon_1").isEmpty())
        return EXIT_FAILURE;
    QObject::connect(&catalog, &ApplicationCatalog::applicationsChanged, &app, &QCoreApplication::quit);
    if (!QFile::copy(desktop.fileName(), data.filePath("applications/new-app.desktop")))
        return EXIT_FAILURE;
    QTimer::singleShot(1500, &app, &QCoreApplication::quit);
    app.exec();
    if (catalog.applications().size() != 2 || !catalog.trayMetadata("sample_status_icon_1").isEmpty())
        return EXIT_FAILURE;
    QVariantMap custom{
        {"name", "Example App"},    {"file", "/bin/true"},          {"arguments", "--example \"two words\""},
        {"directory", data.path()}, {"identity", "example.window"}, {"menu", false},
        {"action", "Other"},        {"actionFile", "/bin/true"}};
    const auto local = catalog.createShortcut(custom).value("id").toString();
    if (local.isEmpty() || !QFile::exists(data.filePath("akpt/shortcuts/" + local)) ||
        !catalog.createShortcut(custom).contains("error") || catalog.applications().size() != 2 ||
        catalog.taskMetadata("example.window").value("id") != local || !catalog.launchAction(local, "custom") ||
        !catalog.launch(local))
        return 2;
    custom["identity"] = "second.window";
    custom["desktop"] = true;
    custom["menu"] = true;
    const auto shared = catalog.createShortcut(custom).value("id").toString();
    if (shared.isEmpty() || !QFile::exists(data.filePath("applications/" + shared)) ||
        catalog.applications().size() != 3)
        return 3;
    const auto validator = QStandardPaths::findExecutable("desktop-file-validate");
    if (!validator.isEmpty() && QProcess::execute(validator, {data.filePath("applications/" + shared)}) != 0)
        return 5;
    custom["identity"] = "other";
    custom["name"] = "Bad\nExec=unexpected";
    if (!catalog.createShortcut(custom).contains("error"))
        return 4;
    // A mounted AppImage with a broken .DirIcon and an embedded desktop entry.
    const auto mount = data.filePath(".mount_sample");
    const auto image = data.filePath("Folder with spaces/Portable Tool.appimage");
    const auto artwork = mount + "/usr/share/icons/hicolor/256x256/apps/portable.png";
    if (!QDir().mkpath(QFileInfo(artwork).absolutePath()) || !QDir().mkpath(QFileInfo(image).absolutePath()) ||
        !QFile::copy("/bin/cat", mount + "/AppRun") || !QFile::copy("/bin/true", image))
        return 6;
    QFile binary(image), entryFile(mount + "/portable.desktop");
    if (!binary.open(QIODevice::ReadWrite) || !binary.seek(8) || binary.write("AI\2", 3) != 3 ||
        !entryFile.open(QIODevice::WriteOnly))
        return 7;
    binary.close();
    entryFile.write("[Desktop Entry]\nName=Portable Tool\nIcon=portable\nExec=temporary --private\n");
    entryFile.close();
    QImage picture(256, 256, QImage::Format_RGB32);
    picture.fill(Qt::blue);
    if (!picture.save(artwork) || !QFile::link("/nonexistent/builder/icon.png", mount + "/.DirIcon"))
        return 8;
    QProcess process;
    QProcessEnvironment env;
    env.insert("APPIMAGE", image);
    env.insert("APPDIR", mount);
    process.setProcessEnvironment(env);
    process.start(mount + "/AppRun", QStringList{});
    if (!process.waitForStarted() || process.write("ready", 5) != 5 || !process.waitForReadyRead())
        return 9;
    const auto detected = catalog.appImageInfo(process.processId());
    QFile::rename(image, image + ".moved");
    const auto missing = catalog.appImageInfo(process.processId());
    process.kill();
    process.waitForFinished();
    if (detected.value("file") != image || detected.value("icon") != artwork ||
        detected.value("name") != "Portable Tool" || !missing.value("missing").toBool() ||
        !missing.value("file").toString().isEmpty() || !QFile::rename(image + ".moved", image))
        return 10;
    process.start("/bin/cat", QStringList{});
    if (!process.waitForStarted() || process.write("ready", 5) != 5 || !process.waitForReadyRead())
        return 11;
    const auto unrelated = catalog.appImageInfo(process.processId());
    process.kill();
    process.waitForFinished();
    if (!unrelated.isEmpty())
        return 12;
    auto form = detected;
    form["identity"] = "portable.test";
    form["bundleIcon"] = true;
    form["arguments"] = "--profile \"two words\"";
    form["action"] = "Other";
    form["actionFile"] = "/bin/true";
    const auto saved = catalog.createShortcut(form).value("id").toString();
    if (saved.isEmpty() || !QDir(mount).removeRecursively())
        return 13;
    catalog.refresh();
    const auto pinned = catalog.taskMetadata("portable.test");
    QFile shortcut(data.filePath("akpt/shortcuts/" + saved));
    if (!shortcut.open(QIODevice::ReadOnly) || pinned.value("id") != saved ||
        !shortcut.readAll().contains(("Exec=\"" + image + "\" \"--profile\" \"two words\"\n").toUtf8()) ||
        QImage(pinned.value("iconName").toString()).pixelColor(0, 0) != QColor(Qt::blue))
        return 14;
    shortcut.close();
    // An on-demand request may be replaced before its worker finishes. Only
    // the last result should arrive, and it must leave the shortcut unchanged.
    const auto search = data.filePath("More apps");
    const auto relocated = search + "/Nested folder/Renamed.AppImage";
    const auto impostor = search + "/Portable Tool.appimage";
    if (!QDir().mkpath(QFileInfo(relocated).absolutePath()) || !QFile::rename(image, relocated) ||
        !QFile::copy(relocated, impostor) || !QFile::copy("/bin/true", search + "/Other.AppImage"))
        return 40;
    QFile different(impostor);
    if (!different.open(QIODevice::Append) || different.write("changed") != 7)
        return 41;
    different.close();
    QEventLoop wait;
    QVariantList suggestions;
    int deliveries = 0;
    QObject::connect(&catalog, &ApplicationCatalog::appImageSuggestions, &wait, [&](const QVariantList& result) {
        ++deliveries;
        suggestions = result;
        wait.quit();
    });
    QTimer::singleShot(3000, &wait, &QEventLoop::quit);
    catalog.searchAppImage(image, data.filePath("empty"));
    catalog.searchAppImage(image, search);
    wait.exec();
    if (deliveries != 1 || suggestions.size() != 1 || suggestions.first().toMap().value("path") != relocated ||
        !suggestions.first().toMap().value("sampled").toBool() || catalog.shortcutDetails(saved).value("path") != image)
        return 42;
    catalog.searchAppImage(data.filePath("unsaved/Portable Tool.appimage"), search);
    wait.exec();
    if (deliveries != 2 || suggestions.size() != 1 || suggestions.first().toMap().value("path") != impostor ||
        suggestions.first().toMap().value("sampled").toBool() || !QFile::rename(relocated, image))
        return 43;
    if (!catalog.createShortcut({{"name", "Wrong file"}, {"file", "/bin/true"}, {"appImage", true}}).contains("error"))
        return 44;
    // Reproduce an older pin created before the AppImage marker was added.
    if (!shortcut.open(QIODevice::ReadWrite))
        return 15;
    auto original = shortcut.readAll();
    original.replace("X-AKPT-AppImage=true\n", "");
    if (!shortcut.resize(0) || !shortcut.seek(0) || shortcut.write(original) != original.size())
        return 16;
    shortcut.close();
    const auto moved = data.filePath("Changed location.AppImage");
    if (!QFile::rename(image, moved))
        return 17;
    catalog.refresh();
    ApplicationCatalog otherEditor;
    auto relocate = [](ApplicationCatalog& editor, const QString& id, const QString& path) {
        auto details = editor.shortcutDetails(id);
        details["path"] = path;
        return editor.updateShortcut(id, details.value("revision").toString(), details);
    };
    QString requested;
    QObject::connect(&catalog, &ApplicationCatalog::shortcutMissing, [&](QString id) { requested = id; });
    if (!catalog.taskMetadata("portable.test").value("appImage").toBool() ||
        !catalog.shortcutDetails(saved).value("missing").toBool() || catalog.launch(saved) ||
        requested != saved || relocate(catalog, saved, "/bin/true").isEmpty() ||
        relocate(catalog, "org.akpt.fixture.desktop", moved).isEmpty() ||
        !shortcut.open(QIODevice::ReadOnly) || shortcut.readAll() != original)
        return 18;
    shortcut.close();
    if (!relocate(catalog, saved, QUrl::fromLocalFile(moved).toString()).isEmpty() ||
        !QFile::copy(moved, image) || relocate(otherEditor, saved, image).isEmpty())
        return 19;
    ApplicationCatalog restarted;
    const auto current = restarted.taskMetadata("portable.test");
    original.replace(image.toUtf8(), moved.toUtf8());
    original.replace("X-AKPT-Shortcut=true\n", "X-AKPT-Shortcut=true\nX-AKPT-AppImage=true\n");
    if (current.value("id") != saved || current.value("iconName") != pinned.value("iconName") ||
        restarted.shortcutDetails(saved).value("path") != moved || !shortcut.open(QIODevice::ReadOnly) ||
        shortcut.readAll() != original || !relocate(restarted, saved, image).isEmpty())
        return 20;
    // Edit an ordinary direct pin, preserving its identity, action and menu visibility.
    const auto fields = restarted.shortcutDetails(local);
    if (fields.value("arguments") != "--example \"two words\"" || !restarted.shortcutDetails("org.akpt.fixture.desktop").isEmpty())
        return 21;
    const auto newDir = data.filePath("New, working directory");
    const auto newIcon = data.filePath("My, new icon.png");
    if (!QDir().mkpath(newDir) || !picture.save(newIcon))
        return 22;
    QVariantMap edits{{"path", "/bin/false"}, {"arguments", "--file \"space here\""},
                      {"directory", newDir}, {"icon", newIcon}};
    const auto revision = fields.value("revision").toString();
    for (const auto& key : {"path", "directory", "icon", "arguments"}) {
        auto invalid = edits;
        invalid[key] = QByteArray(key) == "arguments" ? "bad\nExec=oops" : "/missing/akpt-file";
        if (restarted.updateShortcut(local, revision, invalid).isEmpty())
            return 23;
    }
    if (!restarted.updateShortcut(local, revision, edits).isEmpty() ||
        restarted.updateShortcut(local, revision, fields).isEmpty())
        return 24;
    ApplicationCatalog reopened;
    const auto updated = reopened.shortcutDetails(local);
    for (auto it = edits.cbegin(); it != edits.cend(); ++it)
        if (updated.value(it.key()) != it.value())
            return 25;
    if (reopened.taskMetadata("example.window").value("id") != local ||
        !reopened.launchAction(local, "custom") || reopened.applications().size() != restarted.applications().size())
        return 26;
    auto cleared = updated;
    for (auto key : {"directory", "arguments", "icon"})
        cleared[key] = "";
    if (!reopened.updateShortcut(local, updated.value("revision").toString(), cleared).isEmpty())
        return 27;
    for (auto key : {"directory", "arguments", "icon"})
        if (!reopened.shortcutDetails(local).value(key).toString().isEmpty())
            return 28;
    return EXIT_SUCCESS;
}
