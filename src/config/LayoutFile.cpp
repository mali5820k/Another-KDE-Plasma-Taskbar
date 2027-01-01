// SPDX-License-Identifier: MIT
#include "config/LayoutFile.hpp"
#include "runtime/WidgetStore.hpp"
#include <QDir>
#include <QRegularExpression>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QSaveFile>

namespace {
QJsonObject presentation(const akpt::PanelElement& element) {
    return element.presentation.empty()
               ? QJsonObject{}
               : QJsonDocument::fromJson(QByteArray::fromStdString(element.presentation)).object();
}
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
    watcher_.observe(check);
    watch();
}

void LayoutFile::watch() {
    const auto dir = QFileInfo(path_).absolutePath();
    QSet<QString> paths;
    if (QDir(dir).exists())
        paths.insert(dir);
    if (QFile::exists(path_))
        paths.insert(path_);
    watcher_.setPaths(paths);
}

static bool localPicture(const QVariant& value) {
    const QUrl url(value.toString());
    return value.typeId() == QMetaType::QString && value.toString().size() <= 4096 &&
           url.isLocalFile() && url.host().isEmpty() && QDir::isAbsolutePath(url.toLocalFile()) &&
           QStringList{"png","jpg","jpeg","webp","gif"}.contains(QFileInfo(url.toLocalFile()).suffix().toLower());
}

bool LayoutFile::setArtwork(akpt::PanelStyle& style, const QVariant& value) {
    if (value.isValid() && value.typeId() != QMetaType::QVariantMap)
        return false;
    const auto fields = value.toMap();
    for (auto it = fields.cbegin(); it != fields.cend(); ++it) {
        const auto& key = it.key();
        if (key == "image" || key == "hover" || key == "pressed" || key == "frame") {
            if (!localPicture(*it))
                return false;
        } else if (key == "fit") {
            if (!QStringList{"cover", "fit", "stretch", "tile"}.contains(it->toString()))
                return false;
        } else if (key == "slice") {
            int n = QJsonValue::fromVariant(*it).toInt(-1);
            if (n < 0 || n > 128)
                return false;
        } else if ((key != "follow" && key != "paused") || it->typeId() != QMetaType::Bool) {
            return false;
        }
    }
    style.artwork = fields.isEmpty() ? std::string{} :
        QJsonDocument(QJsonObject::fromVariantMap(fields)).toJson(QJsonDocument::Compact).toStdString();
    return true;
}

static QVariantMap styleMap(const akpt::PanelStyle& style) {
    QVariantMap result{{"background", QString::fromStdString(style.background)},
                       {"accent", QString::fromStdString(style.accent)},
                       {"borderColor", QString::fromStdString(style.borderColor)},
                       {"borderWidth", style.borderWidth}, {"distributed", style.distributed},
                       {"radius", style.radius}};
    if (style.adaptiveFloat) result["adaptiveFloat"] = true;
    if (style.glass) result["glass"] = true;
    if (style.slidePopups) result["slidePopups"] = true;
    if (!style.secondary.empty()) result["secondary"] = QString::fromStdString(style.secondary);
    if (!style.tertiary.empty()) result["tertiary"] = QString::fromStdString(style.tertiary);
    if (!style.artwork.empty())
        result["artwork"] = QJsonDocument::fromJson(QByteArray::fromStdString(style.artwork)).object().toVariantMap();
    return result;
}

