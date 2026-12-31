// SPDX-License-Identifier: MIT
#include "manager/ManagerBridge.hpp"
#include "runtime/IconTheme.hpp"
#include "runtime/RuntimeIdentity.hpp"
#include "runtime/WidgetStore.hpp"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusReply>
#include <QDBusServiceWatcher>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImageReader>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QScreen>
#include <QStandardPaths>
#include <QString>
#include <QTimer>
#include <QUuid>
#include <QVariantMap>
#include <algorithm>
#include <cstdio>
using namespace akpt;
namespace {
const QString supervisor = "org.akpt.Supervisor";
QDBusMessage supervisorCall(const QString& operation) {
    return QDBusMessage::createMethodCall(supervisor, "/Supervisor", supervisor, operation);
}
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
Layout starterLayout(const QStringList& displays) {
    akpt::Layout defaults;
    defaults.panels.push_back({"panel-1",
                               "Main Taskbar",
                               displays.value(0, "Primary Display").toStdString(),
                               "bottom",
                               50,
                               {}});
    // Centered pins uses the current account at render time. Never seed a user's
    // favorites, application shortcuts or third-party tray identities here.
    constexpr auto menu = R"({
        "width":630,"height":508,"columns":5,"rowHeight":86,"descriptions":false,
        "categories":false,"favorites":true,"favoritesLayout":"home","search":true,
        "header":{"align":"center","bold":true,"size":18,"accountPicture":true,
                  "initials":true,"pictureSize":40,"pictureSide":"left"},
        "powerMenu":true,"sessionActions":["lock","logout","switchUser","sleep","hibernate","restart","shutdown"]
    })";
    defaults.panels.front().elements = {{"menu", "menu", "Application menu", "", "left", {}, menu},
                                        {"tasks", "launchers", "Icons-only tasks", "", "center"},
                                        {"tray", "tray", "System tray", "", "right", {}, R"({"limit":0,"collapser":true,"iconSize":20})"},
                                        {"clock", "clock", "Clock", "", "right"}};
    auto& main = defaults.panels.front();
    main.mirrorDisplays = true;
    main.allDisplayTasks = true;
    main.regions = defaultRegions();
    // Leave room for both tray buttons, the built-in controls and the clock.
    main.regions[1].end = main.regions[2].start = 7400;
    main.style.slidePopups = true;
    main.floatingMargin = 8;
    main.style.adaptiveFloat = true;
    main.style.borderWidth = 0;
    return defaults;
}
} // namespace
ManagerBridge::ManagerBridge(QObject* p) : QObject(p), file_(storagePath()) {
    state_.loadLayout(starterLayout(displayNames()));
    updateCounters();
    committed_ = state_.layout();
    reloadLayout();
    connect(&file_, &LayoutFile::modified, this, [this] {
        if (dirty())
            setStatus("Layout changed on disk. Save a preset before reloading.");
        else
            reloadLayout();
    });
    auto watchScreen = [this](QScreen* screen) {
        connect(screen, &QScreen::geometryChanged, this, &ManagerBridge::displaysChanged,
                Qt::UniqueConnection);
    };
    for (auto* screen : QGuiApplication::screens())
        watchScreen(screen);
    connect(qGuiApp, &QGuiApplication::screenAdded, this, watchScreen);
    connect(qGuiApp, &QGuiApplication::primaryScreenChanged, this, &ManagerBridge::displaysChanged);
    connect(qGuiApp, &QGuiApplication::screenAdded, this, &ManagerBridge::displaysChanged);
    connect(qGuiApp, &QGuiApplication::screenRemoved, this, &ManagerBridge::displaysChanged);
    auto* services = new QDBusServiceWatcher("org.akpt.PanelRuntime*", QDBusConnection::sessionBus(),
                                             QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(services, &QDBusServiceWatcher::serviceOwnerChanged, this, &ManagerBridge::refreshRuntimeState);
    auto bus = QDBusConnection::sessionBus();
    auto* watcher = new QDBusServiceWatcher(supervisor, bus, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](const QString&, const QString&, const QString& owner) {
        if (owner.isEmpty())
            updatePhases({});
        else {
            fetchPhases();
            sendStarts();
        }
    });
    bus.connect(supervisor, "/Supervisor", supervisor, "statesChanged", this, SLOT(updatePhases(QVariantMap)));
    fetchPhases();
    transitionCheck_.setInterval(150);
    connect(&transitionCheck_, &QTimer::timeout, this, &ManagerBridge::refreshRuntimeState);
    connect(this, &ManagerBridge::changed, this, &ManagerBridge::refreshRuntimeState);
    refreshRuntimeState();
}
void ManagerBridge::observeTaskCounts(const QString& id) {
    const auto service = id.isEmpty() ? QString{} : akpt::runtime::serviceNameForPanel(id);
    if (service == countService_)
        return;
    auto bus = QDBusConnection::sessionBus();
    if (!countService_.isEmpty())
        bus.disconnect(countService_, "/PanelRuntime", "org.akpt.PanelRuntime", "tasksChanged", this,
                       SLOT(fetchTaskCounts()));
    countService_ = service;
    ++countRequest_;
    counts_.clear();
    emit taskCountsChanged();
    if (service.isEmpty())
        return;
    bus.connect(service, "/PanelRuntime", "org.akpt.PanelRuntime", "tasksChanged", this,
                SLOT(fetchTaskCounts()));
    fetchTaskCounts();
}

void ManagerBridge::fetchTaskCounts() {
    if (countService_.isEmpty())
        return;
    const auto request = ++countRequest_;
    const auto call = QDBusMessage::createMethodCall(countService_, "/PanelRuntime", "org.akpt.PanelRuntime",
                                                     "windowCounts");
    auto* watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call, 1500), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, request](QDBusPendingCallWatcher* w) {
        w->deleteLater();
        if (request != countRequest_)
            return;
        const QDBusPendingReply<QVariantMap> reply = *w;
        const auto result = reply.isValid() ? reply.value() : QVariantMap{};
        if (counts_ != result) {
            counts_ = result;
            emit taskCountsChanged();
        }
    });
}

QVariantList ManagerBridge::displays() const {
    QVariantList result;
    for (auto* screen : QGuiApplication::screens()) {
        const auto size = screen->geometry().size();
        if (screen->name().isEmpty() || size.isEmpty())
            continue;
        result.append(QVariantMap{{"name", screen->name()},
                                  {"width", size.width()},
                                  {"height", size.height()},
                                  {"primary", screen == QGuiApplication::primaryScreen()}});
    }
    return result;
}

