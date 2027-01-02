// SPDX-License-Identifier: MIT
#include "runtime/PanelController.hpp"
#include "runtime/StatusNotifierIcon.hpp"
#include "runtime/StudioRequest.hpp"

#include <LayerShellQt/Window>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>

#include "runtime/IconTheme.hpp"
#include <QDBusVariant>
#include <QFile>
#include <QFileInfo>
#include <QIcon>
#include <QRegion>
#include <QQuickItem>
#include <QKeyEvent>
#include <QNetworkInformation>
#include <QProcess>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QScreen>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>
#include <algorithm>
#include <utility>

namespace {
struct TrayAddress {
    QString service;
    QString path;
};

TrayAddress trayAddress(const QString& registered) {
    const auto slash = registered.indexOf('/');
    if (slash > 0)
        return {registered.left(slash), registered.mid(slash)};
    return {registered, "/StatusNotifierItem"};
}
} // namespace

PanelController::PanelController(QVariantMap panel, QRect screenGeometry, QObject* parent)
    : QObject(parent), panel_(std::move(panel)), screenGeometry_(screenGeometry), applications_(this),
      widgets_(this),
      tasks_(panel_.value("launchers").toStringList(), taskScreen(), &applications_, this) {
    if (QNetworkInformation::loadDefaultBackend()) {
        auto* network = QNetworkInformation::instance();
        connect(network, &QNetworkInformation::reachabilityChanged, this, &PanelController::networkChanged);
        connect(network, &QNetworkInformation::transportMediumChanged, this,
                &PanelController::networkChanged);
    }
    revealTimer_.setSingleShot(true);
    connect(&revealTimer_, &QTimer::timeout, this, [this] {
        if (hovered_)
            setConcealed(false);
    });
    concealTimer_.setSingleShot(true);
    concealTimer_.setInterval(750);
    connect(&concealTimer_, &QTimer::timeout, this, [this] {
        if (!hovered_)
            setConcealed(true);
    });
    dodgeTimer_.setSingleShot(true);
    dodgeTimer_.setInterval(80);
    connect(&dodgeTimer_, &QTimer::timeout, this, &PanelController::evaluateDodge);
    connect(&tasks_, &TaskAdapter::desktopChanged, this, [this] {
        if (showingDesktop()) {
            concealTimer_.stop();
            setConcealed(false);
        } else if (!hovered_)
            scheduleConceal();
        dodgeTimer_.start();
        emit desktopChanged();
    });
    connect(&tasks_, &TaskAdapter::tasksChanged, this, [this] {
        emit tasksChanged();
        dodgeTimer_.start();
    });
    connect(&tasks_, &TaskAdapter::orderMoved, this, &PanelController::taskOrderMoved);
    connect(&tasks_, &TaskAdapter::launchersChanged, this, [this] {
        const auto before = panel_.value("launchers").toStringList();
        panel_["launchers"] = tasks_.launcherIds();
        panel_["launchersText"] = tasks_.launcherIds().join(", ");
        emit pinsEdited(before, tasks_.launcherIds());
        emit panelChanged();
    });
    connect(&applications_, &ApplicationCatalog::shortcutMissing, this, &PanelController::editShortcut);
    connect(&applications_, &ApplicationCatalog::applicationsChanged, this, [this] {
        refreshBackgroundApps();
        emit applicationsChanged();
        emit tasksChanged();
        refreshTrayItems();
    });
    connect(&widgets_, &WidgetProvider::changed, this, [this] {
        ++widgetRevision_;
        emit widgetRevisionChanged();
    });

    auto bus = QDBusConnection::sessionBus();
    bus.connect("org.kde.StatusNotifierWatcher", "/StatusNotifierWatcher", "org.kde.StatusNotifierWatcher",
                "StatusNotifierItemRegistered", this, SLOT(onTrayItemChanged(QString)));
    bus.connect("org.kde.StatusNotifierWatcher", "/StatusNotifierWatcher", "org.kde.StatusNotifierWatcher",
                "StatusNotifierItemUnregistered", this, SLOT(onTrayItemChanged(QString)));
    watchBackgroundApps();
    connect(&trayMenu_, &TrayMenu::quitRequested, this, &PanelController::beginTrayQuit);
    connect(&trayMenu_, &TrayMenu::failed, this,
            [this] { callTray(menuKey_, "ContextMenu", menuPosition_.x(), menuPosition_.y()); });
    trayTimer_.setSingleShot(true);
    trayTimer_.setInterval(30);
    connect(&trayTimer_, &QTimer::timeout, this, &PanelController::readTray);
    refreshTrayItems();
}

QVariantMap PanelController::panel() const { return panel_; }
QVariantMap PanelController::windowCounts() const {
    QVariantMap result;
    for (const auto& task : tasks()) {
        const auto group = task.toMap();
        const int count = group.value("windows").toList().size();
        for (const auto key : {"desktopId", "appId"}) {
            const auto id = group.value(key).toString();
            if (!id.isEmpty()) result.insert(id, count);
        }
    }
    return result;
}

