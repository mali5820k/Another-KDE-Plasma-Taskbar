// SPDX-License-Identifier: MIT
#include "runtime/ApplicationCatalog.hpp"
#include "runtime/AppImageRecovery.hpp"
#include <QThreadPool>
#include <QImage>
#include <QCryptographicHash>

#ifdef AKPT_XDG_ACTIVATION
#include "runtime/LaunchFeedback.hpp"
#endif
#include <QDirIterator>
#include <QUrl>
#include <QSaveFile>
#include <QLockFile>
#include <QUuid>
#include <QRegularExpression>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QFileInfo>
#include <QFile>
#include <QHash>
#include <QLocale>
#include <QProcess>
#include <QSettings>
#include <QSet>
#include <QStandardPaths>
#include <algorithm>

namespace {
QString shortcutRevision(const QByteArray& bytes) {
    return QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}

QString shortcutCommand(const QString& file, const QString& arguments) {
    const QFileInfo app(file);
    if (!app.isAbsolute() || !app.isFile() || !app.isExecutable() || arguments.count('"') % 2)
        return {};
    auto argv = QProcess::splitCommand(arguments);
    argv.prepend(app.absoluteFilePath());
    for (auto& arg : argv) {
        if (arg.contains('"') || arg.contains('%') || arg.contains('$') || arg.contains('\\') ||
            arg.contains('`'))
            return {};
        arg = '"' + arg + '"';
    }
    return argv.join(' ');
}

QString localizedValue(QSettings& desktop, const QString& key) {
    for (const auto& language : QLocale::system().uiLanguages()) {
        QString normalized = language;
        normalized.replace('-', '_');
        const auto value = desktop.value(QString("%1[%2]").arg(key, normalized)).toString();
        if (!value.isEmpty())
            return value;
        const auto base = normalized.section('_', 0, 0);
        const auto baseValue = desktop.value(QString("%1[%2]").arg(key, base)).toString();
        if (!baseValue.isEmpty())
            return baseValue;
    }
    return desktop.value(key).toString();
}

QStringList expandExec(const QString& command, const QString& name, const QString& icon,
                       const QString& desktopPath) {
    auto words = QProcess::splitCommand(command);
    QStringList result;
    for (auto word : words) {
        if (word == "%f" || word == "%F" || word == "%u" || word == "%U" || word == "%d" || word == "%D" ||
            word == "%n" || word == "%N" || word == "%v" || word == "%m")
            continue;
        if (word == "%i") {
            if (!icon.isEmpty())
                result.append({"--icon", icon});
            continue;
        }
        word.replace("%c", name);
        word.replace("%k", desktopPath);
        word.replace("%%", "%");
        word.remove("%f");
        word.remove("%F");
        word.remove("%u");
        word.remove("%U");
        if (!word.isEmpty())
            result.push_back(word);
    }
    return result;
}

QStringList desktopNames() {
    auto names = QString::fromLocal8Bit(qgetenv("XDG_CURRENT_DESKTOP")).split(':', Qt::SkipEmptyParts);
    if (names.isEmpty())
        names.push_back("KDE");
    return names;
}

bool intersectsDesktop(const QStringList& values, const QStringList& desktops) {
    for (const auto& value : values)
        for (const auto& desktop : desktops)
            if (value.compare(desktop, Qt::CaseInsensitive) == 0)
                return true;
    return false;
}

QString rawDesktopValue(const QString& path, const QString& group, const QString& key) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    QString current;
    while (!file.atEnd()) {
        auto line = QString::fromUtf8(file.readLine()).trimmed();
        if (line.startsWith('[') && line.endsWith(']')) {
            current = line.mid(1, line.size() - 2);
            continue;
        }
        if (current != group || line.startsWith('#'))
            continue;
        const auto equals = line.indexOf('=');
        if (equals > 0 && line.left(equals).trimmed() == key)
            return line.mid(equals + 1).trimmed();
    }
    return {};
}