QStringList ManagerBridge::displayNames() const {
    QStringList displays;
    for (const auto* screen : QGuiApplication::screens())
        if (screen && !screen->name().isEmpty() && !displays.contains(screen->name()))
            displays.push_back(screen->name());
    return displays.isEmpty() ? QStringList{"Primary Display"} : displays;
}
QString ManagerBridge::clonePanel(const QString& sourceId, const QString& name, const QString& display,
                                  bool linkComponents) {
    if (!displayNames().contains(display)) {
        setStatus("Choose a valid display");
        return {};
    }
    const auto id = QString("panel-%1").arg(nextPanel_);
    if (!state_.clonePanel(sourceId.toStdString(), id.toStdString(), name.toStdString(),
                           display.toStdString(), linkComponents)) {
        setStatus("Cannot clone the selected taskbar");
        return {};
    }
    if (!report(true))
        return {};
    ++nextPanel_;
    setStatus("Cloned taskbar to " + display +
              (linkComponents ? " · Components linked · Apply to publish"
                              : " · Independent components · Apply to publish"));
    return id;
}
bool ManagerBridge::setPanelDisplay(const QString& id, const QString& display) {
    if (!displayNames().contains(display)) {
        setStatus("Choose a valid display");
        return false;
    }
    return report(state_.setPanelDisplay(id.toStdString(), display.toStdString()));
}
QVariantList ManagerBridge::panels() const {
    QVariantList result;
    for (const auto& p : state_.layout().panels)
        result.push_back(LayoutFile::panelMap(p));
    return result;
}
QVariantList ManagerBridge::groups() const {
    QVariantList result;
    for (const auto& g : state_.layout().groups)
        result.push_back(QVariantMap{{"id", QString::fromStdString(g.id)},
                                     {"name", QString::fromStdString(g.name)},
                                     {"members", qstrings(g.panelIds)},
                                     {"properties", qstrings(g.properties)},
                                     {"links", qstrings(g.linkIds)}});
    return result;
}
bool ManagerBridge::canUndo() const {
    return state_.revision() > 0;
}
bool ManagerBridge::canRedo() const {
    return state_.redoAvailable();
}
bool ManagerBridge::report(bool result) {
    if (!result)
        return false;
    setStatus(dirty() ? "Draft changes" : "Up to date");
    emit changed();
    return true;
}
bool ManagerBridge::addPanel(const QString& n, const QString& sourceId) {
    auto id = "panel-" + std::to_string(nextPanel_);
    auto panel = starterLayout(displayNames()).panels.front();
    panel.id = id;
    panel.name = n.toStdString();
    panel.mirrorDisplays = false;
    panel.allDisplayTasks = false;
    for (const auto& source : state_.layout().panels) {
        if (sourceId.isEmpty() || source.id == sourceId.toStdString()) {
            panel.launchers = source.launchers;
            break;
        }
    }
    if (!report(state_.addPanel(std::move(panel))))
        return false;
    ++nextPanel_;
    return true;
}
bool ManagerBridge::renamePanel(const QString& id, const QString& n) {
    return report(state_.renamePanel(id.toStdString(), n.toStdString()));
}
bool ManagerBridge::removePanel(const QString& id) {
    refreshRuntimeState();
    if (transitions_.contains(id))
        return false;
    if (panelRunning(id) || phases_.value(id).toString() == "Recovering" || phases_.value(id).toString() == "Starting")
        return requestStop(id, true);
    if (!report(state_.removePanel(id.toStdString())))
        return false;
    emit panelRemoved(id);
    return true;
}
QString ManagerBridge::panelExecutable() const {
    const auto sibling = QCoreApplication::applicationDirPath() + "/akpt-panel";
    if (QFileInfo::exists(sibling) && QFileInfo(sibling).isExecutable())
        return sibling;
    return QStandardPaths::findExecutable("akpt-panel");
}
bool ManagerBridge::runtimeAvailable() const {
    return !panelExecutable().isEmpty();
}
bool ManagerBridge::runtimeActive() const {
    return !runtimePanelIds_.isEmpty();
}
QString ManagerBridge::runtimePanelId() const {
    return runtimePanelIds_.value(0);
}
QStringList ManagerBridge::runtimePanelIds() const {
    return runtimePanelIds_;
}
bool ManagerBridge::panelRunning(const QString& id) const {
    return runtimePanelIds_.contains(id);
}
void ManagerBridge::awaitRuntime(const QString& id, bool starting, bool removeAfterStop) {
    transitions_.insert(id, {starting, QDeadlineTimer(5000), removeAfterStop});
    setStatus(starting ? "Starting panel…" : "Stopping panel…");
    transitionCheck_.start();
    emit runtimeChanged();
}

void ManagerBridge::refreshRuntimeState() {
    QStringList activeIds;
    if (auto* bus = QDBusConnection::sessionBus().interface()) {
        const auto names = bus->registeredServiceNames();
        if (!names.isValid())
            return;
        auto inspect = [&](const Layout& layout) {
            for (const auto& panel : layout.panels) {
                const auto id = QString::fromStdString(panel.id);
                if (names.value().contains(akpt::runtime::serviceNameForPanel(id)) && !activeIds.contains(id))
                    activeIds.append(id);
            }
        };
        inspect(state_.layout());
        // Undo can remove a panel from the draft while its applied instance still runs.
        if (dirty())
            inspect(committed_);
    }
    activeIds.sort();
    bool settled = false;
    QStringList removals;
    for (auto it = transitions_.begin(); it != transitions_.end();) {
        const auto phase = phases_.value(it.key()).toString();
        const bool active = activeIds.contains(it.key());
        const bool reached = it->starting ? active : !active && (phase.isEmpty() || phase == "Failed");
        if (!reached && !it->deadline.hasExpired()) {
            ++it;
            continue;
        }
        if (!reached)
            setStatus(it->starting ? "Panel did not start. Check the Wayland session and retry."
                                   : "Panel is still running. Retry Stop Panel.");
        else
            setStatus(it->starting ? "Panel running" : "Panel stopped");
        if (reached && it->removeAfterStop)
            removals.append(it.key());
        queuedStarts_.removeAll(it.key());
        it = transitions_.erase(it);
        settled = true;
    }
    if (transitions_.isEmpty())
        transitionCheck_.stop();
    const bool availability = runtimeAvailable();
    // Finish deletions only after the runtime has released its bus name.
    // Do this outside iteration because changed() refreshes runtime state.
    for (const auto& id : removals) {
        if (report(state_.removePanel(id.toStdString())))
            emit panelRemoved(id);
    }
    if (settled || activeIds != runtimePanelIds_ || availability != previousAvailability_) {
        runtimePanelIds_ = activeIds;
        previousAvailability_ = availability;
        emit runtimeChanged();
    }
}

void ManagerBridge::updatePhases(const QVariantMap& phases) {
    if (phases_ == phases)
        return;
    const auto previous = std::exchange(phases_, phases);
    for (auto it = phases.cbegin(); it != phases.cend(); ++it) {
        if (it.value() == previous.value(it.key()))
            continue;
        if (it.value() == "Recovering" || it.value() == "Failed") {
            if (transitions_.value(it.key()).starting)
                transitions_.remove(it.key());
            setStatus(it.value() == "Failed" ? "Repeated crashes. Start the saved panel to retry."
                                              : "Panel crashed. Retrying in two seconds…");
        }
    }
    refreshRuntimeState();
    emit runtimeChanged();
}

void ManagerBridge::fetchPhases() {
    auto* pending = new QDBusPendingCallWatcher(
        QDBusConnection::sessionBus().asyncCall(supervisorCall("panelStates"), 1500), this);
    connect(pending, &QDBusPendingCallWatcher::finished, this, [this, pending] {
        const QDBusPendingReply<QVariantMap> result = *pending;
        pending->deleteLater();
        if (result.isValid())
            updatePhases(result.value());
    });
}

void ManagerBridge::activationFailed(const QString& reason) {
    if (queuedStarts_.isEmpty())
        return;
    for (const auto& id : queuedStarts_)
        transitions_.remove(id);
    queuedStarts_.clear();
    setStatus(reason);
    emit runtimeChanged();
}