QVariantList PanelController::tasks() const { return tasks_.tasks(); }
QVariantList PanelController::applications() const { return applications_.applications(); }
QStringList PanelController::applicationCategories() const { return applications_.categories(); }
QVariantList PanelController::trayItems() const { return trayItems_; }
bool PanelController::nativeTasksAvailable() const { return tasks_.nativeTasksAvailable(); }
bool PanelController::concealed() const { return concealed_; }
int PanelController::widgetRevision() const { return widgetRevision_; }
QString PanelController::activePanelId() const { return panel_.value("id").toString(); }
void PanelController::quit() { QCoreApplication::quit(); }
void PanelController::activateTask(int row) { tasks_.activate(row); }
void PanelController::newTaskInstance(int row) { tasks_.newInstance(row); }
void PanelController::closeTask(int row) { tasks_.close(row); }
void PanelController::toggleTaskMinimized(int row) { tasks_.toggleMinimized(row); }
void PanelController::toggleTaskPinned(int row) { tasks_.togglePinned(row); }
QStringList PanelController::launcherIds() const { return tasks_.launcherIds(); }
bool PanelController::launchApplication(const QString& desktopId) { return applications_.launch(desktopId); }
bool PanelController::launchApplicationAction(const QString& desktopId, const QString& actionId) {
    return applications_.launchAction(desktopId, actionId);
}
void PanelController::pinApplication(const QString& desktopId) { tasks_.pinApplication(desktopId); }
QVariantMap PanelController::widgetInfo(const QString& plugin) const { return widgets_.info(plugin); }

QVariantMap PanelController::structure() const {
    auto result = panel_;
    result.remove("launchers");
    result.remove("launchersText");
    return result;
}

void PanelController::updatePins(const QStringList& pins) {
    if (tasks_.launcherIds() == pins)
        return;
    panel_["launchersText"] = pins.join(", ");
    panel_["launchers"] = pins;
    tasks_.configure(pins, taskScreen());
    emit panelChanged();
}

void PanelController::configure(const QVariantMap& panel, const QRect& geometry) {
    concealTimer_.stop();
    revealTimer_.stop();
    dodgeTimer_.stop();
    setConcealed(false);
    screenGeometry_ = geometry;
    if (panel_.value("syncTaskOrder", true) != panel.value("syncTaskOrder", true))
        tasks_.adoptOrder({});
    panel_ = panel;
    tasks_.configure(panel_.value("launchers").toStringList(), taskScreen());
    emit structureChanged();
    emit panelChanged();
}

void PanelController::attachWindow(QQuickWindow* window, LayerShellQt::Window* layerWindow, QSize fullSize,
                                   bool preview) {
    window_ = window;
    layerWindow_ = layerWindow;
    fullSize_ = fullSize;
    preview_ = preview;
    updateDocking(true);
    updateInputRegion();
    const auto visibility = panel_.value("visibility").toString();
    if (visibility == "autohide") {
        concealTimer_.setInterval(panel_.value("concealDelay", 650).toInt());
        concealTimer_.start();
    } else if (visibility == "dodge-windows")
        dodgeTimer_.start();
}

void PanelController::updateInputRegion() {
    if (!window_ || preview_)
        return;
    QRegion input;
    if (!concealed_ && panel_.value("style").toMap().value("distributed").toBool()) {
        // Use the same logical coordinates as the painted strips. Qt handles
        // device scaling. The exclusive zone belongs to the entire layer.
        for (const auto* item : window_->contentItem()->childItems()) {
            if (!item->isVisible() || (item->objectName() != "regionSurface" && item->objectName() != "showDesktop"))
                continue;
            input += QRectF(item->position(), item->size()).toAlignedRect();
        }
    }
    // An empty Qt mask restores full input (including an empty panel's
    // context menu and the auto-hide reveal strip).
    if (input != window_->mask())
        window_->setMask(input);
}

void PanelController::setHovered(bool hovered) {
    hovered_ = hovered;
    revealTimer_.stop();
    if (hovered) {
        concealTimer_.stop();
        const auto delay = panel_.value("revealDelay").toInt();
        if (concealed_ && delay > 0)
            revealTimer_.start(delay);
        else
            setConcealed(false);
    } else
        scheduleConceal();
}

void PanelController::scheduleConceal() {
    const auto visibility = panel_.value("visibility").toString();
    if (visibility == "autohide") {
        concealTimer_.setInterval(panel_.value("concealDelay", 650).toInt());
        concealTimer_.start();
    } else if (visibility == "dodge-windows")
        dodgeTimer_.start();
}

void PanelController::setConcealed(bool concealed) {
    if (preview_ || !window_ || concealed_ == concealed || (concealed && showingDesktop()))
        return;
    concealed_ = concealed;
    // A floating panel must still expose its reveal strip at the physical edge.
    if (layerWindow_) {
        const int gap = concealed ? 0 : panel_.value("floatingMargin").toInt();
        const auto edge = panel_.value("edge").toString();
        layerWindow_->setMargins({edge == "left" ? gap : 0, edge == "top" ? gap : 0,
                                  edge == "right" ? gap : 0, edge == "bottom" ? gap : 0});
    }
    const bool vertical =
        panel_.value("edge").toString() == "left" || panel_.value("edge").toString() == "right";
    const int revealStrip = 3;
    window_->resize(vertical ? QSize(concealed ? revealStrip : fullSize_.width(), fullSize_.height())
                             : QSize(fullSize_.width(), concealed ? revealStrip : fullSize_.height()));
    updateInputRegion();
    emit concealedChanged();
}