QString rawLocalizedDesktopValue(const QString& path, const QString& group, const QString& key) {
    for (auto language : QLocale::system().uiLanguages()) {
        language.replace('-', '_');
        auto value = rawDesktopValue(path, group, QString("%1[%2]").arg(key, language));
        if (!value.isEmpty())
            return value;
        value = rawDesktopValue(path, group, QString("%1[%2]").arg(key, language.section('_', 0, 0)));
        if (!value.isEmpty())
            return value;
    }
    return rawDesktopValue(path, group, key);
}

bool sendActivation(const QString& desktopId, const QString& action, const QString& token) {
    auto service = desktopId;
    if (service.endsWith(".desktop"))
        service.chop(8);
    if (service.isEmpty() || service.contains('-'))
        return false;
    auto path = "/" + service;
    path.replace('.', '/');
    path.replace('-', '_');
    auto message = QDBusMessage::createMethodCall(service, path, "org.freedesktop.Application",
                                                  action.isEmpty() ? "Activate" : "ActivateAction");
    QVariantMap platform;
    if (!token.isEmpty())
        platform.insert("activation-token", token);
    if (action.isEmpty())
        message << platform;
    else
        message << action << QVariantList{} << platform;
    return QDBusConnection::sessionBus().send(message);
}
} // namespace

static QString iconSource(const QString& name) {
    return QDir::isAbsolutePath(name) ? QUrl::fromLocalFile(name).toString() : QString{};
}

ApplicationCatalog::ApplicationCatalog(QObject* parent) : QObject(parent) {
#ifdef AKPT_XDG_ACTIVATION
    feedback_ = new LaunchFeedback(this);
#endif
    reload_.setSingleShot(true);
    connect(&reload_, &QTimer::timeout, this, &ApplicationCatalog::refresh);
    files_.observe([this] { reload_.start(250); });
    refresh();
}

QUrl ApplicationCatalog::iconPreview(const QString& path) const {
    return QFileInfo(path).isFile() && QImageReader(path).canRead() ? QUrl::fromLocalFile(path) : QUrl{};
}

QString ApplicationCatalog::localPath(const QUrl& url) const {
    return url.isLocalFile() ? url.toLocalFile() : QString{};
}
void ApplicationCatalog::cancelAppImageSearch() {
    if (search_) {
        search_->cancel();
        delete search_;
        search_ = nullptr;
    }
}

void ApplicationCatalog::searchAppImage(const QString& original, const QString& folder) {
    cancelAppImageSearch();
    QStringList known;
    QString fingerprint;
    for (const auto& entry : entries_) {
        if (entry.appImage.isEmpty())
            continue;
        known.append(entry.appImage);
        if (entry.appImage == original)
            fingerprint = rawDesktopValue(entry.desktopPath, "Desktop Entry", "X-AKPT-AppImageSample");
    }
    QPromise<QVariantList> request;
    request.start();
    search_ = new QFutureWatcher<QVariantList>(this);
    connect(search_, &QFutureWatcher<QVariantList>::finished, this, [this] {
        auto* finished = search_;
        search_ = nullptr;
        finished->deleteLater();
        emit appImageSuggestions(finished->result());
    });
    search_->setFuture(request.future());
    QThreadPool::globalInstance()->start([original, fingerprint, known, folder, job = std::move(request)]() mutable {
        job.addResult(AppImage::locate(original, fingerprint, known, folder, job));
        job.finish();
    });
}

QVariantMap ApplicationCatalog::appImageInfo(uint pid) const {
    return AppImage::inspect(pid);
}

QVariantMap ApplicationCatalog::shortcutDetails(const QString& id) const {
    const auto* entry = find(id);
    if (!entry || entry->revision.isEmpty())
        return {};
    auto words = QProcess::splitCommand(entry->exec);
    if (words.isEmpty())
        return {};
    const auto program = words.takeFirst();
    for (auto& word : words)
        if (word.contains(' '))
            word = '"' + word + '"';
    return {{"name", entry->name}, {"path", program}, {"arguments", words.join(' ')},
            {"directory", entry->directory}, {"icon", entry->iconName}, {"revision", entry->revision},
            {"appImage", !entry->appImage.isEmpty()}, {"missing", !QFileInfo(program).isExecutable()}};
}