static bool validHeader(const QVariant& value, bool menu) {
    if (value.typeId() != QMetaType::QVariantMap) return false;
    const auto header = value.toMap();
    static const QMap<QString,QPair<int,int>> ranges{
        {"size",{10,36}},{"userSize",{10,28}},{"pictureSize",{16,72}},
        {"padding",{0,16}},{"radius",{0,24}},{"height",{0,108}}};
    for (auto it=header.cbegin();it!=header.cend();++it) {
        const auto& k = it.key();
        if (menu && (k == "pictureX" || k == "pictureY" || k == "pictureZ" || k == "ringWidth" || k == "pictureSize")) {
            const int n = QJsonValue::fromVariant(*it).toInt(-101);
            if (k == "pictureZ" ? n < -100 || n > 100 :
                k == "pictureSize" ? n < 16 || n > 160 : n < 0 || n > (k == "ringWidth" ? 8 : 10000))
                return false;
            continue;
        }
        if (menu && (k == "pictureLocked" || k == "snap" || k == "accountName" || k == "initials" || k == "accountPicture") && it->typeId() == QMetaType::Bool) continue;
        if (menu && k == "pictureSide" && it->toString() == "free") continue;
        if (ranges.contains(k)) {
            const int n=QJsonValue::fromVariant(*it).toInt(-1);
            if(n<ranges[k].first || n>ranges[k].second)return false;
            continue;
        }
        if((k=="bold" || k=="italic" || k=="showTitle") && it->typeId()==QMetaType::Bool)continue;
        if(it->typeId()!=QMetaType::QString)return false;
        const auto s=it->toString();
        if((k=="title" || k=="family" || k=="user") && s.size()<=100)continue;
        if((k=="color" || k=="fill" || k=="userColor" || (menu && k=="ringColor")) &&
           QRegularExpression("^(transparent|#[a-fA-F0-9]{6}([a-fA-F0-9]{2})?)$").match(s).hasMatch())continue;
        if(k=="align" && QStringList{"left","center","right"}.contains(s))continue;
        if(k=="position" && QStringList{"left","right","above","below"}.contains(s))continue;
        if(k=="pictureSide" && QStringList{"left","right"}.contains(s))continue;
        if (k == "picture" && localPicture(*it)) continue;
        return false;
    }
    return true;
}

