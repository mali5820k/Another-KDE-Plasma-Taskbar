// SPDX-License-Identifier: MIT
#include "runtime/WidgetStore.hpp"
#include <QDir>
#include <QJsonValue>
#include <QUrl>
#include <QFile>
#include <QSaveFile>
#include <QLockFile>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QRegularExpression>
#include <functional>
namespace {
bool validId(const QString& s) {
    return QRegularExpression("^[a-zA-Z0-9][a-zA-Z0-9_.-]{0,63}$").match(s).hasMatch();
}
QStringList types() {
    return {"row",    "column",    "grid",     "text",  "icon", "button",
            "spacer", "separator", "progress", "image", "popup"};
}
bool container(const QString& t) {
    return t == "row" || t == "column" || t == "grid" || t == "popup";
}
QVariantMap builtin(QString id) {
    QString provider = id == "org.akpt.battery"         ? "battery"
                       : id == "org.akpt.systemmonitor" ? "system"
                       : id == "org.akpt.clock"         ? "clock"
                                                        : "";
    if (provider.isEmpty())
        return {};
    if (provider == "clock") {
        const QVariantList lines{QVariantMap{{"type", "text"},
                                             {"provider", "clock"},
                                             {"field", "text"},
                                             {"format", "HH:mm"},
                                             {"fontSize", 13},
                                             {"bold", true},
                                             {"color", "#fafbff"}},
                                 QVariantMap{{"type", "text"},
                                             {"provider", "clock"},
                                             {"field", "date"},
                                             {"format", "MMM d"},
                                             {"fontSize", 11},
                                             {"color", "#c8ced9"}}};
        return {{"version", 1},
                {"id", id},
                {"root", QVariantMap{{"type", "column"}, {"spacing", 0}, {"children", lines}}}};
    }
    return {
        {"version", 1},
        {"id", id},
        {"root", QVariantMap{{"type", "row"},
                             {"children", QVariantList{QVariantMap{
                                              {"type", "text"}, {"provider", provider}, {"field", "text"}}}}}}};
}
QList<int> indices(const QString& path) {
    QList<int> out;
    if (path.isEmpty())
        return out;
    for (const auto& s : path.split('/')) {
        bool ok;
        int n = s.toInt(&ok);
        out.append(ok ? n : -1);
    }
    return out;
}
} // namespace
WidgetStore::WidgetStore(QObject* p) : QObject(p) {
    auto refresh = [this] {
        watch();
        ++revision_;
        emit filesChanged();
        emit changed();
    };
    connect(&files_, &QFileSystemWatcher::directoryChanged, this, refresh);
    connect(&files_, &QFileSystemWatcher::fileChanged, this, refresh);
    watch();
}
void WidgetStore::watch() {
    const auto dir = directory();
    const auto parent = QFileInfo(dir).absolutePath();
    const auto configRoot = QFileInfo(parent).absolutePath();
    if (QDir(parent).exists() && files_.directories().contains(configRoot))
        files_.removePath(configRoot);
    if (!QDir(dir).exists()) {
        const auto closest = QDir(parent).exists() ? parent : configRoot;
        if (QDir(closest).exists() && !files_.directories().contains(closest))
            files_.addPath(closest);
        return;
    }
    if (files_.directories().contains(parent))
        files_.removePath(parent);
    if (!files_.directories().contains(dir))
        files_.addPath(dir);
    const auto watched = files_.files();
    for (const auto& file : QDir(dir).entryList({"*.json"}, QDir::Files | QDir::NoSymLinks)) {
        const auto path = dir + "/" + file;
        if (!watched.contains(path))
            files_.addPath(path);
    }
}
void WidgetStore::commit(const QVariantMap& next) {
    if (document_ != next) {
        undo_.append(document_);
        if (undo_.size() > 64)
            undo_.removeFirst();
        redo_.clear();
        document_ = next;
    }
    error_.clear();
    emit changed();
}
void WidgetStore::undo() {
    if (!canUndo())
        return;
    redo_.append(document_);
    document_ = undo_.takeLast();
    error_.clear();
    emit changed();
}
void WidgetStore::redo() {
    if (!canRedo())
        return;
    undo_.append(document_);
    document_ = redo_.takeLast();
    error_.clear();
    emit changed();
}
bool WidgetStore::moveNode(const QString& path, int delta) {
    return !path.isEmpty() && (delta == 1 || delta == -1) && mutate(path, {}, false, false, delta);
}
QString WidgetStore::directory() const {
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/akpt/widgets";
}
QStringList WidgetStore::ids() const {
    QStringList out = {"org.akpt.clock", "org.akpt.battery", "org.akpt.systemmonitor"};
    for (auto f : QDir(directory()).entryList({"*.json"}, QDir::Files)) {
        f.chop(5);
        if (validId(f) && !out.contains(f))
            out.append(f);
    }
    return out;
}
QVariantMap WidgetStore::load(const QString& id) const {
    if (!validId(id))
        return {};
    QFile f(directory() + "/" + id + ".json");
    if (!f.exists())
        return builtin(id);
    if (!QFileInfo(f).isFile() || !f.open(QIODevice::ReadOnly))
        return {};
    if (f.size() > 256 * 1024)
        return {};
    auto m = QJsonDocument::fromJson(f.readAll()).toVariant().toMap();
    return m.value("id") == id && validate(m) ? m : QVariantMap{};
}
bool WidgetStore::fail(const QString& s) {
    error_ = s;
    emit changed();
    return false;
}
bool WidgetStore::select(const QString& id) {
    auto m = load(id);
    if (m.isEmpty())
        return fail("Widget is missing or invalid");
    undo_.clear();
    redo_.clear();
    document_ = saved_ = m;
    error_.clear();
    emit changed();
    return true;
}
bool WidgetStore::create(const QString& id) {
    if (!validId(id) || ids().contains(id))
        return fail("Choose a unique ID using letters, digits, dots and hyphens");
    undo_.clear();
    redo_.clear();
    saved_.clear();
    document_ = {
        {"id", id},
        {"version", 1},
        {"root", QVariantMap{{"type", "row"},
                             {"children", QVariantList{QVariantMap{{"type", "text"}, {"text", "New widget"}}}}}}};
    error_.clear();
    emit changed();
    return true;
}
bool WidgetStore::validate(const QVariantMap& doc, QString* err) {
    auto reject = [&](const QString& why) {
        if (err)
            *err = why;
        return false;
    };
    if (QJsonValue::fromVariant(doc.value("version")).toInt(-1) != 1 ||
        doc.value("id").typeId() != QMetaType::QString || !validId(doc.value("id").toString()))
        return reject("Expected widget version 1 and a valid ID");
    int count = 0;
    std::function<bool(const QVariantMap&, int)> check = [&](const QVariantMap& node, int depth) {
        const auto type = node.value("type").toString();
        if (++count > 128 || depth > 12)
            return reject("Maximum 128 components and 12 nested levels");
        if (!types().contains(type))
            return reject("Unknown component: " + type);
        if (node.contains("children") &&
            (!container(type) || node.value("children").typeId() != QMetaType::QVariantList))
            return reject(type + " cannot contain these children");
        const auto action = node.value("action").toString();
        if (!action.isEmpty() && action != "launch" && action != "provider" && action != "none")
            return reject("Unknown action: " + action);
        for (const auto key :
             {"text", "hint", "target", "provider", "field", "argument", "icon", "source", "action", "format",
              "fontFamily", "color", "fill", "hoverFill", "pressedFill", "borderColor"}) {
            if (!node.contains(key))
                continue;
            if (node.value(key).typeId() != QMetaType::QString || node.value(key).toString().size() > 4096)
                return reject(QString("Invalid text property: ") + key);
        }
        if (node.value("argument").toString().size() > 1024)
            return reject("Action argument exceeds 1024 characters");
        for (const auto key : {"animate", "hideUnavailable", "bold"})
            if (node.contains(key) && node.value(key).typeId() != QMetaType::Bool)
                return reject(QString("Expected checkbox: ") + key);
        const QUrl url(node.value("source").toString());
        if (!url.isEmpty() &&
            (!url.isLocalFile() || !url.host().isEmpty() || !QDir::isAbsolutePath(url.toLocalFile())))
            return reject("Images must use an absolute local file URL");
        static const QMap<QString, QPair<int, int>> ranges = {
            {"width", {0, 4096}},    {"height", {0, 4096}},    {"size", {1, 1024}},         {"fontSize", {8, 96}},
            {"columns", {1, 12}},    {"padding", {0, 32}},     {"radius", {0, 32}},         {"spacing", {0, 128}},
            {"duration", {0, 2000}}, {"borderWidth", {0, 16}}, {"opacityPercent", {0, 100}}};
        for (auto it = ranges.cbegin(); it != ranges.cend(); ++it) {
            if (!node.contains(it.key()))
                continue;
            const auto n = QJsonValue::fromVariant(node.value(it.key())).toInt(-1);
            if (n < it->first || n > it->second)
                return reject(
                    QString("%1 must be between %2 and %3").arg(it.key()).arg(it->first).arg(it->second));
        }
        for (const auto& child : node.value("children").toList())
            if (!check(child.toMap(), depth + 1))
                return false;
        return true;
    };
    return check(doc.value("root").toMap(), 0);
}
bool WidgetStore::write(const QString& path) {
    QString reason;
    if (!validate(document_, &reason))
        return fail(reason);
    const auto bytes = QJsonDocument::fromVariant(document_).toJson();
    if (bytes.size() > 256 * 1024)
        return fail("Widget exceeds 256 KiB");
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
        return fail("Cannot save widget: " + file.errorString());
    error_.clear();
    return true;
}