void ManagerBridge::sendStarts() {
    const auto ids = std::exchange(queuedStarts_, {});
    for (const auto& id : ids) {
        auto request = supervisorCall("start");
        request << id << storagePath();
        auto* pending = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(request, 2000), this);
        connect(pending, &QDBusPendingCallWatcher::finished, this, [this, pending, id] {
            const QDBusPendingReply<bool> result = *pending;
            pending->deleteLater();
            if ((!result.isValid() || !result.value()) && transitions_.value(id).starting) {
                transitions_.remove(id);
                setStatus("Could not start the panel. Check the supervisor and saved layout.");
                emit runtimeChanged();
            }
        });
    }
}

// One activation serves all panels in an Apply. The bus owner notification
// drains the queue without waiting for systemctl or sleeping on the GUI thread.
void ManagerBridge::startSupervised(const QString& id) {
    queuedStarts_.append(id);
    if (queuedStarts_.size() != 1)
        return;
    auto* bus = QDBusConnection::sessionBus().interface();
    if (bus->isServiceRegistered(supervisor).value())
        return sendStarts();
    setStatus("Starting taskbar service…");
    const auto program = QCoreApplication::applicationDirPath() + "/akpt-service";
    const auto unit = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) +
                      "/systemd/user/akpt.service";
    if (program == QDir::homePath() + "/.local/bin/akpt-service" && QFile::exists(unit) &&
        bus->isServiceRegistered("org.freedesktop.systemd1").value()) {
        auto call = QDBusMessage::createMethodCall("org.freedesktop.systemd1", "/org/freedesktop/systemd1",
                                                  "org.freedesktop.systemd1.Manager", "StartUnit");
        call << "akpt.service" << "replace";
        auto* pending = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call, 3000), this);
        connect(pending, &QDBusPendingCallWatcher::finished, this, [this, pending] {
            if (pending->isError())
                activationFailed("Cannot activate akpt.service. Check its systemd status.");
            pending->deleteLater();
        });
    } else if (!QProcess::startDetached(program, {})) {
        activationFailed("Cannot start akpt-service. Check the installation.");
    }
}

