// SPDX-License-Identifier: MIT
#include "config/LayoutFile.hpp"
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QSaveFile>

namespace {
constexpr int maxBytes = 4 * 1024 * 1024;
std::vector<std::string> strings(const QStringList& list) {
    std::vector<std::string> out;
    for (const auto& s : list)
        out.push_back(s.toStdString());
    return out;
}
QStringList qstrings(const std::vector<std::string>& list) {
    QStringList out;
    for (const auto& s : list)
        out.push_back(QString::fromStdString(s));
    return out;
}
} // namespace

LayoutFile::LayoutFile(QString path) : path_(QFileInfo(path).absoluteFilePath()) {
    auto check = [this] {
        watch(); // QSaveFile replaces the watched inode.
        QFile file(path_);
        if (file.open(QIODevice::ReadOnly) && file.read(maxBytes + 1) != revision_)
            emit modified();
    };
    connect(&watcher_, &QFileSystemWatcher::fileChanged, this, check);
    connect(&watcher_, &QFileSystemWatcher::directoryChanged, this, check);
    watch();
}

void LayoutFile::watch() {
    const auto dir = QFileInfo(path_).absolutePath();
    if (QDir(dir).exists() && !watcher_.directories().contains(dir))
        watcher_.addPath(dir);
    if (QFile::exists(path_) && !watcher_.files().contains(path_))
        watcher_.addPath(path_);
}

QVariantMap LayoutFile::panelMap(const akpt::Panel& p) {
    return QVariantMap{{"id", QString::fromStdString(p.id)},
                       {"name", QString::fromStdString(p.name)},
                       {"display", QString::fromStdString(p.display)},
                       {"edge", QString::fromStdString(p.edge)},
                       {"height", int(p.height)},
                       {"launchers", qstrings(p.launchers)},
                       {"launchersText", qstrings(p.launchers).join(", ")},
                       {"lengthMode", QString::fromStdString(p.lengthMode)},
                       {"lengthValue", int(p.lengthValue)},
                       {"alignment", QString::fromStdString(p.alignment)},
                       {"floatingMargin", int(p.floatingMargin)},
                       {"style", QVariantMap{{"background", QString::fromStdString(p.style.background)},
                                             {"accent", QString::fromStdString(p.style.accent)},
                                             {"radius", p.style.radius}}},
                       {"visibility", QString::fromStdString(p.visibility)},
                       {"regions",
                        [&]() {
                            QVariantList out;
                            for (const auto& r : p.regions)
                                out.append(QVariantMap{{"id", QString::fromStdString(r.id)},
                                                       {"name", QString::fromStdString(r.name)},
                                                       {"start", int(r.start)},
                                                       {"end", int(r.end)},
                                                       {"alignment", QString::fromStdString(r.alignment)}});
                            return out;
                        }()},
                       {"elements", [&]() {
                            QVariantList out;
                            for (const auto& e : p.elements)
                                out.append(QVariantMap{{"id", QString::fromStdString(e.id)},
                                                       {"type", QString::fromStdString(e.type)},
                                                       {"label", QString::fromStdString(e.label)},
                                                       {"plugin", QString::fromStdString(e.plugin)},
                                                       {"regionId", QString::fromStdString(e.regionId)}});
                            return out;
                        }()}};
}