bool WidgetStore::save() {
    const auto id = document_.value("id").toString();
    if (!validId(id) || !QDir().mkpath(directory()))
        return fail("Invalid ID or widget directory");
    const auto path = directory() + "/" + id + ".json";
    QLockFile lock(path + ".lock");
    if (!lock.tryLock(100))
        return fail("Widget is busy");
    if (load(id) != saved_ || (saved_.isEmpty() && QFile::exists(path)))
        return fail("Widget changed on disk. Export your edits or reload before saving.");
    if (!write(path))
        return false;
    saved_ = document_;
    watch();
    ++revision_;
    emit filesChanged();
    emit changed();
    return true;
}

bool WidgetStore::importWidget(const QUrl& url, const QString& newId) {
    QFile file(url.toLocalFile());
    if (!url.isLocalFile() || !url.host().isEmpty() || !QFileInfo(file).isFile() ||
        !file.open(QIODevice::ReadOnly) || file.size() > 256 * 1024)
        return fail("Choose a local JSON file up to 256 KiB");
    auto candidate = QJsonDocument::fromJson(file.read(256 * 1024 + 1)).toVariant().toMap();
    QString reason;
    if (!validate(candidate, &reason))
        return fail(reason);
    if (!newId.isEmpty())
        candidate["id"] = newId;
    if (!validate(candidate, &reason))
        return fail(reason);
    if (ids().contains(candidate.value("id").toString()))
        return fail("Enter a new ID to import a copy");
    document_ = candidate;
    saved_.clear();
    undo_.clear();
    redo_.clear();
    error_.clear();
    emit changed();
    return true;
}

