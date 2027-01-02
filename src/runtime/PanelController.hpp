// SPDX-License-Identifier: MIT
#pragma once

#include <QObject>
#include <QPointer>
#include <QRect>
#include <QSet>
#include <QSize>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include "runtime/ApplicationCatalog.hpp"
#include "runtime/TaskAdapter.hpp"
#include "runtime/TrayMenu.hpp"
#include "runtime/WidgetProvider.hpp"

class QQuickWindow;
namespace LayerShellQt {
class Window;
}

class PanelController final : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.akpt.PanelRuntime")
    Q_PROPERTY(TrayMenu* trayMenu READ trayMenu CONSTANT)
    Q_PROPERTY(QVariantMap panel READ panel NOTIFY panelChanged)
    Q_PROPERTY(QVariantMap structure READ structure NOTIFY structureChanged)
    Q_PROPERTY(QString panelId READ activePanelId CONSTANT)
    Q_PROPERTY(QVariantList tasks READ tasks NOTIFY tasksChanged)
    Q_PROPERTY(QVariantList applications READ applications NOTIFY applicationsChanged)
    Q_PROPERTY(QStringList applicationCategories READ applicationCategories NOTIFY applicationsChanged)
    Q_PROPERTY(QVariantList passiveItems READ passiveItems NOTIFY trayItemsChanged)
    Q_PROPERTY(QVariantList trayItems READ trayItems NOTIFY trayItemsChanged)
    Q_PROPERTY(bool nativeTasksAvailable READ nativeTasksAvailable NOTIFY tasksChanged)
    Q_PROPERTY(QString networkIcon READ networkIcon NOTIFY networkChanged)
    Q_PROPERTY(bool showingDesktop READ showingDesktop NOTIFY desktopChanged)
    Q_PROPERTY(bool docked READ docked NOTIFY dockedChanged)
    Q_PROPERTY(bool concealed READ concealed NOTIFY concealedChanged)
    Q_PROPERTY(int widgetRevision READ widgetRevision NOTIFY widgetRevisionChanged)
  public:
    explicit PanelController(QVariantMap panel, QRect screenGeometry, QObject* parent = nullptr);

    WidgetProvider& widgetProvider() { return widgets_; }
    TrayMenu* trayMenu() { return &trayMenu_; }
    QVariantMap panel() const;
    QVariantMap structure() const;
    QVariantList tasks() const;
    QVariantList applications() const;
    QStringList applicationCategories() const;
    QVariantList passiveItems() const { return passiveItems_; }
    QVariantList trayItems() const;
    bool nativeTasksAvailable() const;
    bool docked() const { return docked_; }
    bool concealed() const;
    int widgetRevision() const;
    QString networkIcon() const;
    bool showingDesktop() const { return tasks_.showingDesktop(); }
    Q_INVOKABLE void moveTask(const QString& source, const QString& destination) {
        if (!preview_)
            tasks_.moveTask(source, destination);
    }
    Q_INVOKABLE void stopPreviews() { tasks_.stopPreviews(); }
    Q_INVOKABLE QObject* previewRenderer(QObject* host);
    Q_INVOKABLE void previewWindowItem(int row, QObject* item) {
        if (!preview_)
            tasks_.preview(row, item);
    }
    Q_INVOKABLE void openStudio(const QString& menuId);
    Q_INVOKABLE QVariantMap windowShortcut(int row) const {
        return preview_ ? QVariantMap{} : tasks_.windowShortcut(row);
    }
    Q_INVOKABLE QString pinWindow(int row, const QVariantMap& reviewed);
    Q_INVOKABLE void editShortcut(const QString& id);
    Q_INVOKABLE void addShortcut(const QString& identity, uint bundlePid = 0);
    Q_INVOKABLE void updateInputRegion();
    Q_INVOKABLE void releaseFlyoutInput(QQuickWindow* flyout);
    Q_INVOKABLE void prepareDismissLayer(QQuickWindow* surface);
    Q_INVOKABLE void windowAction(int row, const QString& action) {
        if (!preview_)
            tasks_.windowAction(row, action);
    }
    Q_INVOKABLE QString initials(const QString& name) const { return WidgetProvider::initials(name); }
    Q_INVOKABLE void showFlyout(QQuickWindow* flyout, QPointF anchor, int width = 520, int height = 560);
    Q_INVOKABLE void requestBackgroundQuit(const QString& key);
    Q_INVOKABLE bool openSettings(const QString& key);
    Q_INVOKABLE void changeVolume(int step);
    bool launchForSequence(const QString& id, std::function<void(bool)> done) {
        return applications_.launchWithCompletion(id, {}, std::move(done));
    }
    void configure(const QVariantMap& panel, const QRect& geometry);
    void updatePins(const QStringList& pins);
    void attachWindow(QQuickWindow* window, LayerShellQt::Window* layerWindow, QSize fullSize, bool preview);

    QRect taskScreen() const { return panel_.value("allDisplayTasks").toBool() ? QRect{} : screenGeometry_; }
    bool sharesOrder() const { return !preview_ && (panel_.value("mirrorDisplays").toBool() || panel_.value("syncTaskOrder", true).toBool()); }
  public slots:
    QVariantMap windowCounts() const;
    QStringList sharedTaskOrder() const { return sharesOrder() ? tasks_.sharedOrder() : QStringList{}; }
    void adoptTaskOrder(const QStringList& order) {
        if (sharesOrder() && !order.isEmpty())
            tasks_.adoptOrder(order);
    }
    QString activePanelId() const;
    void refreshIcons();
    void quit();
    void openMenu() {
        setConcealed(false);
        emit menuRequested();
    }
    void toggleDesktop() {
        if (!preview_)
            tasks_.toggleDesktop();
    }
    void activateTask(int row);
    void newTaskInstance(int row);
    void closeTask(int row);
    void toggleTaskMinimized(int row);
    void toggleTaskPinned(int row);
    QStringList launcherIds() const;
    bool launchApplication(const QString& desktopId);
    bool launchApplicationAction(const QString& desktopId, const QString& actionId);
    void pinApplication(const QString& desktopId);
    QVariantMap widgetInfo(const QString& plugin) const;
    bool invokeProvider(const QString& id, const QString& action, const QString& argument) {
        return widgets_.invoke(id, action, argument);
    }
    void activateTrayItem(const QString& key, int x, int y);
    void selectTrayAction(int index);
    void showTrayWindow(const QString& key, int x, int y);
    void secondaryActivateTrayItem(const QString& key, int x, int y);
    void contextTrayItem(const QString& key, int x, int y);
    void scrollTrayItem(const QString& key, int delta, const QString& orientation);
    void setHovered(bool hovered);
    void setMenuVisible(bool visible);
    void updateContentExtent(int extent);
    void refreshTrayItems();
    void onTrayItemChanged(const QString& item);
    void onTrayVisualChanged();

  signals:
    void taskOrderMoved(const QStringList& order);
    void iconThemeChanged();
    void networkChanged();
    void desktopChanged();
    void menuRequested();
    void panelChanged();
    void structureChanged();
    void pinsEdited(const QStringList& before, const QStringList& after);
    Q_SCRIPTABLE void tasksChanged();
    void applicationsChanged();
    void trayItemsChanged();
    void backgroundQuitResult(const QString& error);
    void dockedChanged();
    void concealedChanged();
    void widgetRevisionChanged();

  private:
    void requestStudio(bool pin, const QString& identity, uint pid, const QString& menu);
    bool eventFilter(QObject*, QEvent*) override;
    QVariantMap panel_;
    QRect screenGeometry_;
    ApplicationCatalog applications_;
    WidgetProvider widgets_;
    TaskAdapter tasks_;
    TrayMenu trayMenu_;
    QString menuKey_;
    QPoint menuPosition_;
    QVariantList trayItems_, passiveItems_;
    QSet<QString> traySubscriptions_;
    QStringList trayOrder_;
    QHash<QString, QVariantMap> trayCache_;
    QTimer trayTimer_;
    bool readingTray_ = false;
    bool trayDirty_ = false;
    int pendingItems_ = 0;
    void readTray();
    void watchBackgroundApps();
    void beginTrayQuit(const QString& owner);
    QHash<QString, QString> traySenders_, closingTrayOwners_;
    Q_SLOT void refreshBackgroundApps();
    quint64 backgroundRevision_ = 0;
    class BackgroundQuit;
    QMap<QString, QString> pendingQuits_;
    QMap<QString, QString> closingInstances_;
    QMap<QString, QVariantMap> backgroundApps_;
    void readItem(const QString& key);
    void acceptItem(const QString& key, const QVariantMap& values, const QString& owner);
    QHash<QString, QPair<QString, QString>> trayOwners_;
    void finishTray();
    void publishTray();
    QPointer<QObject> renderer_;
    QPointer<QQuickWindow> window_;
    LayerShellQt::Window* layerWindow_{nullptr};
    QSize fullSize_;
    bool preview_{false};
    bool hovered_{false};
    bool menuVisible_{false};
    bool docked_{false};
    bool concealed_{false};
    QTimer revealTimer_, concealTimer_;
    QTimer dodgeTimer_;
    int widgetRevision_{0};

    void scheduleConceal();
    void setConcealed(bool concealed);
    void updateDocking(bool configuring = false);
    void evaluateDodge();
    bool openTrayApplication(const QVariantMap& item);
    void callTray(const QString& key, const QString& method, int x, int y);
};
