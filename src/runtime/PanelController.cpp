// SPDX-License-Identifier: MIT
#include "runtime/PanelController.hpp"
#include "runtime/StatusNotifierIcon.hpp"

#include <LayerShellQt/Window>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusPendingReply>
#include <QDBusPendingCallWatcher>
#include <QDBusMessage>

#include <QDBusVariant>
#include <QQuickWindow>
#include <QScreen>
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
      widgets_(this), tasks_(panel_.value("launchers").toStringList(), screenGeometry_, &applications_, this) {
    concealTimer_.setSingleShot(true);
    concealTimer_.setInterval(750);
    connect(&concealTimer_, &QTimer::timeout, this, [this] {
        if (!hovered_)
            setConcealed(true);
    });
    dodgeTimer_.setSingleShot(true);
    dodgeTimer_.setInterval(80);
    connect(&dodgeTimer_, &QTimer::timeout, this, &PanelController::evaluateDodge);
    connect(&tasks_, &TaskAdapter::tasksChanged, this, [this] {
        emit tasksChanged();
        dodgeTimer_.start();
    });
    connect(&tasks_, &TaskAdapter::launchersChanged, this, [this] {
        const auto before = panel_.value("launchers").toStringList();
        panel_["launchers"] = tasks_.launcherIds();
        emit pinsEdited(before, tasks_.launcherIds());
        emit panelChanged();
    });
    connect(&applications_, &ApplicationCatalog::applicationsChanged, this, &PanelController::applicationsChanged);
    connect(&widgets_, &WidgetProvider::changed, this, [this] {
        ++widgetRevision_;
        emit widgetRevisionChanged();
    });

    auto bus = QDBusConnection::sessionBus();
    bus.connect("org.kde.StatusNotifierWatcher", "/StatusNotifierWatcher", "org.kde.StatusNotifierWatcher",
                "StatusNotifierItemRegistered", this, SLOT(onTrayItemChanged(QString)));
    bus.connect("org.kde.StatusNotifierWatcher", "/StatusNotifierWatcher", "org.kde.StatusNotifierWatcher",
                "StatusNotifierItemUnregistered", this, SLOT(onTrayItemChanged(QString)));
    connect(&trayMenu_, &TrayMenu::failed, this,
            [this] { callTray(menuKey_, "ContextMenu", menuPosition_.x(), menuPosition_.y()); });
    trayTimer_.setSingleShot(true);
    trayTimer_.setInterval(30);
    connect(&trayTimer_, &QTimer::timeout, this, &PanelController::readTray);
    refreshTrayItems();
}

QVariantMap PanelController::panel() const {
    return panel_;
}
QVariantList PanelController::tasks() const {
    return tasks_.tasks();
}
QVariantList PanelController::applications() const {
    return applications_.applications();
}
QStringList PanelController::applicationCategories() const {
    return applications_.categories();
}
QVariantList PanelController::trayItems() const {
    return trayItems_;
}
bool PanelController::nativeTasksAvailable() const {
    return tasks_.nativeTasksAvailable();
}
bool PanelController::concealed() const {
    return concealed_;
}
int PanelController::widgetRevision() const {
    return widgetRevision_;
}
QString PanelController::activePanelId() const {
    return panel_.value("id").toString();
}
void PanelController::quit() {
    QCoreApplication::quit();
}
void PanelController::activateTask(int row) {
    tasks_.activate(row);
}
void PanelController::newTaskInstance(int row) {
    tasks_.newInstance(row);
}
void PanelController::closeTask(int row) {
    tasks_.close(row);
}
void PanelController::toggleTaskMinimized(int row) {
    tasks_.toggleMinimized(row);
}
void PanelController::toggleTaskPinned(int row) {
    tasks_.togglePinned(row);
}
QStringList PanelController::launcherIds() const {
    return tasks_.launcherIds();
}
bool PanelController::launchApplication(const QString& desktopId) {
    return applications_.launch(desktopId);
}
bool PanelController::launchApplicationAction(const QString& desktopId, const QString& actionId) {
    return applications_.launchAction(desktopId, actionId);
}
void PanelController::pinApplication(const QString& desktopId) {
    tasks_.pinApplication(desktopId);
}
QVariantMap PanelController::widgetInfo(const QString& plugin) const {
    return widgets_.info(plugin);
}

void PanelController::restorePins(const QStringList& pins) {
    panel_["launchers"] = pins;
    tasks_.configure(pins, screenGeometry_);
}

void PanelController::configure(const QVariantMap& panel, const QRect& geometry) {
    concealTimer_.stop();
    dodgeTimer_.stop();
    setConcealed(false);
    screenGeometry_ = geometry;
    panel_ = panel;
    tasks_.configure(panel_.value("launchers").toStringList(), geometry);
    emit panelChanged();
}

void PanelController::attachWindow(QQuickWindow* window, LayerShellQt::Window* layerWindow, QSize fullSize,
                                   bool preview) {
    window_ = window;
    layerWindow_ = layerWindow;
    fullSize_ = fullSize;
    preview_ = preview;
    const auto visibility = panel_.value("visibility").toString();
    if (visibility == "autohide") {
        concealTimer_.setInterval(1200);
        concealTimer_.start();
    } else if (visibility == "dodge-windows")
        dodgeTimer_.start();
}

void PanelController::setHovered(bool hovered) {
    hovered_ = hovered;
    if (hovered) {
        concealTimer_.stop();
        setConcealed(false);
    } else
        scheduleConceal();
}

void PanelController::scheduleConceal() {
    const auto visibility = panel_.value("visibility").toString();
    if (visibility == "autohide") {
        concealTimer_.setInterval(650);
        concealTimer_.start();
    } else if (visibility == "dodge-windows")
        dodgeTimer_.start();
}