QString ApplicationCatalog::updateShortcut(const QString& id, const QString& revision, const QVariantMap& fields) {
    const auto* entry = find(id);
    const QString changed = "This shortcut changed. Reopen it from the taskbar to see the latest settings.";
    if (!entry || entry->revision.isEmpty() || revision.isEmpty() || entry->revision != revision)
        return changed;
    auto pathField = [&](const QString& key) {
        const auto path = fields.value(key).toString().trimmed();
        return path.startsWith("file://") ? QUrl(path).toLocalFile() : path;
    };
    const auto path = pathField("path");
    const auto directory = pathField("directory");
    const auto icon = pathField("icon");
    const auto arguments = fields.value("arguments").toString();
    for (const auto& value : {path, directory, icon, arguments})
        if (value.size() > 2048 || value.contains(QRegularExpression("[\\x00-\\x1f]")) || value.contains('\\'))
            return "Use a single line per field without backslashes.";
    const bool appImage = AppImage::executable(path);
    if (!entry->appImage.isEmpty() && !appImage)
        return "Choose an executable AppImage file. Check its location and execute permission.";
    const auto exec = shortcutCommand(path, arguments);
    if (exec.isEmpty())
        return "Choose an executable file and literal arguments. Use double quotes around arguments with spaces.";
    if (!directory.isEmpty() && (!QDir::isAbsolutePath(directory) || !QDir(directory).exists()))
        return "Choose an existing working directory or leave it blank.";
    if (icon != entry->iconName && icon.contains('/') &&
        (!QFileInfo(icon).isAbsolute() || !QFileInfo(icon).isFile() || !QImageReader(icon).canRead()))
        return "Choose a readable image file or enter a theme icon name.";

    QLockFile lock(entry->desktopPath + ".lock");
    if (!lock.tryLock())
        return "Another update is in progress. Try again.";
    QFile source(entry->desktopPath);
    if (QFileInfo(source).isSymLink() || QFileInfo(source).ownerId() != geteuid() ||
        !source.open(QIODevice::ReadOnly) || source.size() > 1024 * 1024)
        return changed;
    const auto original = source.readAll();
    source.close();
    if (shortcutRevision(original) != revision)
        return changed;

    // Preserve the shortcut identity and all Desktop Action groups verbatim.
    auto lines = original.split('\n');
    int end = 1;
    while (end < lines.size() && !lines[end].startsWith('['))
        ++end;
    if (lines.first() != "[Desktop Entry]" || !lines.mid(0, end).contains("X-AKPT-Shortcut=true"))
        return changed;
    auto setField = [&](const QByteArray& key, const QString& value) {
        const auto prefix = key + '=';
        int index = end;
        for (int i = end - 1; i >= 1; --i) {
            if (lines[i].startsWith(prefix)) {
                index = i;
                lines.removeAt(i);
                --end;
            }
        }
        if (!value.isEmpty()) {
            if (index == end)
                index = lines.indexOf("X-AKPT-Shortcut=true") + 1;
            lines.insert(index, prefix + value.toUtf8());
            ++end;
        }
    };
    setField("Exec", exec);
    setField("Path", directory);
    setField("Icon", icon);
    if (appImage) {
        setField("X-AKPT-AppImage", "true");
        setField("X-AKPT-AppImageSample", AppImage::sample(path));
    }
    const auto bytes = lines.join('\n');
    QSaveFile target(entry->desktopPath);
    if (!target.open(QIODevice::WriteOnly) || target.write(bytes) != bytes.size() || !target.commit())
        return "Could not update the shortcut. Check that its directory is writable.";
    refresh();
    return {};
}