void PanelController::setMenuVisible(bool visible) {
    menuVisible_ = visible;
    // Recheck the final window state after focus returns to the desktop.
    if (!visible)
        dodgeTimer_.start();
}

void PanelController::updateDocking(bool configuring) {
    const auto edge = panel_.value("edge").toString();
    const int gap = panel_.value("floatingMargin").toInt();
    const bool adaptive = !preview_ && layerWindow_ && gap > 0 &&
        panel_.value("visibility") == "always" && panel_.value("style").toMap().value("adaptiveFloat").toBool();
    // Use the floating work area for both states. A tiled window can grow
    // when we release the gap without causing the panel to float again.
    const int inset = gap + panel_.value("height").toInt();
    const auto work = screenGeometry_.adjusted(edge == "left" ? inset : 0, edge == "top" ? inset : 0,
                                               edge == "right" ? -inset : 0, edge == "bottom" ? -inset : 0);
    const bool dock = adaptive && !showingDesktop() && tasks_.hasDockedWindow(screenGeometry_, work);
    if (adaptive && (configuring || docked_ != dock)) {
        const int margin = dock ? 0 : gap;
        if (panel_.value("lengthMode") == "fill") {
            const bool vertical = edge == "left" || edge == "right";
            QSize size = fullSize_;
            if (dock) {
                if (vertical)
                    size.setHeight(screenGeometry_.height());
                else
                    size.setWidth(screenGeometry_.width());
            }
            window_->resize(size);
        }
        layerWindow_->setMargins({edge == "left" ? margin : 0, edge == "top" ? margin : 0,
                                  edge == "right" ? margin : 0, edge == "bottom" ? margin : 0});
    }
    if (docked_ != dock) {
        docked_ = dock;
        emit dockedChanged();
    }
}

void PanelController::evaluateDodge() {
    // A menu and its click-away surface can change focus and window geometry.
    // Keep their anchor stationary through both the opening and closing slide.
    if (menuVisible_)
        return;
    updateDocking();
    if (panel_.value("visibility").toString() != "dodge-windows" || hovered_)
        return;
    const auto edge = panel_.value("edge").toString();
    const auto alignment = panel_.value("alignment").toString();
    const bool vertical = edge == "left" || edge == "right";
    const int margin = panel_.value("floatingMargin").toInt();
    const auto slack = screenGeometry_.size() - fullSize_;
    const int space = vertical ? slack.height() : slack.width();
    const bool centered = panel_.value("lengthMode") == "fill" || alignment == "center";
    const int along = centered ? space / 2 : alignment == "end" ? space : 0;
    const QPoint origin(vertical ? (edge == "left" ? margin : slack.width() - margin) : along,
                        vertical ? along : (edge == "top" ? margin : slack.height() - margin));
    setConcealed(tasks_.hasWindowIntersecting(QRect(screenGeometry_.topLeft() + origin, fullSize_)));
}

void PanelController::updateContentExtent(int extent) {
    if (panel_.value("lengthMode").toString() != "fit" || !window_ || extent <= 0)
        return;
    const bool vertical =
        panel_.value("edge").toString() == "left" || panel_.value("edge").toString() == "right";
    const int available = vertical ? screenGeometry_.height() : screenGeometry_.width();
    const int resolved = std::clamp(extent, std::min(64, available), available);
    if (vertical)
        fullSize_.setHeight(resolved);
    else
        fullSize_.setWidth(resolved);
    if (!concealed_)
        window_->resize(fullSize_);
}

void PanelController::onTrayItemChanged(const QString&) { refreshTrayItems(); }
void PanelController::onTrayVisualChanged() { refreshTrayItems(); }

void PanelController::refreshTrayItems() {
    if (readingTray_)
        trayDirty_ = true;
    else if (!trayTimer_.isActive())
        trayTimer_.start();
}

void PanelController::readTray() {
    readingTray_ = true;
    auto bus = QDBusConnection::sessionBus();
    auto query = QDBusMessage::createMethodCall("org.kde.StatusNotifierWatcher", "/StatusNotifierWatcher",
                                                "org.freedesktop.DBus.Properties", "Get");
    query.setAutoStartService(false);
    query << "org.kde.StatusNotifierWatcher" << "RegisteredStatusNotifierItems";
    auto* watcher = new QDBusPendingCallWatcher(bus.asyncCall(query, 1000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, bus](auto* done) mutable {
        QDBusPendingReply<QDBusVariant> reply = *done;
        done->deleteLater();
        trayOrder_ = reply.isError() ? QStringList{} : reply.value().variant().toStringList().mid(0, 256);
        trayOrder_.removeDuplicates();
        for (const auto& key : std::as_const(traySubscriptions_)) {
            if (trayOrder_.contains(key))
                continue;
            const auto a = trayAddress(key);
            for (auto signal : {"NewIcon", "NewAttentionIcon", "NewTitle", "NewToolTip"})
                bus.disconnect(a.service, a.path, "org.kde.StatusNotifierItem", signal, this,
                               SLOT(onTrayVisualChanged()));
            bus.disconnect(a.service, a.path, "org.kde.StatusNotifierItem", "NewStatus", this,
                           SLOT(onTrayItemChanged(QString)));
            trayCache_.remove(key);
            trayOwners_.remove(key);
            traySenders_.remove(key);
        }
        pendingItems_ = trayOrder_.size();
        for (const auto& key : std::as_const(trayOrder_)) {
            if (!traySubscriptions_.contains(key)) {
                const auto a = trayAddress(key);
                for (auto signal : {"NewIcon", "NewAttentionIcon", "NewTitle", "NewToolTip"})
                    bus.connect(a.service, a.path, "org.kde.StatusNotifierItem", signal, this,
                                SLOT(onTrayVisualChanged()));
                bus.connect(a.service, a.path, "org.kde.StatusNotifierItem", "NewStatus", this,
                            SLOT(onTrayItemChanged(QString)));
            }
            readItem(key);
        }
        traySubscriptions_ = QSet<QString>(trayOrder_.cbegin(), trayOrder_.cend());
        publishTray();
        if (!pendingItems_)
            finishTray();
    });
}