bool ManagerBridge::launchPanel(const QString& id) {
    refreshRuntimeState();
    if (transitions_.contains(id))
        return false;
    if (!QDBusConnection::sessionBus().isConnected()) {
        setStatus("A session bus is required for panel controls");
        return false;
    }
    if (panelRunning(id)) {
        setStatus("Panel already running");
        return false;
    }
    const auto executable = panelExecutable();
    if (executable.isEmpty()) {
        setStatus("The akpt-panel runtime was not built or installed");
        return false;
    }

    // Starting an applied panel must neither publish pending edits nor rewrite the layout.
    auto containsPanel = [&](const Layout& layout) {
        return std::any_of(layout.panels.begin(), layout.panels.end(),
                           [&](const auto& panel) { return panel.id == id.toStdString(); });
    };
    if (!containsPanel(state_.layout())) {
        setStatus("The selected panel no longer exists");
        return false;
    }
    if (!QFile::exists(storagePath())) {
        if (dirty()) {
            setStatus("Apply the layout before starting the first panel");
            return false;
        }
        if (!saveLayout())
            return false;
    }
    LayoutFile disk(storagePath());
    PanelState applied;
    if (!disk.read(applied)) {
        setStatus(disk.error());
        return false;
    }
    if (!containsPanel(applied.layout()) || !containsPanel(committed_)) {
        setStatus("Apply this new panel before starting it");
        return false;
    }
    awaitRuntime(id, true);
    startSupervised(id);
    return true;
}
bool ManagerBridge::stopPanel(const QString& id) {
    return requestStop(id, false);
}
bool ManagerBridge::requestStop(const QString& id, bool removeAfterStop) {
    refreshRuntimeState();
    const bool starting = transitions_.value(id).starting;
    if (transitions_.contains(id) && !starting)
        return false;
    if (queuedStarts_.removeAll(id)) {
        // Activation may still complete. This ID must never be sent to it.
        transitions_.remove(id);
        setStatus("Panel start cancelled");
        emit runtimeChanged();
        return true;
    }
    const auto phase = phases_.value(id).toString();
    if (!starting && !panelRunning(id) && (phase.isEmpty() || phase == "Failed"))
        return false;
    awaitRuntime(id, false, removeAfterStop);
    auto call = supervisorCall("stop");
    call << id;
    auto bus = QDBusConnection::sessionBus();
    auto* pending = new QDBusPendingCallWatcher(bus.asyncCall(call, 1500), this);
    connect(pending, &QDBusPendingCallWatcher::finished, this, [this, pending, id] {
        const QDBusPendingReply<bool> result = *pending;
        pending->deleteLater();
        // Older standalone panels have no supervisor. Never bypass an
        // unresponsive supervisor, which may still intend to restart the ID.
        if (!transitions_.contains(id) || transitions_.value(id).starting)
            return;
        if ((result.isValid() && !result.value()) || result.error().type() == QDBusError::ServiceUnknown) {
            QDBusConnection::sessionBus().send(QDBusMessage::createMethodCall(
                akpt::runtime::serviceNameForPanel(id), "/PanelRuntime", "org.akpt.PanelRuntime", "quit"));
        }
    });
    return true;
}
int ManagerBridge::stopAllPanels() {
    refreshRuntimeState();
    auto running = runtimePanelIds_;
    for (const auto& id : transitions_.keys())
        if (!running.contains(id) && transitions_.value(id).starting)
            running.append(id);
    for (auto it = phases_.cbegin(); it != phases_.cend(); ++it)
        if (!running.contains(it.key()) && it.value() != "Failed")
            running.append(it.key());
    int stopped = 0;
    for (const auto& id : running)
        if (stopPanel(id))
            ++stopped;
    setStatus(QString("Stopping %1 Another KDE Plasma Taskbar panel(s)").arg(stopped));
    return stopped;
}
bool ManagerBridge::setGeometry(const QString& id, const QString& edge, int h) {
    return h >= 0 &&
           report(state_.setPanelGeometry(id.toStdString(), edge.toStdString(), static_cast<unsigned>(h)));
}
bool ManagerBridge::setPanelBehavior(const QString& id, const QString& mode, int value,
                                     const QString& alignment, int margin, const QString& visibility) {
    return value >= 0 && margin >= 0 &&
           report(state_.setPanelBehavior(id.toStdString(), mode.toStdString(), static_cast<unsigned>(value),
                                          alignment.toStdString(), static_cast<unsigned>(margin),
                                          visibility.toStdString()));
}
bool ManagerBridge::setRegionLayout(const QString& id, int leftEnd, int rightStart,
                                    const QString& leftAlignment, const QString& centerAlignment,
                                    const QString& rightAlignment) {
    return leftEnd >= 0 && leftEnd <= 100 && rightStart >= 0 && rightStart <= 100 &&
           report(state_.setThreeRegionLayout(id.toStdString(), static_cast<std::uint16_t>(leftEnd * 100),
                                              static_cast<std::uint16_t>(rightStart * 100),
                                              leftAlignment.toStdString(), centerAlignment.toStdString(),
                                              rightAlignment.toStdString()));
}
bool ManagerBridge::addElement(const QString& panelId, const QString& type, const QString& label,
                               const QString& plugin, const QString& regionId, const QString& before) {
    const auto id = QString("element-%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
    PanelElement element{id.toStdString(), type.toStdString(), label.toStdString(), plugin.toStdString(),
                         regionId.toStdString()};
    if (before.isEmpty())
        return report(state_.addElement(panelId.toStdString(), element));
    auto next = state_.layout();
    for (auto& panel : next.panels) {
        if (panel.id != panelId.toStdString())
            continue;
        const auto pos = std::find_if(panel.elements.begin(), panel.elements.end(), [&](const auto& entry) {
            return entry.id == before.toStdString() && entry.regionId == element.regionId;
        });
        if (pos == panel.elements.end())
            return false;
        panel.elements.insert(pos, element);
        return report(state_.replaceLayout(std::move(next)));
    }
    return false;
}
bool ManagerBridge::copyComponent(const QString& sourcePanel, const QString& sourceId,
                                  const QString& targetPanel, const QString& targetId) {
    return transferComponent(sourcePanel, sourceId, targetPanel, targetId, false);
}

namespace {
// Default uses the existing direct links. Its membership is evaluated when linking.
SyncGroup* resolveGroup(Layout& layout, const QString& id, SyncGroup& all) {
    if (id.isEmpty()) {
        for (const auto& panel : layout.panels)
            all.panelIds.push_back(panel.id);
        return &all;
    }
    auto it = std::ranges::find(layout.groups, id.toStdString(), &SyncGroup::id);
    return it == layout.groups.end() ? nullptr : &*it;
}

// A returning member can rejoin its peers without breaking another group's links.
bool canJoin(const Layout& layout, const SyncGroup& group, const std::vector<PanelElement*>& matches,
             const std::string& previous = {}) {
    std::string existing;
    for (const auto* item : matches) {
        if (item->syncId.empty() || item->syncId == previous)
            continue;
        if (!existing.empty() && existing != item->syncId)
            return false;
        existing = item->syncId;
    }
    if (existing.empty())
        return true;
    for (const auto& other : layout.groups)
        if (&other != &group && std::ranges::find(other.linkIds, existing) != other.linkIds.end())
            return false;
    for (const auto& panel : layout.panels)
        for (const auto& item : panel.elements)
            if (item.syncId == existing && std::ranges::find(matches, &item) == matches.end())
                return false;
    return true;
}
} // namespace

// Empty region selects the panel. Preview and commit use the same matching rules.
QVariantMap ManagerBridge::syncBranch(const QString& panelId, const QString& regionId, const QString& groupId,
                                      bool unlink, bool apply) {
    auto next = state_.layout();
    auto source = std::ranges::find(next.panels, panelId.toStdString(), &Panel::id);
    SyncGroup all;
    auto* group = resolveGroup(next, groupId, all);
    auto error = [](QString message) { return QVariantMap{{"error", message}}; };
    if (source == next.panels.end())
        return error("Select a panel.");
    if (!unlink && (!group || group->panelIds.size() < 2 ||
                    std::ranges::find(group->panelIds, source->id) == group->panelIds.end()))
        return error("Choose a group containing this panel and at least one other panel.");

    int changed = 0, added = 0, replaced = 0;
    for (auto& item : source->elements) {
        if (!regionId.isEmpty() && item.regionId != regionId.toStdString())
            continue;
        // Fill only local items on a partial branch. Unlink only existing peers.
        if (unlink ? item.syncId.empty() : !item.syncId.empty())
            continue;
        ++changed;
        if (unlink) {
            item.syncId.clear();
            continue;
        }
        item.syncId = QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
        std::vector<PanelElement*> matches;
        group->linkIds.push_back(item.syncId);
        for (const auto& id : group->panelIds) {
            if (id == source->id)
                continue;
            auto peer = std::ranges::find(next.panels, id, &Panel::id);
            if (peer == next.panels.end())
                return error("A group member is missing.");
            const auto problem = QString::fromStdString(item.label + " on " + peer->name);
            auto compatible = [&](const PanelElement& e) {
                return e.type == item.type && e.plugin == item.plugin;
            };
            auto target = std::ranges::find(peer->elements, item.id, &PanelElement::id);
            if (target == peer->elements.end()) {
                // Never take a counterpart belonging to a later sibling.
                for (auto it = peer->elements.begin(); it != peer->elements.end(); ++it) {
                    const auto& candidate = *it;
                    if (!compatible(candidate) || !candidate.syncId.empty() ||
                        std::ranges::find(source->elements, candidate.id, &PanelElement::id) !=
                            source->elements.end())
                        continue;
                    if (target != peer->elements.end())
                        return error("Choose a match individually for " + problem + " first.");
                    target = it;
                }
            }
            if (target == peer->elements.end()) {
                if (peer->elements.size() >= 256 ||
                    std::ranges::find(peer->regions, item.regionId, &PanelRegion::id) == peer->regions.end())
                    return error("Add a matching component for " + problem + " first.");
                peer->elements.push_back(item);
                ++added;
            } else {
                if (!compatible(*target))
                    return error("Resolve the conflicting link or type for " + problem + " individually.");
                matches.push_back(&*target);
                ++replaced;
            }
        }
        if (!canJoin(next, *group, matches))
            return error(QString::fromStdString(item.label) +
                         " is already shared elsewhere. Check its Sync settings first.");
        for (auto* target : matches) {
            target->syncId = item.syncId;
            target->options = item.options;
            target->presentation = item.presentation;
        }
    }
    if (!changed)
        return error("No components to change.");
    if (apply && !report(state_.replaceLayout(std::move(next))))
        return error("Could not apply these links.");
    return {{"changed", changed}, {"added", added}, {"replaced", replaced}};
}

bool ManagerBridge::assignComponentGroup(const QString& panelId, const QString& elementId,
                                         const QString& groupId, const QVariantMap& destinations) {
    auto next = state_.layout();
    SyncGroup all;
    auto* group = resolveGroup(next, groupId, all);
    if (!group || group->panelIds.size() < 2 ||
        std::ranges::find(group->panelIds, panelId.toStdString()) == group->panelIds.end() ||
        destinations.size() + 1 != qsizetype(group->panelIds.size()))
        return false;

    auto lookup = [&](const std::string& panel, const QString& element) -> PanelElement* {
        auto p = std::ranges::find(next.panels, panel, &Panel::id);
        if (p == next.panels.end())
            return nullptr;
        auto e = std::ranges::find(p->elements, element.toStdString(), &PanelElement::id);
        return e == p->elements.end() ? nullptr : &*e;
    };
    auto* source = lookup(panelId.toStdString(), elementId);
    if (!source)
        return false;
    std::vector<PanelElement*> matches;
    const auto link = QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
    for (const auto& panel : group->panelIds) {
        if (panel == panelId.toStdString())
            continue;
        auto* target = lookup(panel, destinations.value(QString::fromStdString(panel)).toString());
        if (!target || target->type != source->type || target->plugin != source->plugin)
            return false;
        matches.push_back(target);
    }
    if (!canJoin(next, *group, matches, source->syncId))
        return false;
    for (auto* target : matches)
        target->syncId = link;
    source->syncId = link;
    group->linkIds.push_back(link);
    PanelState::propagate(next, *source);
    return report(state_.replaceLayout(std::move(next)));
}

bool ManagerBridge::linkComponent(const QString& sourcePanel, const QString& sourceId,
                                  const QString& targetPanel, const QString& targetId) {
    return transferComponent(sourcePanel, sourceId, targetPanel, targetId, true);
}

bool ManagerBridge::unlinkComponent(const QString& panel, const QString& id) {
    auto next = state_.layout();
    for (auto& p : next.panels)
        if (p.id == panel.toStdString())
            for (auto& e : p.elements)
                if (e.id == id.toStdString() && !e.syncId.empty()) {
                    e.syncId.clear();
                    return report(state_.replaceLayout(std::move(next)));
                }
    return false;
}

bool ManagerBridge::transferComponent(const QString& sourcePanel, const QString& sourceId,
                                      const QString& targetPanel, const QString& targetId, bool link) {
    if (sourcePanel == targetPanel)
        return false;
    auto next = state_.layout();
    auto find = [&](const QString& panelId, const QString& elementId) -> PanelElement* {
        for (auto& panel : next.panels)
            if (panel.id == panelId.toStdString())
                for (auto& element : panel.elements)
                    if (element.id == elementId.toStdString())
                        return &element;
        return nullptr;
    };
    auto* source = find(sourcePanel, sourceId);
    auto* target = find(targetPanel, targetId);
    if (!source || !target || source->type != target->type || source->plugin != target->plugin)
        return false;
    if (!target->syncId.empty())
        return false; // Avoid silently merging two sets or modifying unseen peers.
    if (link) {
        if (source->syncId.empty())
            source->syncId = QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
        target->syncId = source->syncId;
    }
    target->options = source->options;
    target->presentation = source->presentation;
    return next == state_.layout() || report(state_.replaceLayout(std::move(next)));
}
bool ManagerBridge::setElementRegion(const QString& panelId, const QString& id, const QString& regionId) {
    return report(state_.setElementRegion(panelId.toStdString(), id.toStdString(), regionId.toStdString()));
}
bool ManagerBridge::removeWidgetReferences(const QString& widgetId) {
    if (widgetId.isEmpty())
        return false;
    auto next = state_.layout();
    const auto id = widgetId.toStdString();
    for (auto& panel : next.panels) {
        std::erase_if(panel.elements,
                      [&](const auto& element) { return element.type == "widget" && element.plugin == id; });
    }
    return next == state_.layout() || report(state_.replaceLayout(std::move(next)));
}
bool ManagerBridge::removeElement(const QString& panelId, const QString& id) {
    return report(state_.removeElement(panelId.toStdString(), id.toStdString()));
}
bool ManagerBridge::moveElement(const QString& panelId, const QString& id, int delta) {
    return report(state_.moveElement(panelId.toStdString(), id.toStdString(), delta));
}
bool ManagerBridge::setLaunchers(const QString& id, const QString& list) {
    QStringList trimmed;
    for (const auto& entry : list.split(',', Qt::SkipEmptyParts))
        if (!entry.trimmed().isEmpty())
            trimmed.push_back(entry.trimmed());
    return report(state_.setLaunchers(id.toStdString(), strings(trimmed)));
}
QString ManagerBridge::saveGroup(const QString& id, const QString& name, const QStringList& members,
                                 const QStringList& properties) {
    if (name.trimmed().isEmpty() || members.size() < 2)
        return {};
    auto next = state_.layout();
    const auto key = id.isEmpty() ? QString("group-%1").arg(nextGroup_) : id;
    auto it = std::ranges::find(next.groups, key.toStdString(), &SyncGroup::id);
    if (id.isEmpty()) {
        if (it != next.groups.end())
            return {};
        next.groups.emplace_back();
        it = next.groups.end() - 1;
    } else if (it == next.groups.end()) {
        return {};
    }
    // Removing a member releases its links. Joining requires an explicit
    // component choice so editing a group cannot overwrite local widgets.
    for (auto& panel : next.panels)
        if (!members.contains(QString::fromStdString(panel.id)))
            for (auto& item : panel.elements)
                if (std::ranges::find(it->linkIds, item.syncId) != it->linkIds.end())
                    item.syncId.clear();
    *it = {key.toStdString(), name.trimmed().toStdString(), strings(members), strings(properties),
           it->linkIds};
    if (next != state_.layout() && !report(state_.replaceLayout(std::move(next))))
        return {};
    if (id.isEmpty())
        ++nextGroup_;
    return key;
}
bool ManagerBridge::addGroup(const QString& name, const QStringList& members) {
    auto id = "group-" + std::to_string(nextGroup_);
    if (!state_.addGroup({id, name.toStdString(), strings(members), {"launchers"}}) &&
        !state_.addGroup({id, name.toStdString(), strings(members), {}}))
        return false;
    report(true);
    ++nextGroup_;
    return true;
}
bool ManagerBridge::renameGroup(const QString& id, const QString& name) {
    return report(state_.renameGroup(id.toStdString(), name.toStdString()));
}
bool ManagerBridge::removeGroup(const QString& id) {
    return report(state_.removeGroup(id.toStdString()));
}
bool ManagerBridge::setGroupMembers(const QString& id, const QStringList& members) {
    return report(state_.setGroupMembers(id.toStdString(), strings(members)));
}
bool ManagerBridge::setGroupProperties(const QString& id, const QStringList& properties) {
    return report(state_.setGroupProperties(id.toStdString(), strings(properties)));
}
QVariantList ManagerBridge::groupPreview(const QString& id, const QString& sourceId) const {
    // Use the same operation as the real copy, including region remapping and link cleanup.
    PanelState proposed;
    if (!proposed.loadLayout(state_.layout()) ||
        !proposed.synchronizeGroup(id.toStdString(), sourceId.toStdString()))
        return {};
    QVariantList result;
    for (size_t i = 0; i < state_.layout().panels.size(); ++i) {
        const auto& before = state_.layout().panels[i];
        const auto& after = proposed.layout().panels[i];
        if (before == after)
            continue;
        int removed = 0, replaced = 0, overrides = 0, detached = 0;
        for (const auto& old : before.elements) {
            auto it = std::ranges::find(after.elements, old.id, &PanelElement::id);
            const bool missing = it == after.elements.end();
            if (missing)
                ++removed;
            else if (*it != old)
                ++replaced;
            if (!old.syncId.empty() && (missing || it->syncId != old.syncId))
                ++detached;
            if ((!old.presentation.empty() && (missing || old.presentation != it->presentation)) ||
                (!old.options.empty() && (missing || old.options != it->options)))
                ++overrides;
        }
        result.append(
            QVariantMap{{"name", QString::fromStdString(before.name)},
                        {"added", int(after.elements.size()) - int(before.elements.size()) + removed},
                        {"replaced", replaced},
                        {"removed", removed},
                        {"overrides", overrides},
                        {"detached", detached}});
    }
    return result;
}

bool ManagerBridge::syncGroup(const QString& id, const QString& src) {
    return report(state_.synchronizeGroup(id.toStdString(), src.toStdString()));
}
void ManagerBridge::clearHistory() {
    state_.clearHistory();
    setStatus("Undo and redo history cleared");
    emit changed();
}
bool ManagerBridge::undo() {
    const bool ok = report(state_.undo());
    updateCounters();
    return ok;
}
bool ManagerBridge::redo() {
    const bool ok = report(state_.redo());
    updateCounters();
    return ok;
}
namespace {
QString loginEntry() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) +
           "/autostart/org.akpt.StartPanels.desktop";
}
QString installationFolder() {
    return QDir::homePath() + "/.local/lib/akpt/";
}
} // namespace
QString ManagerBridge::loginState() const {
    if (QCoreApplication::applicationFilePath() != QDir::homePath() + "/.local/bin/akpt-manager")
        return "external";
    QFile manifest(installationFolder() + "user-install.json");
    if (!manifest.open(QIODevice::ReadOnly) || manifest.size() > 16384)
        return "external";
    const auto hashes = QJsonDocument::fromJson(manifest.readAll()).object();
    const auto expected = hashes["login"].toString().toLatin1();
    if (expected.isEmpty() || hashes["login-template"] != hashes["login"])
        return "external";
    const auto matches = [&](const QString& path, const QByteArray& digest) {
        QFile file(path);
        QCryptographicHash hash(QCryptographicHash::Sha256);
        return !QFileInfo(path).isSymLink() && file.open(QIODevice::ReadOnly) && hash.addData(&file) &&
               hash.result().toHex() == digest;
    };
    if (!matches(QCoreApplication::applicationFilePath(), hashes["bin/akpt-manager"].toString().toLatin1()) ||
        !matches(installationFolder() + "start-panels.desktop.in", expected))
        return "external";
    const QFileInfo entry(loginEntry());
    if (entry.isSymLink())
        return "modified";
    if (!entry.exists())
        return "off";
    return matches(entry.filePath(), expected) ? "on" : "modified";
}