QVariantMap ApplicationCatalog::createShortcut(const QVariantMap& input) {
    auto error = [](QString message) { return QVariantMap{{"error", message}}; };
    const QString name = input.value("name").toString().trimmed();
    const QString dir = input.value("directory").toString().trimmed();
    QString icon = input.value("icon").toString().trimmed();
    const QString identity = input.value("identity").toString().trimmed();
    for (const auto& field : input) {
        const QString text = field.toString();
        if (text.size() > 2048 || text.contains(QRegularExpression("[\\x00-\\x1f]")) || text.contains('\\'))
            return error("Use a single line per field without backslashes.");
    }
    if (name.isEmpty())
        return error("Enter an application name.");
    if (!dir.isEmpty() && (!QDir::isAbsolutePath(dir) || !QDir(dir).exists()))
        return error("Choose an existing working directory.");
    if (!identity.isEmpty() && !taskMetadata(identity).isEmpty())
        return error("That window ID already belongs to a registered application.");
    const auto exec = shortcutCommand(input.value("file").toString(), input.value("arguments").toString());
    if (exec.isEmpty())
        return error("Choose an executable file and literal arguments. Quote spaces with double quotes. Shell "
                     "expansions are unsupported.");
    const auto imagePath = input.value("file").toString();
    const bool appImage = AppImage::executable(imagePath);
    if (input.value("appImage").toBool() && !appImage)
        return error("Choose an executable AppImage file.");
    const bool shared = input.value("desktop").toBool();
    const bool menu = input.value("menu", true).toBool();
    const auto base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    const auto path = base + (shared ? "/applications" : "/akpt/shortcuts");
    const auto id = "org.akpt.Shortcut." + QUuid::createUuid().toString(QUuid::WithoutBraces) + ".desktop";
    const bool bundleIcon = input.value("bundleIcon").toBool() && !icon.isEmpty();
    const auto originalIcon = icon;
    if (bundleIcon)
        icon = base + "/akpt/shortcuts/icons/" + id.chopped(8) + ".png";
    QString entry = "[Desktop Entry]\nVersion=1.0\nType=Application\nName=" + name + "\nExec=" + exec +
                    "\nX-AKPT-Shortcut=true\n";
    if (appImage)
        entry += "X-AKPT-AppImage=true\nX-AKPT-AppImageSample=" + AppImage::sample(imagePath) + "\n";
    if (!icon.isEmpty())
        entry += "Icon=" + icon + "\n";
    if (!dir.isEmpty())
        entry += "Path=" + dir + "\n";
    if (!identity.isEmpty())
        entry += "StartupWMClass=" + identity + "\n";
    if (!menu)
        entry += "NoDisplay=true\n";
    const auto action = input.value("action").toString().trimmed();
    if (!action.isEmpty()) {
        const auto extra =
            shortcutCommand(input.value("actionFile").toString(), input.value("actionArguments").toString());
        if (extra.isEmpty())
            return error("Choose an executable and literal arguments for the extra action.");
        entry += "Actions=custom;\n\n[Desktop Action custom]\nName=" + action + "\nExec=" + extra + "\n";
    }
    if (!QDir().mkpath(path))
        return error("Could not create shortcut directory.");
    if (bundleIcon) {
        QImageReader reader(originalIcon);
        const auto size = reader.size();
        if (size.isEmpty() || size.width() > 4096 || size.height() > 4096)
            return error("The bundled icon is unavailable. Choose another icon or clear the icon field.");
        QSaveFile artwork(icon);
        if (!QDir().mkpath(QFileInfo(icon).absolutePath()) || !artwork.open(QIODevice::WriteOnly) ||
            !reader.read().save(&artwork, "PNG") || !artwork.commit())
            return error("Could not save the bundled icon. Choose another icon or clear the icon field.");
    }
    QSaveFile file(path + "/" + id);
    const auto bytes = entry.toUtf8();
    if (!file.open(QIODevice::WriteOnly) || !file.setPermissions(QFile::ReadOwner | QFile::WriteOwner) ||
        file.write(bytes) != bytes.size() || !file.commit()) {
        if (bundleIcon)
            QFile::remove(icon);
        return error("Could not save shortcut.");
    }
    refresh();
    return {{"id", id}};
}

QVariantList ApplicationCatalog::applications() const {
    QVariantList result;
    for (const auto& entry : entries_) {
        if (!entry.listed)
            continue;
        QVariantList actions;
        for (const auto& action : entry.actions)
            actions.push_back(QVariantMap{{"id", action.id},
                                          {"name", action.name},
                                          {"iconName", action.iconName},
                                          {"iconSource", iconSource(action.iconName)}});
        result.push_back(QVariantMap{{"id", entry.id},
                                     {"name", entry.name},
                                     {"genericName", entry.genericName},
                                     {"iconName", entry.iconName},
                                     {"iconSource", iconSource(entry.iconName)},
                                     {"categories", entry.categories},
                                     {"keywords", entry.keywords},
                                     {"actions", actions}});
    }
    return result;
}