void PanelController::readItem(const QString& key) {
    const auto a = trayAddress(key);
    auto query =
        QDBusMessage::createMethodCall(a.service, a.path, "org.freedesktop.DBus.Properties", "GetAll");
    query.setAutoStartService(false);
    query << "org.kde.StatusNotifierItem";
    auto* watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(query, 1000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, key](auto* done) {
        QDBusPendingReply<QVariantMap> reply = *done;
        done->deleteLater();
        const auto values = reply.isError() ? QVariantMap{} : reply.value();
        // Untitled toolkit items may use the same generic Id in unrelated apps.
        // Resolve the unique D-Bus sender once per registration, without blocking the UI.
        const auto sender = reply.reply().service().isEmpty() ? trayAddress(key).service : reply.reply().service();
        if (!values.isEmpty() && (sender.startsWith(':') || !traySenders_.contains(key)))
            traySenders_.insert(key, sender);
        if (!values.isEmpty() && values.value("Title").toString().isEmpty() && !sender.isEmpty()) {
            const auto cached = trayOwners_.value(key);
            if (cached.first == sender) {
                acceptItem(key, values, cached.second);
                return;
            }
            auto pidQuery = QDBusMessage::createMethodCall("org.freedesktop.DBus", "/org/freedesktop/DBus",
                                                          "org.freedesktop.DBus", "GetConnectionUnixProcessID");
            pidQuery << sender;
            auto* pidWatcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(pidQuery, 1000), this);
            connect(pidWatcher, &QDBusPendingCallWatcher::finished, this, [this, key, sender, values](auto* result) {
                QDBusPendingReply<uint> pid = *result;
                result->deleteLater();
                QString owner;
                if (pid.isValid()) {
                    const QFileInfo exe(QString("/proc/%1/exe").arg(pid.value()));
                    owner = QFileInfo(exe.symLinkTarget()).fileName();
                    if (owner == "xdg-dbus-proxy") {
                        // The bus peer forwards messages for the sandbox. Use its
                        // scope for presentation only, never as a process target.
                        QFile scope(QString("/proc/%1/cgroup").arg(pid.value()));
                        owner = scope.open(QIODevice::ReadOnly) ? flatpakTrayId(scope.read(16384)) : QString{};
                    }
                }
                trayOwners_.insert(key, {sender, owner});
                acceptItem(key, values, owner);
            });
            return;
        }
        acceptItem(key, values, {});
    });
}

void PanelController::acceptItem(const QString& key, const QVariantMap& values, const QString& owner) {
    const bool attention = values.value("Status") == "NeedsAttention";
    if (values.isEmpty()) {
        trayCache_.remove(key);
    } else {
        auto icon = values.value("IconName").toString();
        if (attention && !values.value("AttentionIconName").toString().isEmpty())
            icon = values.value("AttentionIconName").toString();
        const auto height = panel_.value("height").toInt();
        auto source = attention ? statusNotifierPixmapDataUrl(values.value("AttentionIconPixmap"), height)
                                : QString{};
        if (source.isEmpty() && (!attention || icon.isEmpty()))
            source = statusNotifierPixmapDataUrl(values.value("IconPixmap"), height);
        auto title = values.value("Title").toString();
        const auto id = values.value("Id").toString();
        const auto hint = title.isEmpty() ? statusNotifierToolTipTitle(values.value("ToolTip")) : QString{};
        auto app = applications_.trayMetadata(owner.isEmpty() ? id : owner);
        if (app.isEmpty() && !hint.isEmpty())
            app = applications_.trayMetadata(hint);
        if (app.isEmpty() && !owner.isEmpty() && !id.isEmpty())
            app = applications_.trayMetadata(id);
        if (title.isEmpty() || title == id) {
            title = app.value("name").toString();
            if (title.isEmpty())
                title = hint.isEmpty() ? (owner.isEmpty() ? id : owner) : hint;
        }
        if (source.isEmpty() && QFileInfo(icon).isAbsolute() && QFileInfo(icon).isFile())
            source = QUrl::fromLocalFile(icon).toString();
        if (source.isEmpty() && !QIcon::hasThemeIcon(icon)) {
            const auto path = values.value("IconThemePath").toString();
            if (QFileInfo(path).isAbsolute() && !icon.contains('/') && !icon.isEmpty()) {
                for (const auto& suffix : {".png", ".svg", ".xpm"}) {
                    const QFileInfo candidate(path + "/" + icon + suffix);
                    if (candidate.isFile()) {
                        source = QUrl::fromLocalFile(candidate.absoluteFilePath()).toString();
                        break;
                    }
                }
            }
            if (source.isEmpty() && !app.isEmpty()) {
                icon = app.value("iconName").toString();
                source = app.value("iconSource").toString();
            }
        }
        if (source.isEmpty() && !QIcon::hasThemeIcon(icon) && !app.isEmpty())
            icon = "application-x-executable";
        if (app.isEmpty() && !title.isEmpty())
            app = applications_.trayMetadata(title);
        trayCache_[key] = {{"key", key},
                           {"desktopId", app.value("id")},
                           {"appName", app.value("name")},
                           {"identity", id.isEmpty() ? key : id},
                           {"visibilityId", owner.isEmpty() ? (id.isEmpty() ? key : id) : owner + "/" + id},
                           {"title", title},
                           {"iconName", icon},
                           {"iconSource", source},
                           {"status", values.value("Status")},
                           {"category", values.value("Category")},
                           {"menu", values.value("Menu").value<QDBusObjectPath>().path()},
                           {"isMenu", values.value("ItemIsMenu").toBool()}};
    }
    publishTray();
    if (--pendingItems_ == 0)
        finishTray();
}