bool ManagerBridge::setLoginEnabled(bool enabled) {
    const auto state = loginState();
    if (state != "on" && state != "off")
        return false;
    if (enabled == (state == "on"))
        return true;
    const auto path = loginEntry();
    const bool ok = enabled ? QDir().mkpath(QFileInfo(path).absolutePath()) &&
                                  QFile::copy(installationFolder() + "start-panels.desktop.in", path)
                            : QFile::remove(path);
    setStatus(!ok       ? "Could not change login startup"
              : enabled ? "Saved panels will start at login"
                        : "Login startup disabled");
    return ok;
}

bool ManagerBridge::artworkAvailable(const QUrl& url) const {
    return url.isLocalFile() && url.host().isEmpty() && QFileInfo(url.toLocalFile()).isFile() &&
           QImageReader(url.toLocalFile()).canRead();
}

QString ManagerBridge::storagePath() const {
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/akpt/layout.json";
}
QString ManagerBridge::status() const {
    return status_;
}
QStringList ManagerBridge::savedFiles() const {
    // Only layout files owned by the panel manager, never unrelated user JSON files.
    const QDir dir(QFileInfo(storagePath()).absolutePath());
    return dir.entryList({"layout.json", "layout-*.json"}, QDir::Files | QDir::NoSymLinks, QDir::Name);
}
bool ManagerBridge::clearSavedFiles() {
    refreshRuntimeState();
    if (runtimeActive()) {
        setStatus("Stop all live panels before resetting layout files");
        return false;
    }
    const QDir dir(QFileInfo(storagePath()).absolutePath());
    QLockFile lock(storagePath() + ".lock");
    if (!lock.tryLock(100)) {
        setStatus("Layout is busy");
        return false;
    }
    const auto filenames = savedFiles();
    for (const auto& filename : filenames) {
        if (!QFile::remove(dir.absoluteFilePath(filename))) {
            setStatus("Could not remove " + filename + "; remaining files are unchanged");
            emit changed();
            return false;
        }
    }
    // Reset the in-memory layout state without auto-saving a new layout.
    auto defaults = starterLayout(displayNames());
    if (!state_.loadLayout(std::move(defaults))) {
        setStatus("Saved files cleared, but default layout state could not be restored");
        emit changed();
        return false;
    }
    file_.resetRevision();
    committed_ = state_.layout();
    updateCounters();
    setStatus(
        QString("Removed %1 saved configuration file(s); default layout restored").arg(filenames.size()));
    emit changed();
    return true;
}