void PanelController::setConcealed(bool concealed) {
    if (preview_ || !window_ || concealed_ == concealed)
        return;
    concealed_ = concealed;
    const bool vertical = panel_.value("edge").toString() == "left" || panel_.value("edge").toString() == "right";
    const int revealStrip = 3;
    window_->resize(vertical ? QSize(concealed ? revealStrip : fullSize_.width(), fullSize_.height())
                             : QSize(fullSize_.width(), concealed ? revealStrip : fullSize_.height()));
    emit concealedChanged();
}

void PanelController::evaluateDodge() {
    if (panel_.value("visibility").toString() != "dodge-windows" || hovered_)
        return;
    const int depth = panel_.value("height").toInt() + panel_.value("floatingMargin").toInt();
    setConcealed(tasks_.hasWindowAtEdge(panel_.value("edge").toString(), screenGeometry_, depth));
}

void PanelController::updateContentExtent(int extent) {
    if (panel_.value("lengthMode").toString() != "fit" || !window_ || extent <= 0)
        return;
    const bool vertical = panel_.value("edge").toString() == "left" || panel_.value("edge").toString() == "right";
    const int available = vertical ? screenGeometry_.height() : screenGeometry_.width();
    const int resolved = std::clamp(extent, std::min(64, available), available);
    if (vertical)
        fullSize_.setHeight(resolved);
    else
        fullSize_.setWidth(resolved);
    if (!concealed_)
        window_->resize(fullSize_);
}

void PanelController::onTrayItemChanged(const QString&) {
    refreshTrayItems();
}
void PanelController::onTrayVisualChanged() {
    refreshTrayItems();
}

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
    auto query = QDBusMessage::createMethodCall(a.service, a.path, "org.freedesktop.DBus.Properties", "GetAll");
    query.setAutoStartService(false);
    query << "org.kde.StatusNotifierItem";
    auto* watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(query, 1000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, key](auto* done) {
        QDBusPendingReply<QVariantMap> reply = *done;
        done->deleteLater();
        const auto values = reply.isError() ? QVariantMap{} : reply.value();
        const bool attention = values.value("Status") == "NeedsAttention";
        if (values.isEmpty() || values.value("Status") == "Passive") {
            trayCache_.remove(key);
        } else {
            auto icon = values.value("IconName").toString();
            if (attention && !values.value("AttentionIconName").toString().isEmpty())
                icon = values.value("AttentionIconName").toString();
            const auto height = panel_.value("height").toInt();
            auto source =
                attention ? statusNotifierPixmapDataUrl(values.value("AttentionIconPixmap"), height) : QString{};
            if (source.isEmpty() && (!attention || icon.isEmpty()))
                source = statusNotifierPixmapDataUrl(values.value("IconPixmap"), height);
            auto title = values.value("Title").toString();
            if (title.isEmpty())
                title = values.value("Id").toString();
            trayCache_[key] = {{"key", key},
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
    });
}

void PanelController::publishTray() {
    QVariantList next;
    for (const auto& key : std::as_const(trayOrder_))
        if (trayCache_.contains(key))
            next.append(trayCache_.value(key));
    if (next != trayItems_) {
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

void PanelController::activateTrayItem(const QString& key, int x, int y) {
    callTray(key, "Activate", x, y);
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
    trayMenu_.open(trayAddress(key).service, path);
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

// A compositor shortcut has no pointer serial for an xdg_popup grab.
// Give the menu its own bounded, non-reserving layer on the panel output.
void PanelController::showFlyout(QQuickWindow* flyout, QPointF anchor) {
    if (!flyout || !window_)
        return;
    using Layer = LayerShellQt::Window;
    const auto edge = panel_.value("edge").toString();
    const bool vertical = edge == "left" || edge == "right";
    const auto alignment = panel_.value("alignment").toString();
    const auto available = screenGeometry_.size();
    const int slack = vertical ? available.height() - fullSize_.height() : available.width() - fullSize_.width();
    const int offset = alignment == "end" ? slack : alignment == "center" ? slack / 2 : 0;
    const int gap = panel_.value("floatingMargin").toInt() + panel_.value("height").toInt() + 6;
    const int w = std::min(520, std::max(1, available.width() - (vertical ? gap : 0) - 12));
    const int h = std::min(560, std::max(1, available.height() - (vertical ? 0 : gap) - 12));
    const int x = vertical ? (edge == "left" ? gap : available.width() - gap - w)
                           : std::clamp(offset + qRound(anchor.x()), 0, available.width() - w);
    const int y = !vertical ? (edge == "top" ? gap : available.height() - gap - h)
                            : std::clamp(offset + qRound(anchor.y()), 0, available.height() - h);
    flyout->setScreen(window_->screen());
    flyout->resize(w, h);
    if (preview_)
        flyout->setPosition(screenGeometry_.topLeft() + QPoint(x, y));
    else {
        auto* layer = Layer::get(flyout);
        if (layer->metaObject()->indexOfProperty("screen") >= 0)
            layer->setProperty("screen", QVariant::fromValue(window_->screen()));
        layer->setScope("akpt-launcher");
        layer->setLayer(Layer::LayerOverlay);
        layer->setAnchors(Layer::Anchors{Layer::AnchorTop, Layer::AnchorLeft});
        layer->setMargins({x, y, 0, 0});
        layer->setExclusiveZone(-1);
        layer->setKeyboardInteractivity(Layer::KeyboardInteractivityOnDemand);
    }
    flyout->show();
    flyout->requestActivate();
}