void PanelController::publishTray() {
    QVariantList next, passive;
    for (const auto& key : std::as_const(trayOrder_)) {
        const auto item = trayCache_.constFind(key);
        if (item != trayCache_.cend() && (!closingTrayOwners_.contains(key) ||
            closingTrayOwners_.value(key) != traySenders_.value(key)))
            (item->value("status") == "Passive" ? passive : next).append(*item);
    }
    for (const auto& app : std::as_const(backgroundApps_)) {
        const auto id = app.value("identity").toString();
        const auto instance = app.value("instance").toString();
        if ((pendingQuits_.contains(id) && pendingQuits_.value(id) == instance) ||
            (closingInstances_.contains(id) && closingInstances_.value(id) == instance))
            continue;
        const bool represented = std::any_of(trayCache_.cbegin(), trayCache_.cend(), [&](const auto& item) {
            return item.value("identity") == id || item.value("identity") == id + ".desktop" ||
                   item.value("iconName") == id || item.value("title") == app.value("title");
        });
        if (!represented)
            next.append(app);
    }
    if (next != trayItems_ || passive != passiveItems_) {
        passiveItems_ = passive;
        trayItems_ = next;
        emit trayItemsChanged();
    }
}

void PanelController::finishTray() {
    readingTray_ = false;
    if (std::exchange(trayDirty_, false))
        refreshTrayItems();
}

void PanelController::callTray(const QString& key, const QString& method, int x, int y) {
    if (!trayCache_.contains(key))
        return;
    const auto a = trayAddress(key);
    auto message = QDBusMessage::createMethodCall(a.service, a.path, "org.kde.StatusNotifierItem", method);
    message.setAutoStartService(false);
    message << x << y;
    QDBusConnection::sessionBus().asyncCall(message, 1000);
}

static QStringList trayNames(const QVariantMap& item) {
    return {item.value("appName").toString(), item.value("title").toString(), item.value("identity").toString()};
}

bool PanelController::openTrayApplication(const QVariantMap& item) {
    const auto desktop = item.value("desktopId").toString();
    if (preview_ || desktop.isEmpty())
        return false;
    if (tasks_.activateApplication(desktop))
        return true;
    // Discord can remain in the tray without a KWin window. Its installed
    // single-instance launcher can reopen it even when the tray event fails.
    // Avoid launching arbitrary apps that could create duplicate instances.
    return (desktop == "com.discordapp.Discord.desktop" || desktop == "discord.desktop") &&
           applications_.launch(desktop);
}

void PanelController::selectTrayAction(int index) {
    const auto item = trayCache_.value(menuKey_);
    if (index >= 0 && !trayMenu_.canGoBack() && index == trayMenu_.showIndex(trayNames(item)) &&
        openTrayApplication(item)) {
        trayMenu_.clear();
        emit trayMenu_.dismissed();
        return;
    }
    trayMenu_.select(index);
}

void PanelController::showTrayWindow(const QString& key, int x, int y) {
    const auto item = trayCache_.value(key);
    if (item.isEmpty() || openTrayApplication(item))
        return;

    // Some indicators only expose a show command through their D-Bus
    // menu. Query it separately so the right-click menu stays untouched.
    const auto path = item.value("menu").toString();
    const auto owner = traySenders_.value(key);
    if (!owner.startsWith(':') || path.isEmpty() || path == "/NO_DBUSMENU") {
        activateTrayItem(key, x, y);
        return;
    }
    auto* menu = new TrayMenu(this);
    auto resolve = [this, menu, key, owner, item, x, y] {
        menu->deleteLater();
        if (traySenders_.value(key) != owner || !trayCache_.contains(key))
            return;
        const auto index = menu->showIndex(trayNames(item));
        if (index >= 0)
            menu->select(index);
        else
            activateTrayItem(key, x, y);
    };
    connect(menu, &TrayMenu::ready, this, resolve);
    connect(menu, &TrayMenu::failed, this, resolve);
    menu->open(owner, path);
}