void ManagerBridge::setStatus(const QString& message) {
    status_ = message;
    emit statusChanged();
}
void ManagerBridge::updateCounters() {
    nextPanel_ = 1;
    nextGroup_ = 1;
    for (const auto& panel : state_.layout().panels) {
        unsigned n = 0;
        if (sscanf(panel.id.c_str(), "panel-%u", &n) == 1)
            nextPanel_ = std::max(nextPanel_, n + 1);
    }
    for (const auto& group : state_.layout().groups) {
        unsigned n = 0;
        if (sscanf(group.id.c_str(), "group-%u", &n) == 1)
            nextGroup_ = std::max(nextGroup_, n + 1);
    }
}

QStringList ManagerBridge::savedPanelIds() const {
    QStringList ids;
    if (QFile::exists(storagePath()))
        for (const auto& panel : committed_.panels)
            ids.append(QString::fromStdString(panel.id));
    return ids;
}

bool ManagerBridge::applyLayout() {
    refreshRuntimeState();
    if (!transitions_.isEmpty()) {
        setStatus("Wait for panel changes to finish before applying");
        return false;
    }
    if (!saveLayout())
        return false;
    // Existing runtimes watch the atomic layout file. Only start missing IDs.
    const auto panels = committed_.panels;
    bool success = true;
    for (const auto& panel : panels) {
        const auto id = QString::fromStdString(panel.id);
        if (!panelRunning(id) && !launchPanel(id))
            success = false;
    }
    return success;
}

bool ManagerBridge::saveLayout() {
    if (!file_.write(state_.layout())) {
        setStatus(file_.error());
        return false;
    }
    committed_ = state_.layout();
    emit changed();
    setStatus("Layout applied");
    return true;
}
bool ManagerBridge::reloadLayout() {
    if (!QFile::exists(storagePath())) {
        setStatus("Using unsaved layout");
        return false;
    }
    if (!file_.read(state_)) {
        setStatus(file_.error());
        return false;
    }
    committed_ = state_.layout();
    updateCounters();
    emit changed();
    setStatus("Saved layout loaded");
    return true;
}

QStringList ManagerBridge::presets() const {
    QDir dir(QFileInfo(storagePath()).absolutePath() + "/presets");
    auto names = dir.entryList({"*.json"}, QDir::Files | QDir::NoSymLinks);
    for (auto& name : names)
        name.chop(5);
    return names;
}

void ManagerBridge::refreshIcons() {
    akpt::runtime::refreshIconTheme();
    refreshRuntimeState();
    for (const auto& id : runtimePanelIds_)
        QDBusConnection::sessionBus().asyncCall(
            QDBusMessage::createMethodCall(akpt::runtime::serviceNameForPanel(id), "/PanelRuntime",
                                           "org.akpt.PanelRuntime", "refreshIcons"));
    setStatus("Refreshed Studio icons and requested a reload on running panels");
}

namespace {
// Only appearance settings cross the theme boundary. Do not copy bindings,
// launchers, provider actions, per-application IDs or visibility preferences.
const QStringList appearanceKeys{
    "highlightActive", "activeUnderlineColor", "showAudioBadge", "showNotificationBadge", "showWindowCount", "previewDirection", "previewLayout",
    "previewWidth",    "previewHeight",  "previewRadius",   "previewFill",      "style",
    "hoverEffect",     "openHover",      "closedHover",     "displayMode",      "iconSpacing",
    "iconSize",        "hoverOpacity",   "itemRadius",      "magnification",    "influence",
    "displace",        "background",     "primary",         "secondary",        "tertiary"};
QString themeFolder(const QString& storage) {
    return QFileInfo(storage).absolutePath() + "/themes";
}
QString elementKey(const PanelElement& element, QMap<QString, int>& counts) {
    const auto type = QString::fromStdString(element.type);
    return type + "-" + QString::number(++counts[type]);
}
} // namespace

QStringList ManagerBridge::themes() const {
    auto names = QDir(themeFolder(storagePath())).entryList({"*.json"}, QDir::Files | QDir::NoSymLinks);
    for (auto& name : names)
        name.chop(5);
    return names;
}