QStringList ApplicationCatalog::categories() const {
    static const QStringList order = {"AudioVideo", "Development", "Education", "HealthFitness",
                                      "Game",       "Graphics",    "Network",   "Office",
                                      "Science",    "Settings",    "System",    "Utility"};
    QStringList result;
    for (const auto& category : order)
        if (std::any_of(entries_.cbegin(), entries_.cend(),
                        [&](const Entry& entry) { return entry.categories.contains(category); }))
            result.push_back(category);
    return result;
}

const ApplicationCatalog::Entry* ApplicationCatalog::find(const QString& desktopId) const {
    auto normalized = desktopId;
    if (normalized.startsWith("applications:"))
        normalized.remove(0, 13);
    const auto it = std::find_if(entries_.cbegin(), entries_.cend(),
                                 [&](const Entry& entry) { return entry.id == normalized; });
    return it == entries_.cend() ? nullptr : &*it;
}

bool ApplicationCatalog::launch(const QString& desktopId) {
    return launchWithCompletion(desktopId, {}, {});
}

bool ApplicationCatalog::launchAction(const QString& desktopId, const QString& actionId) {
    return !actionId.isEmpty() && launchWithCompletion(desktopId, actionId, {});
}

bool ApplicationCatalog::launchWithCompletion(const QString& desktopId, const QString& actionId,
                                               std::function<void(bool)> done) {
    const auto* entry = find(desktopId);
    if (!entry)
        return false;
    if (actionId.isEmpty() && !entry->revision.isEmpty() &&
        !QFileInfo(QProcess::splitCommand(entry->exec).value(0)).isExecutable()) {
        emit shortcutMissing(entry->id);
        return false;
    }
    QString exec = entry->exec, icon = entry->iconName;
    if (!actionId.isEmpty()) {
        const auto action = std::find_if(entry->actions.cbegin(), entry->actions.cend(),
                                         [&](const Action& a) { return a.id == actionId; });
        if (action == entry->actions.cend())
            return false;
        exec = action->exec;
        if (!action->iconName.isEmpty())
            icon = action->iconName;
    }
    auto command = expandExec(exec, entry->name, icon, entry->desktopPath);
    if (entry->terminal && actionId.isEmpty() && !command.isEmpty()) {
        const auto terminal = QStandardPaths::findExecutable("konsole");
        if (terminal.isEmpty())
            command.clear();
        else {
            command.prepend("-e");
            command.prepend(terminal);
        }
    }
    if (command.isEmpty() && !entry->dbusActivatable)
        return false;

    // Snapshot the entry because catalog discovery can run during token delivery.
    auto start = [this, command, id = entry->id, directory = entry->directory, dbus = entry->dbusActivatable,
                  actionId, done](const QString& token) {
        bool ok = dbus && sendActivation(id, actionId, token);
        if (!ok && !command.isEmpty()) {
            QProcess process;
            process.setProgram(command.first());
            process.setArguments(command.mid(1));
            process.setWorkingDirectory(directory);
            auto env = QProcessEnvironment::systemEnvironment();
            env.remove("DESKTOP_STARTUP_ID");
            env.remove("XDG_ACTIVATION_TOKEN");
            if (!token.isEmpty())
                env.insert("XDG_ACTIVATION_TOKEN", token);
            // GUI apps should not inherit the terminal used to diagnose the panel.
            process.setStandardInputFile(QProcess::nullDevice());
            if (!qEnvironmentVariableIntValue("AKPT_FORWARD_APP_OUTPUT")) {
                process.setStandardOutputFile(QProcess::nullDevice());
                process.setStandardErrorFile(QProcess::nullDevice());
            }
            process.setProcessEnvironment(env);
            ok = process.startDetached();
        }
        if (ok && actionId.isEmpty())
            emit launchStarted(id);
        if (done)
            done(ok);
        return ok;
    };
#ifdef AKPT_XDG_ACTIVATION
    if (feedback_->request(entry->id, start))
        return true;
#endif
    return start({});
}