void PanelController::secondaryActivateTrayItem(const QString& key, int x, int y) {
    callTray(key, "SecondaryActivate", x, y);
}
void PanelController::contextTrayItem(const QString& key, int x, int y) {
    const auto path = trayCache_.value(key).value("menu").toString();
    if (path.isEmpty() || path == "/NO_DBUSMENU") {
        callTray(key, "ContextMenu", x, y);
        return;
    }
    menuKey_ = key;
    menuPosition_ = {x, y};
    // Address the menu and its eventual click to the same unique owner.
    // Qt may omit the sender on a method reply to a well-known name.
    auto owner = trayAddress(key).service;
    if (!owner.startsWith(':')) {
        const auto* bus = QDBusConnection::sessionBus().interface();
        owner = bus ? bus->serviceOwner(owner).value() : QString{};
        if (owner.isEmpty())
            return;
        traySenders_.insert(key, owner);
    }
    trayMenu_.open(owner, path);
}
void PanelController::scrollTrayItem(const QString& key, int delta, const QString& orientation) {
    if (!trayCache_.contains(key))
        return;
    const auto a = trayAddress(key);
    auto message = QDBusMessage::createMethodCall(a.service, a.path, "org.kde.StatusNotifierItem", "Scroll");
    message.setAutoStartService(false);
    message << delta << orientation;
    QDBusConnection::sessionBus().asyncCall(message, 1000);
}

QString PanelController::networkIcon() const {
    using Network = QNetworkInformation;
    const auto* network = Network::instance();
    if (network && network->reachability() == Network::Reachability::Disconnected)
        return "network-offline";
    if (network && network->transportMedium() == Network::TransportMedium::Ethernet)
        return "network-wired";
    if (network && network->transportMedium() == Network::TransportMedium::Cellular)
        return "network-cellular";
    return "network-wireless";
}

QObject* PanelController::previewRenderer(QObject* host) {
    if (preview_ || !tasks_.canPreview() || !host)
        return nullptr;
    auto* engine = qmlEngine(host);
    if (!engine)
        return nullptr;
    if (auto* window = qobject_cast<QQuickWindow*>(host)) {
        // A hidden preview never needs its previous scene or GPU attachments.
        window->setPersistentSceneGraph(false);
        window->setPersistentGraphics(false);
    }
    if (!renderer_) {
        auto* component = new QQmlComponent(engine, engine);
        component->loadFromModule("org.kde.pipewire", "PipeWireSourceItem");
        renderer_ = component;
        if (component->isError())
            qInfo("Live previews unavailable. Install the system KPipeWire QML module.");
    }
    auto* component = qobject_cast<QQmlComponent*>(renderer_.data());
    return component->isReady() ? component : nullptr;
}

void PanelController::refreshIcons() {
    akpt::runtime::refreshIconTheme();
    applications_.refresh();
    refreshTrayItems();
    tasks_.refreshIcons();
    emit applicationsChanged();
    emit trayItemsChanged();
    emit iconThemeChanged();
}

bool PanelController::eventFilter(QObject* object, QEvent* event) {
    if (event->type() == QEvent::KeyPress && static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape) {
        if (auto* flyout = qobject_cast<QQuickWindow*>(object); flyout && flyout->isVisible()) {
            if (flyout->property("powerOpen").toBool())
                QMetaObject::invokeMethod(flyout, "closePower");
            else if (flyout->metaObject()->indexOfMethod("dismiss()") >= 0)
                QMetaObject::invokeMethod(flyout, "dismiss");
            else
                flyout->hide();
            return true;
        }
    }
    return QObject::eventFilter(object, event);
}

void PanelController::requestStudio(bool pin, const QString& identity, uint pid, const QString& menu) {
    const auto panel = activePanelId();
    const auto request = akpt::runtime::studioRequest(panel, pin, identity, pid, menu);
    auto* pending = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(request), this);
    connect(pending, &QDBusPendingCallWatcher::finished, this, [=, this] {
        pending->deleteLater();
        if (!pending->isError()) {
            // Resolve the unique sender of the reply. The well-known name may
            // have passed to a different Studio by the time KWin gets the request.
            auto query = QDBusMessage::createMethodCall("org.freedesktop.DBus", "/org/freedesktop/DBus",
                                                        "org.freedesktop.DBus", "GetConnectionUnixProcessID");
            query << pending->reply().service();
            auto* owner = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(query, 1000), this);
            connect(owner, &QDBusPendingCallWatcher::finished, this, [this](auto* result) {
                QDBusPendingReply<uint> process = *result;
                result->deleteLater();
                if (process.isValid())
                    tasks_.activateStudio(process.value());
            });
            return;
        }
        // A slow reply may still open the dialog. Only launch if no Studio received the request.
        const auto error = pending->error().type();
        if (error != QDBusError::ServiceUnknown && error != QDBusError::Disconnected &&
            pending->error().name() != "org.freedesktop.DBus.Error.NameHasNoOwner") {
            qWarning() << "Cannot reach Panel Studio:" << pending->error();
            return;
        }
        QStringList args{"--panel=" + panel};
        if (pin)
            args << "--add-shortcut" << "--associate=" + identity.left(255) << "--bundle-pid=" + QString::number(pid);
        else
            args << "--edit-menu=" + menu;
        QProcess::startDetached(QCoreApplication::applicationDirPath() + "/akpt-manager", args);
    });
}

