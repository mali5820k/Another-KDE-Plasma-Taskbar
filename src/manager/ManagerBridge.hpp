// SPDX-License-Identifier: MIT
#pragma once
#include "config/LayoutFile.hpp"
#include "manager/PlasmaBanners.hpp"
#include "manager/LauncherShortcut.hpp"
#include <QDeadlineTimer>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVariantList>

class ManagerBridge final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QObject* launcherShortcut READ launcherShortcut CONSTANT)
    Q_PROPERTY(QObject* plasmaBanners READ plasmaBanners CONSTANT)
    Q_PROPERTY(QVariantMap taskCounts READ taskCounts NOTIFY taskCountsChanged)
    Q_PROPERTY(QVariantList panels READ panels NOTIFY changed)
    Q_PROPERTY(QVariantList displays READ displays NOTIFY displaysChanged)
    Q_PROPERTY(QStringList displayNames READ displayNames NOTIFY displaysChanged)
    Q_PROPERTY(QVariantList groups READ groups NOTIFY changed)
    Q_PROPERTY(bool dirty READ dirty NOTIFY changed)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY changed)
    Q_PROPERTY(QString storagePath READ storagePath CONSTANT)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(QStringList themes READ themes NOTIFY changed)
    Q_PROPERTY(QStringList presets READ presets NOTIFY changed)
    Q_PROPERTY(QStringList savedFiles READ savedFiles NOTIFY changed)
    Q_PROPERTY(bool runtimeAvailable READ runtimeAvailable NOTIFY runtimeChanged)
    Q_PROPERTY(QVariantMap panelStates READ panelStates NOTIFY runtimeChanged)
    Q_PROPERTY(bool runtimeActive READ runtimeActive NOTIFY runtimeChanged)
    Q_PROPERTY(QString runtimePanelId READ runtimePanelId NOTIFY runtimeChanged)
    Q_PROPERTY(QStringList savedPanelIds READ savedPanelIds NOTIFY changed)
    Q_PROPERTY(QStringList pendingPanelIds READ pendingPanelIds NOTIFY runtimeChanged)
    Q_PROPERTY(QStringList runtimePanelIds READ runtimePanelIds NOTIFY runtimeChanged)
  public:
    QObject* launcherShortcut() { return &shortcut_; }
    QObject* plasmaBanners() { return &banners_; }
    explicit ManagerBridge(QObject* parent = nullptr);
    QVariantList panels() const;
    QVariantMap taskCounts() const { return counts_; }
    Q_INVOKABLE void observeTaskCounts(const QString& id);
    QStringList displayNames() const;
    QVariantList displays() const;
    QVariantList groups() const;
    bool dirty() const { return state_.layout() != committed_; }
    Q_INVOKABLE QString loginState() const;
    Q_INVOKABLE bool setLoginEnabled(bool enabled);
    Q_INVOKABLE bool artworkAvailable(const QUrl& url) const;
    Q_INVOKABLE void revert();
    Q_INVOKABLE bool setOptions(const QString& panel, const QString& element, const QVariantMap& values);
    Q_INVOKABLE bool setPresentation(const QString& panel, const QString& element, const QVariantMap& root);
    Q_INVOKABLE QString place(const QString& panel, const QString& element, const QString& region,
                              const QString& before, bool duplicate);
    Q_INVOKABLE bool renameRegion(const QString& panel, const QString& region, const QString& name);
    Q_INVOKABLE bool updateRegion(const QString& panel, int index, int end, const QString& alignment,
                                  const QString& background = {});
    bool canUndo() const;
    bool canRedo() const;
    QStringList savedPanelIds() const;
    QString storagePath() const;
    QString status() const;
    QStringList presets() const;
    QStringList themes() const;
    Q_INVOKABLE bool saveTheme(const QString& id, const QString& name);
    Q_INVOKABLE bool importTheme(const QString& id, const QUrl& url);
    Q_INVOKABLE bool exportTheme(const QString& id, const QUrl& url);
    Q_INVOKABLE bool loadTheme(const QString& id, const QString& name);
    Q_INVOKABLE void refreshIcons();
    Q_INVOKABLE bool savePreset(const QString& name);
    Q_INVOKABLE bool restorePreset(const QString& name);
    Q_INVOKABLE bool applyPanel(const QString& id, const QVariantMap& values);
    QStringList savedFiles() const;
    bool runtimeAvailable() const;
    QVariantMap panelStates() const { return phases_; }
    bool runtimeActive() const;
    QString runtimePanelId() const;
    QStringList runtimePanelIds() const;
    QStringList pendingPanelIds() const { return transitions_.keys(); }
    Q_INVOKABLE bool clearSavedFiles();
    Q_INVOKABLE bool saveLayout();
    Q_INVOKABLE bool applyLayout();
    Q_INVOKABLE bool reloadLayout();
    Q_INVOKABLE QString clonePanel(const QString& sourceId, const QString& name, const QString& display,
                                   bool linkComponents = false);
    Q_INVOKABLE bool setPanelDisplay(const QString& id, const QString& display);
    Q_INVOKABLE bool addPanel(const QString& name, const QString& sourceId = {});
    Q_INVOKABLE bool renamePanel(const QString& id, const QString& name);
    Q_INVOKABLE bool removePanel(const QString& id);
    Q_INVOKABLE bool launchPanel(const QString& id);
    Q_INVOKABLE bool stopPanel(const QString& id);
    Q_INVOKABLE int stopAllPanels();
    Q_INVOKABLE bool panelRunning(const QString& id) const;
    Q_INVOKABLE void refreshRuntimeState();
    Q_INVOKABLE bool setGeometry(const QString& id, const QString& edge, int height);
    Q_INVOKABLE bool setPanelBehavior(const QString& id, const QString& lengthMode, int lengthValue,
                                      const QString& alignment, int floatingMargin,
                                      const QString& visibility);
    Q_INVOKABLE bool setRegionLayout(const QString& id, int leftEndPercent, int rightStartPercent,
                                     const QString& leftAlignment, const QString& centerAlignment,
                                     const QString& rightAlignment);
    Q_INVOKABLE bool addElement(const QString& panelId, const QString& type, const QString& label,
                                const QString& plugin, const QString& regionId, const QString& before = {});
    Q_INVOKABLE QVariantMap syncBranch(const QString& panel, const QString& region, const QString& group,
                                       bool unlink, bool apply);
    Q_INVOKABLE bool assignComponentGroup(const QString& panel, const QString& element, const QString& group,
                                          const QVariantMap& destinations);
    Q_INVOKABLE bool linkComponent(const QString& sourcePanel, const QString& sourceId,
                                   const QString& targetPanel, const QString& targetId);
    Q_INVOKABLE bool unlinkComponent(const QString& panel, const QString& id);
    Q_INVOKABLE QVariantList groupPreview(const QString& id, const QString& sourceId) const;
    Q_INVOKABLE bool copyComponent(const QString& sourcePanel, const QString& sourceId,
                                   const QString& targetPanel, const QString& targetId);
    Q_INVOKABLE bool setElementRegion(const QString& panelId, const QString& elementId,
                                      const QString& regionId);
    Q_INVOKABLE bool removeWidgetReferences(const QString& widgetId);
    Q_INVOKABLE bool removeElement(const QString& panelId, const QString& elementId);
    Q_INVOKABLE bool moveElement(const QString& panelId, const QString& elementId, int delta);
    Q_INVOKABLE bool setLaunchers(const QString& id, const QString& commaSeparated);
    Q_INVOKABLE QString saveGroup(const QString& id, const QString& name, const QStringList& members,
                                  const QStringList& properties);
    Q_INVOKABLE bool addGroup(const QString& name, const QStringList& members);
    Q_INVOKABLE bool renameGroup(const QString& id, const QString& name);
    Q_INVOKABLE bool removeGroup(const QString& id);
    Q_INVOKABLE bool setGroupMembers(const QString& id, const QStringList& members);
    Q_INVOKABLE bool setGroupProperties(const QString& id, const QStringList& properties);
    Q_INVOKABLE bool syncGroup(const QString& id, const QString& sourceId);
    Q_INVOKABLE void clearHistory();
    Q_INVOKABLE bool undo();
    Q_INVOKABLE bool redo();
  signals:
    void taskCountsChanged();
    void displaysChanged();
    void changed();
    void statusChanged();
    void runtimeChanged();
    void panelRemoved(const QString& id);
  private slots:
    void fetchTaskCounts();
    void updatePhases(const QVariantMap& phases);

  private:
    PlasmaBanners banners_;
    LauncherShortcut shortcut_;
    QString countService_;
    quint64 countRequest_{};
    QVariantMap counts_;
    bool transferComponent(const QString&, const QString&, const QString&, const QString&, bool link);
    LayoutFile file_;
    akpt::Layout committed_;
    akpt::PanelState state_;
    unsigned nextPanel_{1};
    unsigned nextGroup_{1};
    bool report(bool result);
    QString status_;
    struct Transition {
        bool starting = false;
        QDeadlineTimer deadline;
        bool removeAfterStop = false;
    };
    QHash<QString, Transition> transitions_;
    QTimer transitionCheck_;
    QVariantMap phases_;
    QStringList queuedStarts_;
    void startSupervised(const QString& id);
    void sendStarts();
    void fetchPhases();
    void activationFailed(const QString& reason);
    bool requestStop(const QString& id, bool removeAfterStop);
    void awaitRuntime(const QString& id, bool starting, bool removeAfterStop = false);
    QStringList runtimePanelIds_;
    bool previousAvailability_ = false;
    void setStatus(const QString& message);
    void updateCounters();
    QString panelExecutable() const;
};