bool LayoutFile::validOptions(const std::string& type, const QVariantMap& options) {
    for (auto it = options.cbegin(); it != options.cend(); ++it) {
        const auto& key = it.key();
        const int value = QJsonValue::fromVariant(*it).toInt(-1);
        if ((type == "clock" || type == "tray" || type == "launchers" || type == "menu") &&
            (key == "background" || key == "secondary" || key == "tertiary" || key == "primary") &&
            QRegularExpression("^#[a-fA-F0-9]{6}([a-fA-F0-9]{2})?$").match(it->toString()).hasMatch())
            continue;
        if (key == "studioName" && it->typeId() == QMetaType::QString && it->toString().size() <= 80)
            continue;
        if (type == "launchers" && key == "displayMode" &&
            QStringList{"icons", "icons and names", "names only", "details"}.contains(it->toString()))
            continue;
        if (type == "launchers" && (key == "openHover" || key == "closedHover") &&
            QStringList{"tab", "highlight", "brighten", "glow", "none"}.contains(it->toString()))
            continue;
        if (key == "hoverEffect" && (type == "launchers" || type == "tray") &&
            (QStringList{"highlight", "brighten", "none"}.contains(it->toString()) ||
             (type == "launchers" && it->toString() == "glow")))
            continue;
        if (key=="header" && (type=="menu" || type=="clock" || type=="tray") && validHeader(*it, type == "menu"))
            continue;
        if (type == "menu") {
            if (key == "favoritesLayout" && QStringList{"strip", "side", "tiles", "home"}.contains(it->toString()))
                continue;
            if ((key == "searchBottom" || key == "powerMenu") && it->typeId() == QMetaType::Bool)
                continue;
            if (key == "sessionActions" && it->typeId() == QMetaType::QVariantList) {
                const auto actions = it->toList();
                QStringList seen;
                for (const auto& a : actions) {
                    if (!QStringList{"lock", "logout", "switchUser", "sleep", "hibernate", "restart", "shutdown"}.contains(a.toString()) ||
                        seen.contains(a.toString())) return false;
                    seen.append(a.toString());
                }
                continue;
            }
            if (key == "sectionImages" && it->typeId() == QMetaType::QVariantMap) {
                const auto images = it->toMap();
                for (auto n = images.cbegin(); n != images.cend(); ++n)
                    if (!QStringList{"container", "header", "search", "favorites", "categories", "grid"}.contains(n.key()) ||
                        !localPicture(*n))
                        return false;
                continue;
            }
            if (key == "sectionNames" && it->typeId() == QMetaType::QVariantMap) {
                const auto names = it->toMap();
                for (auto n = names.cbegin(); n != names.cend(); ++n)
                    if (!QStringList{"container", "header", "search", "favorites", "categories", "grid", "entry"}.contains(n.key()) ||
                        n->typeId() != QMetaType::QString || n->toString().size() > 80)
                        return false;
                continue;
            }
            if (key == "content") {
                const auto tree = it->toMap();
                if (tree.value("type") != "column" || !WidgetStore::validRoot(tree))
                    return false;
                const QStringList slotsAllowed{"header", "search", "categories", "favorites", "grid", "footer"};
                for (const auto& child : tree.value("children").toList())
                    if (!slotsAllowed.contains(child.toMap().value("menuSlot", "header").toString()))
                        return false;
                continue;
            }
            if (key == "entry" && WidgetStore::validRoot(it->toMap()))
                continue;
            if (key == "placeholder" && it->typeId() == QMetaType::QString && it->toString().size() <= 80)
                continue;
            if (key == "favoriteWidth" && value >= 64 && value <= 180)
                continue;
            if (key == "columns" && value >= 1 && value <= 5)
                continue;
            if (key == "rowHeight" && value >= 36 && value <= 144)
                continue;
            if (key == "width" && value >= 300 && value <= 960)
                continue;
            if (key == "height" && value >= 300 && value <= 1000)
                continue;
            if ((key == "categories" || key == "search" || key == "favorites" || key == "descriptions") &&
                it->typeId() == QMetaType::Bool)
                continue;
        }
        if (type == "launchers" || type == "tray") {
            if (type == "tray" && key == "notificationFallback" && it->typeId() == QMetaType::Bool)
                continue;
            if (type == "tray" && key == "notificationView" && (*it == "sidebar" || *it == "popover"))
                continue;
            if (key == "iconSpacing" && value >= 0 && value <= 36)
                continue;
            if (key == "iconSize" && value >= 12 && value <= 64)
                continue;
            if (key == "itemRadius" && value >= 0 && value <= 32)
                continue;
            if (key == "hoverOpacity" && value >= 0 && value <= 100)
                continue;
            if (key == "iconSizes" && type == "launchers" && it->typeId() == QMetaType::QVariantMap) {
                const auto sizes = it->toMap();
                if (sizes.size()>256) return false;
                for (auto i=sizes.cbegin();i!=sizes.cend();++i) {
                    int px=QJsonValue::fromVariant(i.value()).toInt(-1);
                    if (i.key().isEmpty() || i.key().size()>512 || px<12 || px>64) return false;
                }
                continue;
            }
        }
        if (type == "launchers") {
            if ((key == "showPreviews" || key == "previewClose" || key == "showWindowCount" ||
                 key == "highlightActive" || key == "showNotificationBadge" || key == "showAudioBadge") && it->typeId() == QMetaType::Bool) continue;
            if (key == "previewDirection" && QStringList{"horizontal", "vertical"}.contains(it->toString())) continue;
            if (key == "previewLayout" && QStringList{"stacked", "compact"}.contains(it->toString())) continue;
            if (key == "previewWidth" && value >= 240 && value <= 520) continue;
            if (key == "previewHeight" && value >= 80 && value <= 260) continue;
            if (key == "previewRadius" && value >= 0 && value <= 28) continue;
            if ((key == "previewFill" || key == "activeUnderlineColor") &&
                QRegularExpression("^#[a-fA-F0-9]{6}([a-fA-F0-9]{2})?$").match(it->toString()).hasMatch()) continue;
        }
        if(type=="launchers" && key=="hoverDelay" && value>=100 && value<=3000) continue;
        if(type=="launchers" && (key=="livePreviews" || key=="displace") && it->typeId()==QMetaType::Bool) continue;
        if(type=="launchers" && ((key=="magnification" && value>=100 && value<=200) ||
           (key=="influence" && value>=0 && value<=5))) continue;
        if (type == "launchers" && key == "style" && (it->toString() == "flat" || it->toString() == "boxed"))
            continue;
        if (type == "separator" && key == "hidden" && it->typeId() == QMetaType::Bool)
            continue;
        if (type == "tray") {
            if (key == "limit" && value >= 0 && value <= 32)
                continue;
            if (QStringList{"sound", "clipboard", "network", "bluetooth", "brightness", "power", "notifications", "desktop", "collapser"}.contains(key) &&
                it->typeId() == QMetaType::Bool)
                continue;
        }
        return false;
    }
    return true;
}