void PanelController::openStudio(const QString& menuId) {
    if (!preview_)
        requestStudio(false, {}, 0, menuId);
}

QString PanelController::pinWindow(int row, const QVariantMap& reviewed) {
    const auto current = windowShortcut(row);
    if (current.isEmpty() || current.value("identity") != reviewed.value("identity") ||
        current.value("file") != reviewed.value("file"))
        return "The window changed or closed. Reopen its task menu.";
    const auto saved = applications_.createShortcut(current);
    if (saved.contains("error"))
        return saved.value("error").toString();
    tasks_.pinApplication(saved.value("id").toString());
    return {};
}

void PanelController::editShortcut(const QString& id) {
    if (!preview_ && !id.isEmpty())
        QProcess::startDetached(QCoreApplication::applicationDirPath() + "/akpt-manager",
                                {"--edit-shortcut", id});
}

void PanelController::addShortcut(const QString& identity, uint bundlePid) {
    if (preview_)
        return;
    requestStudio(true, identity, bundlePid, {});
}

bool PanelController::openSettings(const QString& key) {
    static const QMap<QString, QString> pages{{"notifications", "kcm_notifications"},
                                              {"users", "kcm_users"},
                                              {"sound", "kcm_pulseaudio"},
                                              {"network", "kcm_networkmanagement"},
                                              {"bluetooth", "kcm_bluetooth"},
                                              {"brightness", "kcm_kscreen"},
                                              {"power", "kcm_powerdevilprofilesconfig"}};
    return !preview_ && pages.contains(key) && QProcess::startDetached("systemsettings", {pages.value(key)});
}
void PanelController::changeVolume(int step) {
    if (preview_)
        return;
    if (step == 0)
        QProcess::startDetached("wpctl", {"set-mute", "@DEFAULT_AUDIO_SINK@", "toggle"});
    else
        QProcess::startDetached(
            "wpctl", {"set-volume", "--limit", "1.0", "@DEFAULT_AUDIO_SINK@", step > 0 ? "5%+" : "5%-"});
}

// A layer window can remain active when the user clicks empty desktop space.
// Mount a transparent, non-focusable dismissal surface only while a menu is open.
void PanelController::prepareDismissLayer(QQuickWindow* surface) {
    if (preview_ || !surface || !window_)
        return;
    using Layer = LayerShellQt::Window;
    surface->setScreen(window_->screen());
    surface->resize(screenGeometry_.size());
    auto* layer = Layer::get(surface);
    layer->setScope("akpt-dismiss");
    layer->setLayer(Layer::LayerOverlay);
    layer->setAnchors(Layer::Anchors{Layer::AnchorTop, Layer::AnchorLeft});
    layer->setMargins({});
    layer->setKeyboardInteractivity(Layer::KeyboardInteractivityNone);
    layer->setActivateOnShow(false);
    layer->setExclusiveZone(-1);
    surface->show();
}

// Keyboard shortcuts have no pointer serial for an xdg_popup grab.
// Use a bounded, non-reserving layer on the panel output.
void PanelController::releaseFlyoutInput(QQuickWindow* flyout) {
    if (!flyout || preview_)
        return;
    // A null mask means full input in Qt. Keep the region outside the surface
    // until the next presentation restores the launcher or standard mask.
    flyout->setMask(QRegion(-2, -2, 1, 1));
    using Layer = LayerShellQt::Window;
    Layer::get(flyout)->setKeyboardInteractivity(Layer::KeyboardInteractivityNone);
}