bool LayoutFile::write(const akpt::Layout& layout) {
    if (!QDir().mkpath(QFileInfo(path_).absolutePath()))
        return fail("Cannot create layout directory");
    QLockFile lock(path_ + ".lock");
    if (!lock.tryLock(100))
        return fail("Layout is busy. Retry your edit.");
    QFile current(path_);
    if (current.exists() ? (revision_.isEmpty() || !current.open(QIODevice::ReadOnly) ||
                            current.read(maxBytes + 1) != revision_)
                         : !revision_.isEmpty())
        return fail("Layout changed or is unreadable. Reload before editing.");
    akpt::PanelState validated;
    if (!validated.loadLayout(layout))
        return fail("Invalid layout");
    QJsonArray panelsArray;
    for (const auto& p : validated.layout().panels) {
        QJsonArray apps;
        for (const auto& x : p.launchers)
            apps.append(QString::fromStdString(x));
        QJsonArray elements;
        for (const auto& e : p.elements)
            elements.append(QJsonObject{{"id", QString::fromStdString(e.id)},
                                        {"type", QString::fromStdString(e.type)},
                                        {"label", QString::fromStdString(e.label)},
                                        {"plugin", QString::fromStdString(e.plugin)},
                                        {"region", QString::fromStdString(e.regionId)}});
        QJsonArray regions;
        for (const auto& r : p.regions)
            regions.append(QJsonObject{{"id", QString::fromStdString(r.id)},
                                       {"name", QString::fromStdString(r.name)},
                                       {"start", int(r.start)},
                                       {"end", int(r.end)},
                                       {"alignment", QString::fromStdString(r.alignment)}});
        panelsArray.append(
            QJsonObject{{"elements", elements},
                        {"id", QString::fromStdString(p.id)},
                        {"name", QString::fromStdString(p.name)},
                        {"display", QString::fromStdString(p.display)},
                        {"edge", QString::fromStdString(p.edge)},
                        {"height", int(p.height)},
                        {"launchers", apps},
                        {"regions", regions},
                        {"lengthMode", QString::fromStdString(p.lengthMode)},
                        {"lengthValue", int(p.lengthValue)},
                        {"alignment", QString::fromStdString(p.alignment)},
                        {"floatingMargin", int(p.floatingMargin)},
                        {"style", QJsonObject{{"background", QString::fromStdString(p.style.background)},
                                              {"accent", QString::fromStdString(p.style.accent)},
                                              {"radius", p.style.radius}}},
                        {"visibility", QString::fromStdString(p.visibility)}});
    }
    QJsonArray groupsArray;
    for (const auto& g : layout.groups) {
        QJsonArray members, props;
        for (const auto& x : g.panelIds)
            members.append(QString::fromStdString(x));
        for (const auto& x : g.properties)
            props.append(QString::fromStdString(x));
        groupsArray.append(QJsonObject{{"id", QString::fromStdString(g.id)},
                                       {"name", QString::fromStdString(g.name)},
                                       {"members", members},
                                       {"properties", props}});
    }

    const QJsonObject root{
        {"format", "akpt-layout"}, {"version", 2}, {"panels", panelsArray}, {"groups", groupsArray}};
    const auto bytes = QJsonDocument(root).toJson();
    if (bytes.size() > maxBytes)
        return fail("Layout exceeds 4 MiB");
    if (bytes != revision_) {
        QSaveFile file(path_);
        if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
            return fail("Cannot commit layout: " + file.errorString());
        revision_ = bytes;
    }
    watch();
    error_.clear();
    return true;
}

bool LayoutFile::updatePins(const QString& id, const QStringList& before, const QStringList& after) {
    // Rebase across unrelated edits, but never silently replace another pin edit.
    LayoutFile latest(path_);
    akpt::PanelState state;
    if (!latest.read(state))
        return fail(latest.error());
    for (const auto& panel : state.layout().panels) {
        if (panel.id != id.toStdString())
            continue;
        if (qstrings(panel.launchers) != before)
            return fail("Pins changed. Retry after reloading.");
        if (!state.setLaunchers(id.toStdString(), strings(after)))
            return fail("Invalid pins");
        if (!latest.write(state.layout()))
            return fail(latest.error());
        return true;
    }
    return fail("Panel removed");
}