bool ManagerBridge::saveTheme(const QString& id, const QString& name) {
    if (!QRegularExpression("^[A-Za-z0-9][A-Za-z0-9 _.-]{0,63}$").match(name).hasMatch()) {
        setStatus("Choose a theme name of 1–64 simple characters");
        return false;
    }
    const auto path = themeFolder(storagePath()) + "/" + name + ".json";
    if (!exportTheme(id, QUrl::fromLocalFile(path)))
        return false;
    emit changed();
    setStatus("Saved theme " + name);
    return true;
}

bool ManagerBridge::exportTheme(const QString& id, const QUrl& url) {
    const auto path = url.toLocalFile();
    if (!QDir::isAbsolutePath(path) || !path.endsWith(".json", Qt::CaseInsensitive)) {
        setStatus("Choose a local JSON file");
        return false;
    }
    for (const auto& panel : state_.layout().panels) {
        if (panel.id != id.toStdString())
            continue;
        QJsonObject regions, components;
        for (const auto& r : panel.regions)
            regions.insert(QString::fromStdString(r.id), QString::fromStdString(r.background));
        QMap<QString, int> counts;
        for (const auto& e : panel.elements) {
            const auto opts = QJsonDocument::fromJson(QByteArray::fromStdString(e.options)).object();
            QJsonObject look;
            for (const auto& key : appearanceKeys)
                if (opts.contains(key))
                    look.insert(key, opts.value(key));
            components.insert(elementKey(e, counts), look);
        }
        const auto bytes =
            QJsonDocument(QJsonObject{{"version", 1},
                                      {"style", QJsonObject::fromVariantMap(
                                                    LayoutFile::panelMap(panel)["style"].toMap())},
                                      {"regions", regions},
                                      {"components", components}})
                .toJson();
        const auto folder = QFileInfo(path).absolutePath();
        QLockFile lock(path + ".lock");
        QSaveFile file(path);
        if (!QDir().mkpath(folder) || !lock.tryLock() || QFileInfo::exists(path) ||
            !file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) {
            setStatus("Cannot save theme. Choose a new name and check folder permissions.");
            return false;
        }
        setStatus("Exported panel theme");
        return true;
    }
    return false;
}

bool ManagerBridge::loadTheme(const QString& id, const QString& name) {
    if (!themes().contains(name))
        return false;
    return importTheme(id, QUrl::fromLocalFile(themeFolder(storagePath()) + "/" + name + ".json"));
}

bool ManagerBridge::importTheme(const QString& id, const QUrl& url) {
    const auto path = url.toLocalFile();
    if (!QDir::isAbsolutePath(path) || !QFileInfo(path).isFile()) {
        setStatus("Choose a local theme file");
        return false;
    }
    QFile file(path);
    auto fail = [this] {
        setStatus("Invalid or unsupported theme. The draft is unchanged.");
        return false;
    };
    if (!file.open(QIODevice::ReadOnly) || file.size() > 1024 * 1024)
        return fail();
    const auto root = QJsonDocument::fromJson(file.readAll()).object();
    if (root["version"].toInt() != 1 || !root["regions"].isObject() || !root["components"].isObject())
        return fail();
    const auto style = root["style"].toObject();
    if (!style["accent"].isString() || !style["background"].isString() || !style["borderColor"].isString())
        return fail();
    auto next = state_.layout();
    for (auto& panel : next.panels) {
        if (panel.id != id.toStdString())
            continue;
        panel.style = {style["background"].toString().toStdString(), style["accent"].toString().toStdString(),
                       style["radius"].toInt(-2), style["borderColor"].toString().toStdString(),
                       style["borderWidth"].toInt(-1)};
        for (const auto* key : {"secondary", "tertiary"})
            if (style.contains(key) && !style.value(key).isString())
                return fail();
        panel.style.secondary = style.value("secondary").toString().toStdString();
        panel.style.tertiary = style.value("tertiary").toString().toStdString();
        if (style.contains("distributed") && !style["distributed"].isBool())
            return fail();
        panel.style.distributed = style["distributed"].toBool();
        for (const auto* key : {"adaptiveFloat", "glass"})
            if (style.contains(key) && !style[key].isBool())
                return fail();
        panel.style.adaptiveFloat = style["adaptiveFloat"].toBool();
        if (panel.style.adaptiveFloat && panel.floatingMargin == 0 && panel.visibility == "always")
            panel.floatingMargin = 8;
        panel.style.glass = style["glass"].toBool();
        if (style.contains("slidePopups") && !style["slidePopups"].isBool())
            return fail();
        panel.style.slidePopups = style["slidePopups"].toBool();
        if (!LayoutFile::setArtwork(panel.style, style.value("artwork").toVariant()))
            return fail();
        const auto regions = root["regions"].toObject();
        for (auto& r : panel.regions) {
            const auto key = QString::fromStdString(r.id);
            if (regions.contains(key))
                r.background = regions.value(key).toString().toStdString();
        }
        QMap<QString, int> counts;
        const auto components = root["components"].toObject();
        for (auto& e : panel.elements) {
            const auto key = elementKey(e, counts);
            if (!components.contains(key))
                continue;
            if (!components[key].isObject())
                return fail();
            auto opts = QJsonDocument::fromJson(QByteArray::fromStdString(e.options)).object();
            const auto look = components.value(key).toObject();
            for (const auto& field : appearanceKeys)
                opts.insert(field, look.value(field));
            if (!LayoutFile::validOptions(e.type, opts.toVariantMap()))
                return fail();
            e.options = opts.isEmpty() ? std::string{}
                                       : QJsonDocument(opts).toJson(QJsonDocument::Compact).toStdString();
            PanelState::propagate(next, e);
        }
        if (next != state_.layout() && !state_.replaceLayout(std::move(next)))
            return fail();
        emit changed();
        setStatus("Previewing theme " + QFileInfo(path).completeBaseName() + ". Apply to update the panel.");
        return true;
    }
    return false;
}

bool ManagerBridge::savePreset(const QString& name) {
    if (!QRegularExpression("^[A-Za-z0-9][A-Za-z0-9 _.-]{0,63}$").match(name).hasMatch()) {
        setStatus("Use 1–64 letters, digits, spaces, dots, hyphens or underscores");
        return false;
    }
    LayoutFile preset(QFileInfo(storagePath()).absolutePath() + "/presets/" + name + ".json");
    if (!preset.write(state_.layout())) {
        setStatus("Choose a new preset name. " + preset.error());
        return false;
    }
    emit changed();
    setStatus("Saved preset " + name);
    return true;
}

bool ManagerBridge::restorePreset(const QString& name) {
    refreshRuntimeState();
    if (runtimeActive()) {
        setStatus("Stop the running panels before restoring a preset");
        return false;
    }
    if (!presets().contains(name))
        return false;
    LayoutFile preset(QFileInfo(storagePath()).absolutePath() + "/presets/" + name + ".json");
    PanelState next;
    if (!preset.read(next)) {
        setStatus(preset.error());
        return false;
    }
    if (!report(state_.replaceLayout(next.layout())))
        return false;
    updateCounters();
    setStatus("Restored " + name + ". Undo returns to the previous layout.");
    return true;
}