void ApplicationCatalog::refresh() {
    QHash<QString, Entry> discovered;
    QSet<QString> seen, paths;
    const auto currentDesktops = desktopNames();
    QStringList locations;
    for (const auto& root : QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation))
        locations.append(root + "/applications");
    locations.append(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/akpt/shortcuts");
    for (const auto& root : locations) {
        const QDir applications(root);
        if (!applications.exists()) {
            QDir parent(QFileInfo(root).absolutePath());
            if (!parent.exists())
                parent = QDir(QFileInfo(parent.path()).absolutePath());
            if (parent.exists())
                paths.insert(parent.absolutePath());
            continue;
        }
        paths.insert(applications.absolutePath());
        QDirIterator iterator(applications.absolutePath(), {"*.desktop"}, QDir::Files,
                              QDirIterator::Subdirectories);
        while (iterator.hasNext()) {
            const auto path = iterator.next();
            paths.insert(QFileInfo(path).absolutePath());
            auto id = applications.relativeFilePath(path);
            id.replace('/', '-');
            if (seen.contains(id))
                continue;
            seen.insert(id);
            QSettings desktop(path, QSettings::IniFormat);
            desktop.beginGroup("Desktop Entry");
            const bool custom = desktop.value("X-AKPT-Shortcut").toBool();
            const bool listed = !desktop.value("NoDisplay").toBool();
            if (desktop.value("Type").toString() != "Application" || desktop.value("Hidden").toBool() ||
                (!listed && !custom))
                continue;
            const auto directory = custom ? rawDesktopValue(path, "Desktop Entry", "Path")
                                          : desktop.value("Path").toString();
            const auto onlyShowIn =
                rawDesktopValue(path, "Desktop Entry", "OnlyShowIn").split(';', Qt::SkipEmptyParts);
            const auto notShowIn =
                rawDesktopValue(path, "Desktop Entry", "NotShowIn").split(';', Qt::SkipEmptyParts);
            if ((!onlyShowIn.isEmpty() && !intersectsDesktop(onlyShowIn, currentDesktops)) ||
                intersectsDesktop(notShowIn, currentDesktops))
                continue;
            const auto tryExec = desktop.value("TryExec").toString();
            if (!tryExec.isEmpty()) {
                const bool available = QFileInfo(tryExec).isAbsolute()
                                           ? QFileInfo(tryExec).isExecutable()
                                           : !QStandardPaths::findExecutable(tryExec).isEmpty();
                if (!available)
                    continue;
            }
            const auto name = localizedValue(desktop, "Name");
            const auto genericName = localizedValue(desktop, "GenericName");
            const auto exec = rawDesktopValue(path, "Desktop Entry", "Exec");
            const bool dbusActivatable = desktop.value("DBusActivatable").toBool();
            if (name.isEmpty() || (exec.isEmpty() && !dbusActivatable))
                continue;
            QString appImage, revision;
            if (custom && id.startsWith("org.akpt.Shortcut.") && !QFileInfo(path).isSymLink() &&
                QFileInfo(path).ownerId() == geteuid()) {
                const auto base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
                const auto program = QProcess::splitCommand(exec).value(0);
                // Earlier shortcuts have no AppImage marker and may already have moved.
                if ((path == base + "/akpt/shortcuts/" + id || path == base + "/applications/" + id) &&
                    QDir::isAbsolutePath(program)) {
                    QFile file(path);
                    if (file.open(QIODevice::ReadOnly) && file.size() <= 1024 * 1024)
                        revision = shortcutRevision(file.readAll());
                    if (desktop.value("X-AKPT-AppImage").toBool() ||
                        program.endsWith(".appimage", Qt::CaseInsensitive) || AppImage::executable(program))
                        appImage = program;
                }
            }
            const auto categories =
                rawDesktopValue(path, "Desktop Entry", "Categories").split(';', Qt::SkipEmptyParts);
            const auto keywords =
                rawLocalizedDesktopValue(path, "Desktop Entry", "Keywords").split(';', Qt::SkipEmptyParts);
            const auto actionIds =
                rawDesktopValue(path, "Desktop Entry", "Actions").split(';', Qt::SkipEmptyParts);
            const auto iconName = custom ? rawDesktopValue(path, "Desktop Entry", "Icon")
                                         : desktop.value("Icon").toString();
            const auto startupClass = desktop.value("StartupWMClass").toString();
            const bool terminal = desktop.value("Terminal").toBool();
            desktop.endGroup();
            QList<Action> actions;
            for (const auto& actionId : actionIds) {
                desktop.beginGroup("Desktop Action " + actionId);
                const auto actionName = localizedValue(desktop, "Name");
                const auto actionExec = rawDesktopValue(path, "Desktop Action " + actionId, "Exec");
                if (!actionName.isEmpty() && (!actionExec.isEmpty() || dbusActivatable))
                    actions.push_back({actionId, actionName, desktop.value("Icon").toString(), actionExec});
                desktop.endGroup();
            }
            discovered.insert(id, {id, name, genericName, iconName, exec, path, categories, keywords, actions,
                                   dbusActivatable, terminal, startupClass, directory, listed, appImage, revision});
        }
    }
    files_.setPaths(paths);
    entries_ = discovered.values();
    std::sort(entries_.begin(), entries_.end(), [](const Entry& left, const Entry& right) {
        return QString::localeAwareCompare(left.name, right.name) < 0;
    });
    emit applicationsChanged();
}