bool WidgetStore::exportWidget(const QUrl& url) {
    const auto path = url.toLocalFile();
    if (!url.isLocalFile() || !url.host().isEmpty() || !path.endsWith(".json", Qt::CaseInsensitive))
        return fail("Choose a local .json file");
    if (QFile::exists(path))
        return fail("Choose a new filename to avoid overwriting existing data");
    if (!write(path))
        return false;
    emit changed();
    return true;
}
QVariantMap WidgetStore::node(const QString& path) const {
    auto n = document_.value("root").toMap();
    for (int i : indices(path)) {
        auto children = n.value("children").toList();
        if (i < 0 || i >= children.size())
            return {};
        n = children.at(i).toMap();
    }
    return n;
}
QVariantList WidgetStore::tree() const {
    QVariantList out;
    std::function<void(QVariantMap, QString, int)> walk = [&](QVariantMap n, QString path, int depth) {
        if (n.isEmpty())
            return;
        out.append(QVariantMap{
            {"path", path},
            {"label", QString(depth * 3, ' ') + n.value("type").toString() + " " + n.value("text").toString()}});
        auto c = n.value("children").toList();
        for (int i = 0; i < c.size(); ++i)
            walk(c[i].toMap(), path.isEmpty() ? QString::number(i) : path + "/" + QString::number(i), depth + 1);
    };
    walk(document_.value("root").toMap(), {}, 0);
    return out;
}
bool WidgetStore::mutate(const QString& path, const QVariantMap& props, bool remove, bool add, int delta) {
    auto ix = indices(path);
    if (remove && ix.isEmpty())
        return fail("Cannot remove root");
    bool ok = true;
    std::function<QVariantMap(QVariantMap, int)> edit = [&](QVariantMap n, int depth) {
        if (depth == ix.size()) {
            if (add) {
                if (!container(n.value("type").toString())) {
                    ok = false;
                    return n;
                }
                auto c = n.value("children").toList();
                c.append(props);
                n["children"] = c;
            } else
                for (auto i = props.begin(); i != props.end(); ++i)
                    if (i.key() != "children" && (i.key() != "type" || (container(n.value("type").toString()) &&
                                                                        container(i.value().toString()))))
                        n[i.key()] = i.value();
            return n;
        }
        auto c = n.value("children").toList();
        int i = ix[depth];
        if (i < 0 || i >= c.size()) {
            ok = false;
            return n;
        }
        if (delta && depth == ix.size() - 1) {
            if (i + delta < 0 || i + delta >= c.size()) {
                ok = false;
                return n;
            }
            c.swapItemsAt(i, i + delta);
        } else if (remove && depth == ix.size() - 1)
            c.removeAt(i);
        else
            c[i] = edit(c[i].toMap(), depth + 1);
        n["children"] = c;
        return n;
    };
    auto candidate = document_;
    candidate["root"] = edit(document_.value("root").toMap(), 0);
    QString e;
    if (!ok || !validate(candidate, &e))
        return fail(e.isEmpty() ? "Invalid selection or parent" : e);
    commit(candidate);
    return true;
}
bool WidgetStore::setNode(const QString& path, const QVariantMap& props) {
    return mutate(path, props, false, false);
}
bool WidgetStore::addNode(const QString& path, const QString& type) {
    return mutate(path, {{"type", type}, {"text", type == "text" ? "Text" : ""}}, false, true);
}
bool WidgetStore::removeNode(const QString& path) {
    return mutate(path, {}, true, false);
}
