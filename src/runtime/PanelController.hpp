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
    Q_PROPERTY(QString panelId READ activePanelId CONSTANT)
    Q_PROPERTY(QVariantList tasks READ tasks NOTIFY tasksChanged)
    Q_PROPERTY(QVariantList applications READ applications NOTIFY applicationsChanged)
    Q_PROPERTY(QStringList applicationCategories READ applicationCategories NOTIFY applicationsChanged)
    Q_PROPERTY(QVariantList trayItems READ trayItems NOTIFY trayItemsChanged)
    Q_PROPERTY(bool nativeTasksAvailable READ nativeTasksAvailable NOTIFY tasksChanged)
    Q_PROPERTY(bool concealed READ concealed NOTIFY concealedChanged)
    Q_PROPERTY(int widgetRevision READ widgetRevision NOTIFY widgetRevisionChanged)
public:
    explicit PanelController(QVariantMap panel, QRect screenGeometry, QObject* parent = nullptr);

    TrayMenu* trayMenu() { return &trayMenu_; }
    QVariantMap panel() const;
    QVariantList tasks() const;
    QVariantList applications() const;
    QStringList applicationCategories() const;
    QVariantList trayItems() const;
    bool nativeTasksAvailable() const;
    bool concealed() const;
    int widgetRevision() const;
    Q_INVOKABLE void showFlyout(QQuickWindow* flyout, QPointF anchor);
    void configure(const QVariantMap& panel, const QRect& geometry);
    void restorePins(const QStringList& pins);
    void attachWindow(QQuickWindow* window, LayerShellQt::Window* layerWindow, QSize fullSize, bool preview);

public slots:
    QString activePanelId() const;
    void quit();
    void openMenu() {
        setConcealed(false);
        emit menuRequested();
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
    void secondaryActivateTrayItem(const QString& key, int x, int y);
    void contextTrayItem(const QString& key, int x, int y);
    void scrollTrayItem(const QString& key, int delta, const QString& orientation);
    void setHovered(bool hovered);
    void updateContentExtent(int extent);
    void refreshTrayItems();
    void onTrayItemChanged(const QString& item);
    void onTrayVisualChanged();

signals:
    void menuRequested();
    void panelChanged();
    void pinsEdited(const QStringList& before, const QStringList& after);
    void tasksChanged();
    void applicationsChanged();
    void trayItemsChanged();
    void concealedChanged();
    void widgetRevisionChanged();

private:
    QVariantMap panel_;
    QRect screenGeometry_;
    ApplicationCatalog applications_;
    WidgetProvider widgets_;
    TaskAdapter tasks_;
    TrayMenu trayMenu_;
    QString menuKey_;
    QPoint menuPosition_;
    QVariantList trayItems_;
    QSet<QString> traySubscriptions_;
    QStringList trayOrder_;
    QHash<QString, QVariantMap> trayCache_;
    QTimer trayTimer_;
    bool readingTray_ = false;
    bool trayDirty_ = false;
    int pendingItems_ = 0;
    void readTray();
    void readItem(const QString& key);
    void finishTray();
    void publishTray();
    QPointer<QQuickWindow> window_;
    LayerShellQt::Window* layerWindow_{nullptr};
    QSize fullSize_;
    bool preview_{false};
    bool hovered_{false};
    bool concealed_{false};
    QTimer concealTimer_;
    QTimer dodgeTimer_;
    int widgetRevision_{0};

    void scheduleConceal();
    void setConcealed(bool concealed);
    void evaluateDodge();
    void callTray(const QString& key, const QString& method, int x, int y);
};