bool ApplicationCatalog::matchesTrayExecutable(const QString& identity, const QString& executable) const {
    if (QFileInfo(executable).fileName() == "xdg-dbus-proxy")
        return false;
    const auto id = trayMetadata(identity).value("id").toString();
    const auto* entry = find(id);
    if (!entry || executable.isEmpty())
        return false;
    const auto command = QProcess::splitCommand(entry->exec).value(0);
    const auto program = QStandardPaths::findExecutable(command);
    return !program.isEmpty() && QFileInfo(program).canonicalFilePath() == executable;
}

QVariantMap ApplicationCatalog::trayMetadata(QString id) const {
    // Some StatusNotifier clients suffix their application identifier with an instance number.
    id.remove(QRegularExpression("_status_icon_[0-9]+$", QRegularExpression::CaseInsensitiveOption));
    const auto exact = taskMetadata(id);
    if (!exact.isEmpty() || id.size() < 3)
        return exact;
    const Entry* match = nullptr;
    for (const auto& app : entries_) {
        if (app.name.compare(id, Qt::CaseInsensitive) != 0 &&
            !app.id.chopped(8).endsWith("." + id, Qt::CaseInsensitive) &&
            !app.startupClass.endsWith("-" + id, Qt::CaseInsensitive))
            continue;
        if (match)
            return {}; // Never guess between competing applications.
        match = &app;
    }
    return match ? taskMetadata(match->id) : QVariantMap{};
}

QVariantMap ApplicationCatalog::taskMetadata(QString id) const {
    if (id.startsWith("applications:"))
        id.remove(0, 13);
    if (id.isEmpty())
        return {};
    if (!id.endsWith(".desktop"))
        id += ".desktop";
    if (!find(id)) {
        const Entry* match = nullptr;
        for (const auto& entry : entries_) {
            if (entry.id.compare(id, Qt::CaseInsensitive) == 0) {
                match = &entry;
                break;
            }
            if (entry.startupClass.compare(id.chopped(8), Qt::CaseInsensitive) != 0)
                continue;
            if (match)
                return {};
            match = &entry;
        }
        if (match)
            id = match->id;
    }
    for (const auto& entry : entries_) {
        if (entry.id.compare(id, Qt::CaseInsensitive) == 0) {
            QVariantList actions;
            for (const auto& action : entry.actions)
                actions.append(QVariantMap{{"id", action.id}, {"name", action.name}});
            return {{"id", entry.id},
                    {"appImage", !entry.appImage.isEmpty()},
                    {"editable", !entry.revision.isEmpty()},
                    {"name", entry.name},
                    {"genericName", entry.genericName},
                    {"iconName", entry.iconName},
                    {"iconSource", iconSource(entry.iconName)},
                    {"actions", actions}};
        }
    }
    return {};
}