void PanelController::showFlyout(QQuickWindow* flyout, QPointF anchor, int width, int height) {
    if (!flyout || !window_)
        return;
    using Layer = LayerShellQt::Window;
    const auto edge = panel_.value("edge").toString();
    const bool vertical = edge == "left" || edge == "right";
    const auto alignment = panel_.value("alignment").toString();
    const auto available = screenGeometry_.size();
    const int slack =
        vertical ? available.height() - window_->height() : available.width() - window_->width();
    const bool centered = panel_.value("lengthMode") == "fill" || alignment == "center";
    const int offset = centered ? slack / 2 : alignment == "end" ? slack : 0;
    const int gap = (docked_ ? 0 : panel_.value("floatingMargin").toInt()) + panel_.value("height").toInt() + 6;
    const int w =
        std::min(std::clamp(width, 1, 960), std::max(1, available.width() - (vertical ? gap : 0) - 12));
    const bool banner = flyout->objectName() == "akpt-banner";
    const bool drawer = flyout->objectName() == "akpt-notifications";
    const int h = drawer ? std::max(1, available.height() - (vertical ? 0 : gap) - 16) :
        std::min(std::clamp(height, 1, 1000), std::max(1, available.height() - (vertical ? 0 : gap) - 12));
    int x = vertical ? (edge == "left" ? gap : available.width() - gap - w)
                           : std::clamp(offset + qRound(anchor.x()), 0, available.width() - w);
    // Keep the primary menu anchored even when the second pane opens near a corner.
    if (flyout->objectName() == "akpt-task-actions") {
        const bool left = vertical ? edge == "right" : offset + qRound(anchor.x()) + 540 > available.width();
        flyout->setProperty("expandLeft", left);
        if (!vertical && left) {
            const int right = std::clamp(offset + qRound(anchor.x()) + 286,
                                         std::min(540, available.width()), available.width());
            x = right - w;
        }
    }
    const int y = !vertical ? (edge == "top" ? gap : available.height() - gap - h)
                            : std::clamp(offset + qRound(anchor.y()), 0, available.height() - h);
    flyout->setScreen(window_->screen());
    flyout->resize(w, h);
    if (flyout->objectName() == "akpt-launcher") {
        // Only the body and the circular profile link accept pointer input.
        const auto body = flyout->property("menuInput").toRectF().toAlignedRect();
        const auto avatar = flyout->property("avatarInput").toRectF().toAlignedRect();
        QRegion input(body);
        if (!avatar.isEmpty())
            input += QRegion(avatar, QRegion::Ellipse);
        flyout->setMask(body == QRect(0, 0, w, h) ? QRegion{} : input);
    } else if (!flyout->mask().isEmpty()) {
        flyout->setMask({});
    }
    if (preview_)
        flyout->setPosition(screenGeometry_.topLeft() + QPoint(x, y));
    else {
        auto* layer = Layer::get(flyout);
        if (layer->metaObject()->indexOfProperty("screen") >= 0)
            layer->setProperty("screen", QVariant::fromValue(window_->screen()));
        layer->setScope(flyout->objectName().isEmpty() ? "akpt-launcher" : flyout->objectName());
        layer->setLayer(Layer::LayerOverlay);
        // Anchor against usable space so other reserved panels on the same edge
        // are included by the compositor. Our own reservation already includes the margin.
        const int inset = panel_.value("visibility") == "always" ? 8 : gap + 2;
        const bool bottom = edge == "bottom", right = edge == "right";
        if (banner) {
            // Read Plasma’s position without activating a desktop service.
            const auto file = QStandardPaths::locate(QStandardPaths::GenericConfigLocation, "plasmanotifyrc");
            QString position;
            if (!file.isEmpty())
                position = QSettings(file, QSettings::IniFormat).value("Notifications/PopupPosition").toString();
            const QStringList positions{"CloseToWidget", "TopLeft", "TopCenter", "TopRight",
                                        "BottomLeft", "BottomCenter", "BottomRight"};
            bool numeric = false;
            const int index = position.toInt(&numeric);
            if (numeric)
                position = positions.value(index);
            if (!positions.contains(position) || position == "CloseToWidget")
                position = edge == "top" ? "TopRight" : edge == "left" ? "BottomLeft" : "BottomRight";
            const bool top = position.startsWith("Top");
            Layer::Anchors anchors{top ? Layer::AnchorTop : Layer::AnchorBottom};
            if (!position.endsWith("Center"))
                anchors |= position.endsWith("Left") ? Layer::AnchorLeft : Layer::AnchorRight;
            layer->setAnchors(anchors);
            layer->setMargins({edge == "left" ? inset : 8, edge == "top" ? inset : 8,
                               right ? inset : 8, bottom ? inset : 8});
            layer->setDesiredSize(QSize(w, h));
        } else if (drawer) {
            // Let KWin resolve the usable height after all reserved panel edges.
            layer->setAnchors(Layer::Anchors{Layer::AnchorTop, Layer::AnchorBottom, Layer::AnchorRight});
            layer->setMargins({0, edge == "top" ? inset : 8, right ? inset : 8, bottom ? inset : 8});
            layer->setDesiredSize(QSize(w, 0));
        } else {
            if (flyout->objectName() == "akpt-notification-popup" || flyout->objectName() == "akpt-task-actions" ||
                flyout->objectName() == "akpt-status")
                layer->setDesiredSize(QSize(w, h));
            layer->setAnchors(Layer::Anchors{bottom ? Layer::AnchorBottom : Layer::AnchorTop,
                                             right ? Layer::AnchorRight : Layer::AnchorLeft});
            layer->setMargins({vertical ? (right ? 0 : inset) : x, vertical ? y : (bottom ? 0 : inset),
                               right ? inset : 0, bottom ? inset : 0});
        }
        layer->setExclusiveZone(0);
        const bool hint = banner || flyout->objectName() == "akpt-hint" || flyout->objectName() == "akpt-windows";
        layer->setActivateOnShow(!hint);
        layer->setKeyboardInteractivity(hint ? Layer::KeyboardInteractivityNone
                                             : Layer::KeyboardInteractivityExclusive);
    }
    flyout->installEventFilter(this);
    flyout->show();
    if (!banner && flyout->objectName() != "akpt-hint" && flyout->objectName() != "akpt-windows")
        flyout->requestActivate();
}