bool ManagerBridge::applyPanel(const QString& id, const QVariantMap& values) {
    auto layout = state_.layout();
    auto str = [&](const char* key) { return values.value(key).toString().toStdString(); };
    for (auto& panel : layout.panels) {
        if (panel.id != id.toStdString())
            continue;
        const auto previous = panel;
        panel.style = {str("background"), str("accent"), values.value("radius", -1).toInt()};
        panel.style.secondary = values.contains("secondary") ? str("secondary") : previous.style.secondary;
        panel.style.tertiary = values.contains("tertiary") ? str("tertiary") : previous.style.tertiary;
        panel.style.artwork = previous.style.artwork;
        if (values.contains("artwork") && !LayoutFile::setArtwork(panel.style, values["artwork"])) {
            setStatus("Choose a local PNG, GIF, JPEG or WebP image");
            return false;
        }
        panel.style.distributed = values.value("distributed", previous.style.distributed).toBool();
        panel.style.adaptiveFloat = values.value("adaptiveFloat", previous.style.adaptiveFloat).toBool();
        panel.style.glass = values.value("glass", previous.style.glass).toBool();
        panel.style.slidePopups = values.value("slidePopups", previous.style.slidePopups).toBool();
        panel.style.borderWidth = values.value("borderWidth", previous.style.borderWidth).toInt();
        panel.style.borderColor =
            values.contains("borderColor") ? str("borderColor") : previous.style.borderColor;
        panel.syncTaskOrder = values.value("syncTaskOrder", previous.syncTaskOrder).toBool();
        panel.allDisplayTasks = values.value("allDisplayTasks", previous.allDisplayTasks).toBool();
        panel.mirrorDisplays = values.value("mirrorDisplays", previous.mirrorDisplays).toBool();
        if (values.contains("excludedDisplays"))
            panel.excludedDisplays = strings(values.value("excludedDisplays").toStringList());
        panel.name = str("name");
        panel.edge = str("edge");
        panel.height = values.value("height").toUInt();
        panel.lengthMode = str("lengthMode");
        panel.lengthValue = values.value("lengthValue").toUInt();
        panel.alignment = str("alignment");
        panel.floatingMargin = values.value("margin").toUInt();
        panel.visibility = str("visibility");
        panel.revealDelay = values.value("revealDelay", previous.revealDelay).toInt();
        panel.concealDelay = values.value("concealDelay", previous.concealDelay).toInt();
        // The three-region inspector must preserve imported custom regions.
        if (values.contains("leftEnd") && panel.regions.size() == 3 && panel.regions[0].id == "left" &&
            panel.regions[1].id == "center" && panel.regions[2].id == "right") {
            const int left = values.value("leftEnd").toInt(), right = values.value("rightStart").toInt();
            if (left < 5 || right > 95 || left >= right) {
                setStatus("Invalid region boundaries");
                return false;
            }
            panel.regions[0].end = panel.regions[1].start = left * 100;
            panel.regions[1].end = panel.regions[2].start = right * 100;
            panel.regions[0].alignment = str("left");
            panel.regions[1].alignment = str("center");
            panel.regions[2].alignment = str("right");
        }
        if (values.value("resetPopupColors").toBool()) {
            for (auto& e : panel.elements) {
                if (e.options.empty())
                    continue;
                auto opts = QJsonDocument::fromJson(QByteArray::fromStdString(e.options)).object();
                const auto original = opts;
                for (const auto* key : {"primary", "background", "secondary", "tertiary", "previewFill"})
                    opts.remove(key);
                if (opts == original)
                    continue;
                e.options = opts.isEmpty() ? std::string{}
                                           : QJsonDocument(opts).toJson(QJsonDocument::Compact).toStdString();
                PanelState::propagate(layout, e);
            }
        }
        if (panel == previous)
            return true;
        if (!state_.replaceLayout(std::move(layout))) {
            setStatus("Check panel name, size, boundaries and hex colors");
            return false;
        }
        return report(true);
    }
    return false;
}

void ManagerBridge::revert() {
    state_.loadLayout(committed_);
    updateCounters();
    setStatus("Draft discarded");
    emit changed();
}

bool ManagerBridge::setOptions(const QString& panel, const QString& element, const QVariantMap& values) {
    auto next = state_.layout();
    for (auto& p : next.panels) {
        if (p.id != panel.toStdString())
            continue;
        for (auto& e : p.elements) {
            if (e.id != element.toStdString())
                continue;
            if (!LayoutFile::validOptions(e.type, values)) {
                setStatus("Invalid component settings");
                return false;
            }
            e.options = values.isEmpty()
                            ? std::string{}
                            : QJsonDocument::fromVariant(values).toJson(QJsonDocument::Compact).toStdString();
            PanelState::propagate(next, e);
            return next == state_.layout() || report(state_.replaceLayout(std::move(next)));
        }
    }
    return false;
}

bool ManagerBridge::setPresentation(const QString& panel, const QString& element, const QVariantMap& root) {
    if (!root.isEmpty() && !WidgetStore::validRoot(root))
        return false;
    auto next = state_.layout();
    for (auto& p : next.panels) {
        if (p.id != panel.toStdString())
            continue;
        for (auto& e : p.elements) {
            if (e.id != element.toStdString())
                continue;
            e.presentation =
                root.isEmpty()
                    ? std::string{}
                    : QJsonDocument::fromVariant(root).toJson(QJsonDocument::Compact).toStdString();
            PanelState::propagate(next, e);
            return next == state_.layout() || report(state_.replaceLayout(std::move(next)));
        }
    }
    return false;
}

QString ManagerBridge::place(const QString& panel, const QString& element, const QString& region,
                             const QString& before, bool duplicate) {
    auto next = state_.layout();
    for (auto& p : next.panels) {
        if (p.id != panel.toStdString())
            continue;
        auto& items = p.elements;
        auto it = std::find_if(items.begin(), items.end(),
                               [&](const auto& e) { return e.id == element.toStdString(); });
        if (it == items.end())
            return {};
        auto copy = *it;
        copy.regionId = region.toStdString();
        if (duplicate) {
            copy.syncId.clear();
            copy.id = QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
        } else
            items.erase(it);
        auto pos = std::find_if(items.begin(), items.end(), [&](const auto& e) {
            return e.id == before.toStdString() && e.regionId == copy.regionId;
        });
        if (!before.isEmpty() && pos == items.end())
            return {};
        items.insert(pos, copy);
        if (next == state_.layout() || report(state_.replaceLayout(std::move(next))))
            return QString::fromStdString(copy.id);
        break;
    }
    return {};
}

bool ManagerBridge::renameRegion(const QString& panel, const QString& region, const QString& name) {
    if (name.trimmed().isEmpty() || name.size() > 80)
        return false;
    auto next = state_.layout();
    for (auto& p : next.panels) {
        if (p.id != panel.toStdString())
            continue;
        for (auto& r : p.regions) {
            if (r.id == region.toStdString()) {
                r.name = name.trimmed().toStdString();
                return next == state_.layout() || report(state_.replaceLayout(std::move(next)));
            }
        }
    }
    return false;
}

bool ManagerBridge::updateRegion(const QString& panel, int index, int end, const QString& alignment,
                                 const QString& background) {
    auto next = state_.layout();
    for (auto& p : next.panels) {
        if (p.id != panel.toStdString() || index < 0 || index >= int(p.regions.size()))
            continue;
        auto& region = p.regions[index];
        if (region.end != end) {
            if (index + 1 >= int(p.regions.size()) || end <= region.start ||
                end >= p.regions[index + 1].end || region.end != p.regions[index + 1].start)
                return false;
            region.end = p.regions[index + 1].start = end;
        }
        if (!background.isEmpty())
            region.background = background.toStdString();
        region.alignment = alignment.toStdString();
        return next == state_.layout() || report(state_.replaceLayout(std::move(next)));
    }
    return false;
}