QVariantMap LayoutFile::panelMap(const akpt::Panel& p) {
    return QVariantMap{
        {"id", QString::fromStdString(p.id)},
        {"name", QString::fromStdString(p.name)},
        {"display", QString::fromStdString(p.display)},
        {"edge", QString::fromStdString(p.edge)},
        {"height", int(p.height)},
        {"launchers", qstrings(p.launchers)},
        {"syncTaskOrder", p.syncTaskOrder},
        {"mirrorDisplays", p.mirrorDisplays},
        {"allDisplayTasks", p.allDisplayTasks},
        {"excludedDisplays", qstrings(p.excludedDisplays)},
        {"launchersText", qstrings(p.launchers).join(", ")},
        {"lengthMode", QString::fromStdString(p.lengthMode)},
        {"lengthValue", int(p.lengthValue)},
        {"alignment", QString::fromStdString(p.alignment)},
        {"floatingMargin", int(p.floatingMargin)},
        {"style", styleMap(p.style)},
        {"revealDelay", p.revealDelay}, {"concealDelay", p.concealDelay}, {"visibility", QString::fromStdString(p.visibility)},
        {"regions",
         [&]() {
             QVariantList out;
             for (const auto& r : p.regions)
                 out.append(QVariantMap{{"id", QString::fromStdString(r.id)},
                                        {"name", QString::fromStdString(r.name)},
                                        {"start", int(r.start)},
                                        {"end", int(r.end)},
                                        {"background", QString::fromStdString(r.background)},
                                        {"alignment", QString::fromStdString(r.alignment)}});
             return out;
         }()},
        {"elements", [&]() {
             QVariantList out;
             for (const auto& e : p.elements)
                 out.append(QVariantMap{
                     {"id", QString::fromStdString(e.id)},
                     {"type", QString::fromStdString(e.type)},
                     {"label", QString::fromStdString(e.label)},
                     {"plugin", QString::fromStdString(e.plugin)},
                     {"syncId", QString::fromStdString(e.syncId)},
                     {"options",
                      e.options.empty()
                          ? QVariantMap{}
                          : QJsonDocument::fromJson(QByteArray::fromStdString(e.options)).object().toVariantMap()},
                     {"presentation", presentation(e).toVariantMap()},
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
    // Compare under the same lock as the atomic replacement. A missing file
    // is a conflict too if this editor previously loaded a saved layout.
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
        for (const auto& e : p.elements) {
            QJsonObject element{{"id", QString::fromStdString(e.id)},
                                {"type", QString::fromStdString(e.type)},
                                {"label", QString::fromStdString(e.label)},
                                {"plugin", QString::fromStdString(e.plugin)},
                                {"region", QString::fromStdString(e.regionId)}};
            if (!e.syncId.empty())
                element["syncId"] = QString::fromStdString(e.syncId);
            if (!e.presentation.empty()) {
                auto root = presentation(e);
                if (!WidgetStore::validRoot(root.toVariantMap()))
                    return fail("Invalid component template");
                element["presentation"] = root;
            }
            if (!e.options.empty()) {
                const auto options = QJsonDocument::fromJson(QByteArray::fromStdString(e.options));
                if (!options.isObject() || !validOptions(e.type, options.object().toVariantMap()))
                    return fail("Invalid component options");
                element["options"] = options.object();
            }
            elements.append(element);
        }
        QJsonArray regions;
        for (const auto& r : p.regions)
            regions.append(QJsonObject{{"id", QString::fromStdString(r.id)},
                                       {"name", QString::fromStdString(r.name)},
                                       {"start", int(r.start)},
                                       {"end", int(r.end)},
                                       {"background", QString::fromStdString(r.background)},
                                       {"alignment", QString::fromStdString(r.alignment)}});
        panelsArray.append(
            QJsonObject{{"elements", elements},
                        {"id", QString::fromStdString(p.id)},
                        {"name", QString::fromStdString(p.name)},
                        {"display", QString::fromStdString(p.display)},
                        {"edge", QString::fromStdString(p.edge)},
                        {"height", int(p.height)},
                        {"launchers", apps},
                        {"syncTaskOrder", p.syncTaskOrder},
                        {"mirrorDisplays", p.mirrorDisplays},
                        {"allDisplayTasks", p.allDisplayTasks},
                        {"excludedDisplays", QJsonArray::fromStringList(qstrings(p.excludedDisplays))},
                        {"regions", regions},
                        {"lengthMode", QString::fromStdString(p.lengthMode)},
                        {"lengthValue", int(p.lengthValue)},
                        {"alignment", QString::fromStdString(p.alignment)},
                        {"floatingMargin", int(p.floatingMargin)},
                        {"style", QJsonObject::fromVariantMap(styleMap(p.style))},
                        {"revealDelay", p.revealDelay}, {"concealDelay", p.concealDelay}, {"visibility", QString::fromStdString(p.visibility)}});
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
                                       {"properties", props},
                                       {"componentLinks", QJsonArray::fromStringList(qstrings(g.linkIds))}});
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
    // Decode into a candidate. Only the final validated layout and its exact
    // input bytes become the new state and revision.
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
        if (o.contains("syncTaskOrder") && !o.value("syncTaskOrder").isBool())
            return false;
        p.syncTaskOrder = o.value("syncTaskOrder").toBool(true);
        if ((o.contains("allDisplayTasks") && !o["allDisplayTasks"].isBool()) ||
            (o.contains("mirrorDisplays") && !o["mirrorDisplays"].isBool()) ||
            (o.contains("excludedDisplays") && !o["excludedDisplays"].isArray()))
            return fail("Invalid display rule");
        p.mirrorDisplays = o["mirrorDisplays"].toBool();
        p.allDisplayTasks = o["allDisplayTasks"].toBool();
        for (const auto& display : o["excludedDisplays"].toArray()) {
            if (!display.isString()) return fail("Invalid excluded display");
            p.excludedDisplays.push_back(display.toString().toStdString());
        }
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
                if (r.contains("background"))
                    p.regions.back().background = r.value("background").toString().toStdString();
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
            if (o.contains("revealDelay")) p.revealDelay=o.value("revealDelay").toInt(-1);
            if (o.contains("concealDelay")) p.concealDelay=o.value("concealDelay").toInt(-1);
            p.visibility = o.value("visibility").toString().toStdString();
        }
        if (o.contains("style")) {
            const auto style = o.value("style").toObject();
            if (!style.value("background").isString() || !style.value("accent").isString())
                return false;
            p.style = {style.value("background").toString().toStdString(),
                       style.value("accent").toString().toStdString(), style.value("radius").toInt(-2)};
            for (const auto* key : {"secondary", "tertiary"})
                if (style.contains(key) && !style.value(key).isString()) return fail("Invalid panel color");
            p.style.secondary = style.value("secondary").toString().toStdString();
            p.style.tertiary = style.value("tertiary").toString().toStdString();
            if (style.contains("distributed") && !style.value("distributed").isBool())
                return fail("Invalid distributed panel setting");
            p.style.distributed = style.value("distributed").toBool();
            for (const auto* key : {"adaptiveFloat", "glass"})
                if (style.contains(key) && !style.value(key).isBool())
                    return fail("Invalid floating or glass setting");
            p.style.adaptiveFloat = style.value("adaptiveFloat").toBool();
            p.style.glass = style.value("glass").toBool();
            if (style.contains("slidePopups") && !style.value("slidePopups").isBool())
                return fail("Invalid popup motion setting");
            p.style.slidePopups = style.value("slidePopups").toBool();
            if (!setArtwork(p.style, style.value("artwork").toVariant()))
                return fail("Invalid panel artwork");
            if (style.contains("borderWidth"))
                p.style.borderWidth = style.value("borderWidth").toInt(-1);
            if (style.contains("borderColor"))
                p.style.borderColor = style.value("borderColor").toString().toStdString();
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
                if (e.contains("syncId")) {
                    if (!e["syncId"].isString() || e["syncId"].toString().trimmed().isEmpty())
                        return fail("Invalid component link");
                    p.elements.back().syncId = e["syncId"].toString().toStdString();
                }
                if (e.contains("options")) {
                    auto& component = p.elements.back();
                    if (!e["options"].isObject() ||
                        !validOptions(component.type, e["options"].toObject().toVariantMap()))
                        return fail("Invalid component options");
                    component.options =
                        QJsonDocument(e["options"].toObject()).toJson(QJsonDocument::Compact).toStdString();
                }
                if (e.contains("presentation")) {
                    const auto widgetRoot = e.value("presentation").toObject();
                    if (!WidgetStore::validRoot(widgetRoot.toVariantMap()))
                        return fail("Invalid component template");
                    p.elements.back().presentation =
                        QJsonDocument(widgetRoot).toJson(QJsonDocument::Compact).toStdString();
                }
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
        if (o.contains("componentLinks") && !readStrings(o["componentLinks"], g.linkIds))
            return fail("Invalid component links");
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