bool LayoutFile::read(akpt::PanelState& state) {
    QFile file(path_);
    if (!file.open(QIODevice::ReadOnly))
        return fail(file.errorString());
    const auto bytes = file.read(maxBytes + 1);
    if (bytes.size() > maxBytes)
        return fail("Layout exceeds 4 MiB");
    error_ = "Invalid layout. Keeping the last valid configuration.";
    QJsonParseError error;
    auto doc = QJsonDocument::fromJson(bytes, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) {
        fail("Invalid JSON, keeping current layout");
        return false;
    }
    const auto root = doc.object();
    const int version = root.value("version").toInt();
    const auto format = root.value("format").toString();
    if ((format != "akpt-mock" && format != "akpt-layout") || (version != 1 && version != 2) ||
        !root.value("panels").isArray() || !root.value("groups").isArray()) {
        fail("Unsupported layout format, keeping current state");
        return false;
    }
    akpt::Layout layout;
    auto readStrings = [](const QJsonValue& value, std::vector<std::string>& out) -> bool {
        if (!value.isArray())
            return false;
        for (const auto& x : value.toArray()) {
            if (!x.isString())
                return false;
            out.push_back(x.toString().toStdString());
        }
        return true;
    };
    for (const auto& value : root.value("panels").toArray()) {
        if (!value.isObject())
            return false;
        const auto o = value.toObject();
        if (!o.value("id").isString() || !o.value("name").isString() || !o.value("display").isString() ||
            !o.value("edge").isString() || !o.value("height").isDouble())
            return false;
        const int h = o.value("height").toInt(-1);
        if (h < 16 || h > 256)
            return false;
        akpt::Panel p{o.value("id").toString().toStdString(),
                      o.value("name").toString().toStdString(),
                      o.value("display").toString().toStdString(),
                      o.value("edge").toString().toStdString(),
                      static_cast<unsigned>(h),
                      {}};
        if (!readStrings(o.value("launchers"), p.launchers))
            return false;
        if (version >= 2) {
            if (o.value("regions").toArray().isEmpty())
                return false;
            for (const auto& entry : o.value("regions").toArray()) {
                if (!entry.isObject())
                    return false;
                const auto r = entry.toObject();
                if (!r.value("id").isString() || !r.value("name").isString() || !r.value("start").isDouble() ||
                    !r.value("end").isDouble() || !r.value("alignment").isString())
                    return false;
                const int start = r.value("start").toInt(-1), end = r.value("end").toInt(-1);
                if (start < 0 || end < 0 || start > 10000 || end > 10000)
                    return false;
                p.regions.push_back({r.value("id").toString().toStdString(),
                                     r.value("name").toString().toStdString(), static_cast<std::uint16_t>(start),
                                     static_cast<std::uint16_t>(end),
                                     r.value("alignment").toString().toStdString()});
            }
            if (!o.value("lengthMode").isString() || !o.value("lengthValue").isDouble() ||
                !o.value("alignment").isString() || !o.value("floatingMargin").isDouble() ||
                !o.value("visibility").isString())
                return false;
            const int lengthValue = o.value("lengthValue").toInt(-1);
            const int margin = o.value("floatingMargin").toInt(-1);
            if (lengthValue < 0 || lengthValue > 16384 || margin < 0 || margin > 256)
                return false;
            p.lengthMode = o.value("lengthMode").toString().toStdString();
            p.lengthValue = static_cast<unsigned>(lengthValue);
            p.alignment = o.value("alignment").toString().toStdString();
            p.floatingMargin = static_cast<unsigned>(margin);
            p.visibility = o.value("visibility").toString().toStdString();
        }
        if (o.contains("style")) {
            const auto style = o.value("style").toObject();
            if (!style.value("background").isString() || !style.value("accent").isString())
                return false;
            p.style = {style.value("background").toString().toStdString(),
                       style.value("accent").toString().toStdString(), style.value("radius").toInt(-2)};
        }
        if (o.contains("elements")) {
            if (!o.value("elements").isArray())
                return false;
            for (const auto& entry : o.value("elements").toArray()) {
                if (!entry.isObject())
                    return false;
                const auto e = entry.toObject();
                for (const auto& key : {"id", "type", "label", "plugin"})
                    if (!e.value(key).isString())
                        return false;
                const auto region = version >= 2 ? e.value("region").toString().toStdString() : std::string{};
                if (version >= 2 && region.empty())
                    return false;
                p.elements.push_back({e.value("id").toString().toStdString(),
                                      e.value("type").toString().toStdString(),
                                      e.value("label").toString().toStdString(),
                                      e.value("plugin").toString().toStdString(), region});
            }
        }
        layout.panels.push_back(std::move(p));
    }
    for (const auto& value : root.value("groups").toArray()) {
        if (!value.isObject())
            return false;
        const auto o = value.toObject();
        if (!o.value("id").isString() || !o.value("name").isString())
            return false;
        akpt::SyncGroup g{
            o.value("id").toString().toStdString(), o.value("name").toString().toStdString(), {}, {}};
        if (!readStrings(o.value("members"), g.panelIds) || !readStrings(o.value("properties"), g.properties))
            return false;
        layout.groups.push_back(std::move(g));
    }
    if (!state.loadLayout(std::move(layout))) {
        fail("Saved state failed validation; keeping current state");
        return false;
    }

    revision_ = bytes;
    error_.clear();
    watch();
    return true;
}
