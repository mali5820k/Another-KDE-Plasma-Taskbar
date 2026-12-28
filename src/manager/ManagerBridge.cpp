#include "manager/ManagerBridge.hpp"
#include "runtime/RuntimeIdentity.hpp"
#include <QVariantMap>
#include <QString>
#include <algorithm>
#include <QRegularExpression>
#include <QFile>
#include <QFileInfo>
#include <cstdio>
#include <QDir>
#include <QStandardPaths>
#include <QUuid>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusServiceWatcher>
#include <QLockFile>
#include <QDBusReply>
#include <QProcess>
#include <QTimer>
#include <QGuiApplication>
#include <QScreen>
using namespace akpt;
namespace {
std::vector<std::string> strings(const QStringList& list) {
    std::vector<std::string> out;
    for(const auto& s:list)out.push_back(s.toStdString());
    return out;
}
QStringList qstrings(const std::vector<std::string>& list) {
    QStringList out;
    for(const auto& s:list)out.push_back(QString::fromStdString(s));
    return out;
}
Layout starterLayout(const QStringList& displays) {
    akpt::Layout defaults;
    defaults.panels.push_back({"panel-1", "Main Taskbar", displays.value(0,"Primary Display").toStdString(), "bottom", 44,
                               {"org.kde.dolphin.desktop", "org.mozilla.firefox.desktop"}});
    defaults.panels.push_back({"panel-2", "Secondary Taskbar", displays.value(1,displays.value(0,"Primary Display")).toStdString(), "bottom", 40, {}});
    defaults.panels.front().elements={{"menu","menu","Application menu","","left"},
        {"menu-separator","separator","Menu separator","","left"},
        {"tasks","launchers","Icons-only tasks","","center"},
        {"tray","tray","System tray","","right"},{"clock","clock","Clock","","right"}};
    defaults.groups.push_back({"group-1", "Shared Launchers", {"panel-1", "panel-2"}, {"launchers"}});
    return defaults;
}
}
ManagerBridge::ManagerBridge(QObject* p):QObject(p),file_(storagePath()) {
    state_.loadLayout(starterLayout(displayNames()));
    updateCounters();
    committed_=state_.layout();
    reloadLayout();
    connect(&file_, &LayoutFile::modified, this, &ManagerBridge::reloadLayout);
    connect(qGuiApp,&QGuiApplication::screenAdded,this,&ManagerBridge::displaysChanged);
    connect(qGuiApp,&QGuiApplication::screenRemoved,this,&ManagerBridge::displaysChanged);
    auto* services=new QDBusServiceWatcher("org.akpt.PanelRuntime*",QDBusConnection::sessionBus(),
                                           QDBusServiceWatcher::WatchForOwnerChange,this);
    connect(services,&QDBusServiceWatcher::serviceOwnerChanged,this,&ManagerBridge::refreshRuntimeState);
    connect(this,&ManagerBridge::changed,this,&ManagerBridge::refreshRuntimeState);
    refreshRuntimeState();
}
QStringList ManagerBridge::displayNames() const {
    QStringList displays;
    for(const auto* screen:QGuiApplication::screens())
        if(screen&&!screen->name().isEmpty()&&!displays.contains(screen->name()))displays.push_back(screen->name());
    return displays.isEmpty()?QStringList{"Primary Display"}:displays;
}
QString ManagerBridge::clonePanel(const QString& sourceId, const QString& name, const QString& display) {
    if (!displayNames().contains(display)) { setStatus("Choose a valid display"); return {}; }
    const auto id=QString("panel-%1").arg(nextPanel_);
    if (!state_.clonePanel(sourceId.toStdString(),id.toStdString(),name.toStdString(),display.toStdString())) {
        setStatus("Cannot clone the selected taskbar"); return {};
    }
    if (!report(true)) return {};
    ++nextPanel_;
    setStatus("Cloned taskbar to " + display + " (independent sync membership)");
    return id;
}
bool ManagerBridge::setPanelDisplay(const QString& id, const QString& display) {
    if (!displayNames().contains(display)) {setStatus("Choose a valid display");return false;}
    return report(state_.setPanelDisplay(id.toStdString(), display.toStdString()));
}
QVariantList ManagerBridge::panels() const {
    QVariantList result;
    for(const auto& p:state_.layout().panels)
        result.push_back(LayoutFile::panelMap(p));
    return result;
}
QVariantList ManagerBridge::groups() const {
    QVariantList result;
    for(const auto& g:state_.layout().groups)
        result.push_back(QVariantMap{{"id",QString::fromStdString(g.id)},{"name",QString::fromStdString(g.name)},
        {"members",qstrings(g.panelIds)},{"properties",qstrings(g.properties)}});
    return result;
}
bool ManagerBridge::canUndo() const {return state_.revision()>0;}
bool ManagerBridge::canRedo() const {return state_.redoAvailable();}
bool ManagerBridge::report(bool result) {
    if (!result) return false;
    const bool saved=saveLayout();
    if (!saved) state_.loadLayout(committed_);
    emit changed();
    return saved;
}
bool ManagerBridge::addPanel(const QString& n) {
    auto id="panel-"+std::to_string(nextPanel_);
    Panel panel{id,n.toStdString(),displayNames().value(0,"Primary Display").toStdString(),"bottom",44,{}};
    panel.elements={{"menu","menu","Application menu","","left"},{"tasks","launchers","Icons-only tasks","","center"},{"tray","tray","System tray","","right"},{"clock","clock","Clock","","right"}};
    if(!report(state_.addPanel(std::move(panel))))return false;
    ++nextPanel_;return true;
}
bool ManagerBridge::renamePanel(const QString& id,const QString& n){return report(state_.renamePanel(id.toStdString(),n.toStdString()));}
bool ManagerBridge::removePanel(const QString& id){
    refreshRuntimeState();
    if(panelRunning(id)&&!stopPanel(id))return false;
    return report(state_.removePanel(id.toStdString()));
}
QString ManagerBridge::panelExecutable() const {
    const auto sibling=QCoreApplication::applicationDirPath()+"/akpt-panel";
    if(QFileInfo::exists(sibling) && QFileInfo(sibling).isExecutable())return sibling;
    return QStandardPaths::findExecutable("akpt-panel");
}
bool ManagerBridge::runtimeAvailable() const {return !panelExecutable().isEmpty();}
bool ManagerBridge::runtimeActive() const {return !runtimePanelIds_.isEmpty();}
QString ManagerBridge::runtimePanelId() const {return runtimePanelIds_.value(0);}
QStringList ManagerBridge::runtimePanelIds() const {return runtimePanelIds_;}
bool ManagerBridge::panelRunning(const QString& id) const {return runtimePanelIds_.contains(id);}
void ManagerBridge::refreshRuntimeState() {
    QStringList activeIds;
    auto* bus=QDBusConnection::sessionBus().interface();
    if (bus) {
        const auto names=bus->registeredServiceNames();
        if (!names.isValid()) return;
        for (const auto& panel:state_.layout().panels) {
            const auto id=QString::fromStdString(panel.id);
            if (names.value().contains(akpt::runtime::serviceNameForPanel(id))) activeIds.append(id);
        }
    }
    activeIds.sort();
    const bool availability=runtimeAvailable();

    if(activeIds!=runtimePanelIds_||availability!=previousAvailability_) {
        runtimePanelIds_=activeIds; previousAvailability_=availability;
        emit runtimeChanged();
    }
}
bool ManagerBridge::launchPanel(const QString& id) {
    refreshRuntimeState();
    if (!QDBusConnection::sessionBus().isConnected()) {setStatus("A session bus is required for panel controls");return false;}
    if(panelRunning(id)) {
        setStatus("This Another KDE Plasma Taskbar panel is already running");
        return false;
    }
    const auto executable=panelExecutable();
    if(executable.isEmpty()) {setStatus("The akpt-panel runtime was not built or installed");emit runtimeChanged();return false;}
    if(!std::any_of(state_.layout().panels.begin(),state_.layout().panels.end(),[&](const auto& panel){return panel.id==id.toStdString();})) {
        setStatus("The selected panel no longer exists");return false;
    }
    if(!saveLayout())return false;
    qint64 processId=0;
    if(!QProcess::startDetached(executable,{"--layout",storagePath(),"--panel-id",id},QString(),&processId)) {
        setStatus("Could not start the standalone Another KDE Plasma Taskbar panel");return false;
    }
    setStatus(QString("Starting live Another KDE Plasma Taskbar panel (process %1)").arg(processId));
    QTimer::singleShot(500,this,&ManagerBridge::refreshRuntimeState);
    return true;
}
bool ManagerBridge::stopPanel(const QString& id) {
    refreshRuntimeState();
    if(!panelRunning(id)) {setStatus("That standalone Another KDE Plasma Taskbar panel is not running");return false;}
    const auto call=QDBusMessage::createMethodCall(akpt::runtime::serviceNameForPanel(id),
        "/PanelRuntime","org.akpt.PanelRuntime","quit");
    const QDBusReply<void> reply=QDBusConnection::sessionBus().call(call,QDBus::Block,1000);
    if(!reply.isValid()) {setStatus("The panel did not acknowledge the stop request");return false;}
    setStatus("Stopping the standalone Another KDE Plasma Taskbar panel");
    QTimer::singleShot(300,this,&ManagerBridge::refreshRuntimeState);
    return true;
}
int ManagerBridge::stopAllPanels() {
    refreshRuntimeState();
    const auto running=runtimePanelIds_;
    int stopped=0;
    for(const auto& id:running)if(stopPanel(id))++stopped;
    setStatus(QString("Stopping %1 Another KDE Plasma Taskbar panel(s)").arg(stopped));
    return stopped;
}
bool ManagerBridge::setGeometry(const QString& id,const QString& edge,int h){return h>=0&&report(state_.setPanelGeometry(id.toStdString(),edge.toStdString(),static_cast<unsigned>(h)));}
bool ManagerBridge::setPanelBehavior(const QString& id,const QString& mode,int value,const QString& alignment,int margin,const QString& visibility) {
    return value>=0 && margin>=0 && report(state_.setPanelBehavior(id.toStdString(),mode.toStdString(),static_cast<unsigned>(value),alignment.toStdString(),static_cast<unsigned>(margin),visibility.toStdString()));
}
bool ManagerBridge::setRegionLayout(const QString& id,int leftEnd,int rightStart,const QString& leftAlignment,const QString& centerAlignment,const QString& rightAlignment) {
    return leftEnd>=0 && leftEnd<=100 && rightStart>=0 && rightStart<=100 && report(state_.setThreeRegionLayout(id.toStdString(),static_cast<std::uint16_t>(leftEnd*100),static_cast<std::uint16_t>(rightStart*100),leftAlignment.toStdString(),centerAlignment.toStdString(),rightAlignment.toStdString()));
}
bool ManagerBridge::addElement(const QString& panelId,const QString& type,const QString& label,const QString& plugin,const QString& regionId) {
    const auto id=QString("element-%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
    return report(state_.addElement(panelId.toStdString(),{id.toStdString(),type.toStdString(),label.toStdString(),plugin.toStdString(),regionId.toStdString()}));
}
bool ManagerBridge::setElementRegion(const QString& panelId,const QString& id,const QString& regionId) {return report(state_.setElementRegion(panelId.toStdString(),id.toStdString(),regionId.toStdString()));}
bool ManagerBridge::removeElement(const QString& panelId,const QString& id) {return report(state_.removeElement(panelId.toStdString(),id.toStdString()));}
bool ManagerBridge::moveElement(const QString& panelId,const QString& id,int delta) {return report(state_.moveElement(panelId.toStdString(),id.toStdString(),delta));}
bool ManagerBridge::setLaunchers(const QString& id,const QString& list) {
    QStringList trimmed;
    for(const auto& entry:list.split(',',Qt::SkipEmptyParts))if(!entry.trimmed().isEmpty())trimmed.push_back(entry.trimmed());
    return report(state_.setLaunchers(id.toStdString(),strings(trimmed)));
}
bool ManagerBridge::addGroup(const QString& name,const QStringList& members){
    auto id="group-"+std::to_string(nextGroup_);
    if(!report(state_.addGroup({id,name.toStdString(),strings(members),{"launchers"}})))return false;
    ++nextGroup_;return true;
}
bool ManagerBridge::renameGroup(const QString& id,const QString& name){return report(state_.renameGroup(id.toStdString(),name.toStdString()));}
bool ManagerBridge::removeGroup(const QString& id){return report(state_.removeGroup(id.toStdString()));}
bool ManagerBridge::setGroupMembers(const QString& id,const QStringList& members){return report(state_.setGroupMembers(id.toStdString(),strings(members)));}
bool ManagerBridge::setGroupProperties(const QString& id,const QStringList& properties){return report(state_.setGroupProperties(id.toStdString(),strings(properties)));}
bool ManagerBridge::syncGroup(const QString& id,const QString& src){return report(state_.synchronizeGroup(id.toStdString(),src.toStdString()));}
bool ManagerBridge::undo(){const bool ok=report(state_.undo());updateCounters();return ok;}
bool ManagerBridge::redo(){const bool ok=report(state_.redo());updateCounters();return ok;}
QString ManagerBridge::storagePath() const {
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/akpt/layout.json";
}
QString ManagerBridge::status() const { return status_; }
QStringList ManagerBridge::savedFiles() const {
    // Only layout files owned by the panel manager, never unrelated user JSON files.
    const QDir dir(QFileInfo(storagePath()).absolutePath());
    return dir.entryList({"layout.json", "layout-*.json"}, QDir::Files | QDir::NoSymLinks, QDir::Name);
}
bool ManagerBridge::clearSavedFiles() {
    refreshRuntimeState(); if(runtimeActive()){setStatus("Stop all live panels before resetting layout files");return false;}
    const QDir dir(QFileInfo(storagePath()).absolutePath());
    QLockFile lock(storagePath()+".lock");
    if (!lock.tryLock(100)) { setStatus("Layout is busy"); return false; }
    const auto filenames=savedFiles();
    for (const auto& filename:filenames) {
        if (!QFile::remove(dir.absoluteFilePath(filename))) {
            setStatus("Could not remove " + filename + "; remaining files are unchanged");
            emit changed();
            return false;
        }
    }
    // Reset the in-memory layout state without auto-saving a new layout.
    auto defaults=starterLayout(displayNames());
    if (!state_.loadLayout(std::move(defaults))) {
        setStatus("Saved files cleared, but default layout state could not be restored");
        emit changed();
        return false;
    }
    file_.resetRevision();
    committed_=state_.layout();
    updateCounters();
    setStatus(QString("Removed %1 saved configuration file(s); default layout restored").arg(filenames.size()));
    emit changed();
    return true;
}

void ManagerBridge::setStatus(const QString& message) { status_=message; emit statusChanged(); }
void ManagerBridge::updateCounters() {
    nextPanel_=1; nextGroup_=1;
    for (const auto& panel:state_.layout().panels) {
        unsigned n=0;
        if (sscanf(panel.id.c_str(),"panel-%u",&n)==1) nextPanel_=std::max(nextPanel_,n+1);
    }
    for (const auto& group:state_.layout().groups) {
        unsigned n=0;
        if (sscanf(group.id.c_str(),"group-%u",&n)==1) nextGroup_=std::max(nextGroup_,n+1);
    }
}

bool ManagerBridge::saveLayout() {
    if (!file_.write(state_.layout())) { setStatus(file_.error()); return false; }
    committed_=state_.layout();
    setStatus("Layout saved");
    return true;
}
bool ManagerBridge::reloadLayout() {
    if (!QFile::exists(storagePath())) { setStatus("Using unsaved layout"); return false; }
    if (!file_.read(state_)) { setStatus(file_.error()); return false; }
    committed_=state_.layout();
    updateCounters();
    emit changed();
    setStatus("Saved layout loaded");
    return true;
}

QStringList ManagerBridge::presets() const {
    QDir dir(QFileInfo(storagePath()).absolutePath()+"/presets");
    auto names=dir.entryList({"*.json"},QDir::Files|QDir::NoSymLinks);
    for (auto& name:names) name.chop(5);
    return names;
}

bool ManagerBridge::savePreset(const QString& name) {
    if (!QRegularExpression("^[A-Za-z0-9][A-Za-z0-9 _.-]{0,63}$").match(name).hasMatch()) {
        setStatus("Use 1–64 letters, digits, spaces, dots, hyphens or underscores");
        return false;
    }
    LayoutFile preset(QFileInfo(storagePath()).absolutePath()+"/presets/"+name+".json");
    if (!preset.write(state_.layout())) { setStatus("Choose a new preset name. "+preset.error()); return false; }
    emit changed();
    setStatus("Saved preset "+name);
    return true;
}

bool ManagerBridge::restorePreset(const QString& name) {
    refreshRuntimeState();
    if (runtimeActive()) { setStatus("Stop the running panels before restoring a preset"); return false; }
    if (!presets().contains(name)) return false;
    LayoutFile preset(QFileInfo(storagePath()).absolutePath()+"/presets/"+name+".json");
    PanelState next;
    if (!preset.read(next)) { setStatus(preset.error()); return false; }
    if (!report(state_.replaceLayout(next.layout()))) return false;
    updateCounters();
    setStatus("Restored "+name+". Undo returns to the previous layout.");
    return true;
}

bool ManagerBridge::applyPanel(const QString& id,const QVariantMap& values) {
    auto layout=state_.layout();
    auto str=[&](const char* key){ return values.value(key).toString().toStdString(); };
    for (auto& panel:layout.panels) {
        if (panel.id!=id.toStdString()) continue;
        const auto previous=panel;
        panel.style={str("background"),str("accent"),values.value("radius",-1).toInt()};
        panel.name=str("name");
        panel.edge=str("edge");
        panel.height=values.value("height").toUInt();
        panel.lengthMode=str("lengthMode");
        panel.lengthValue=values.value("lengthValue").toUInt();
        panel.alignment=str("alignment");
        panel.floatingMargin=values.value("margin").toUInt();
        panel.visibility=str("visibility");
        // The three-region inspector must preserve imported custom regions.
        if (panel.regions.size()==3 && panel.regions[0].id=="left" &&
            panel.regions[1].id=="center" && panel.regions[2].id=="right") {
            const int left=values.value("leftEnd").toInt(), right=values.value("rightStart").toInt();
            if (left<5 || right>95 || left>=right) { setStatus("Invalid region boundaries"); return false; }
            panel.regions[0].end=panel.regions[1].start=left*100;
            panel.regions[1].end=panel.regions[2].start=right*100;
            panel.regions[0].alignment=str("left");
            panel.regions[1].alignment=str("center");
            panel.regions[2].alignment=str("right");
        }
        if (panel==previous) return true;
        if (!state_.replaceLayout(std::move(layout))) { setStatus("Check panel name, size, boundaries and hex colors"); return false; }
        return report(true);
    }
    return false;
}
