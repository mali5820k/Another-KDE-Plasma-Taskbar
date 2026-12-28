#pragma once
#include "config/LayoutFile.hpp"
#include <QObject>
#include <QVariantList>
#include <QStringList>

class ManagerBridge final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList panels READ panels NOTIFY changed)
    Q_PROPERTY(QStringList displayNames READ displayNames NOTIFY displaysChanged)
    Q_PROPERTY(QVariantList groups READ groups NOTIFY changed)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY changed)
    Q_PROPERTY(QString storagePath READ storagePath CONSTANT)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(QStringList presets READ presets NOTIFY changed)
    Q_PROPERTY(QStringList savedFiles READ savedFiles NOTIFY changed)
    Q_PROPERTY(bool runtimeAvailable READ runtimeAvailable NOTIFY runtimeChanged)
    Q_PROPERTY(bool runtimeActive READ runtimeActive NOTIFY runtimeChanged)
    Q_PROPERTY(QString runtimePanelId READ runtimePanelId NOTIFY runtimeChanged)
    Q_PROPERTY(QStringList runtimePanelIds READ runtimePanelIds NOTIFY runtimeChanged)
public:
    explicit ManagerBridge(QObject* parent=nullptr);
    QVariantList panels() const;
    QStringList displayNames() const;
    QVariantList groups() const;
    bool canUndo() const;
    bool canRedo() const;
    QString storagePath() const;
    QString status() const;
    QStringList presets() const;
    Q_INVOKABLE bool savePreset(const QString& name);
    Q_INVOKABLE bool restorePreset(const QString& name);
    Q_INVOKABLE bool applyPanel(const QString& id,const QVariantMap& values);
    QStringList savedFiles() const;
    bool runtimeAvailable() const;
    bool runtimeActive() const;
    QString runtimePanelId() const;
    QStringList runtimePanelIds() const;
    Q_INVOKABLE bool clearSavedFiles();
    Q_INVOKABLE bool saveLayout();
    Q_INVOKABLE bool reloadLayout();
    Q_INVOKABLE QString clonePanel(const QString& sourceId, const QString& name, const QString& display);
    Q_INVOKABLE bool setPanelDisplay(const QString& id, const QString& display);
    Q_INVOKABLE bool addPanel(const QString& name);
    Q_INVOKABLE bool renamePanel(const QString& id, const QString& name);
    Q_INVOKABLE bool removePanel(const QString& id);
    Q_INVOKABLE bool launchPanel(const QString& id);
    Q_INVOKABLE bool stopPanel(const QString& id);
    Q_INVOKABLE int stopAllPanels();
    Q_INVOKABLE bool panelRunning(const QString& id) const;
    Q_INVOKABLE void refreshRuntimeState();
    Q_INVOKABLE bool setGeometry(const QString& id, const QString& edge, int height);
    Q_INVOKABLE bool setPanelBehavior(const QString& id, const QString& lengthMode, int lengthValue,
                                      const QString& alignment, int floatingMargin, const QString& visibility);
    Q_INVOKABLE bool setRegionLayout(const QString& id, int leftEndPercent, int rightStartPercent,
                                     const QString& leftAlignment, const QString& centerAlignment,
                                     const QString& rightAlignment);
    Q_INVOKABLE bool addElement(const QString& panelId, const QString& type, const QString& label,
                                const QString& plugin, const QString& regionId);
    Q_INVOKABLE bool setElementRegion(const QString& panelId, const QString& elementId, const QString& regionId);
    Q_INVOKABLE bool removeElement(const QString& panelId, const QString& elementId);
    Q_INVOKABLE bool moveElement(const QString& panelId, const QString& elementId, int delta);
    Q_INVOKABLE bool setLaunchers(const QString& id, const QString& commaSeparated);
    Q_INVOKABLE bool addGroup(const QString& name, const QStringList& members);
    Q_INVOKABLE bool renameGroup(const QString& id, const QString& name);
    Q_INVOKABLE bool removeGroup(const QString& id);
    Q_INVOKABLE bool setGroupMembers(const QString& id, const QStringList& members);
    Q_INVOKABLE bool setGroupProperties(const QString& id, const QStringList& properties);
    Q_INVOKABLE bool syncGroup(const QString& id, const QString& sourceId);
    Q_INVOKABLE bool undo();
    Q_INVOKABLE bool redo();
signals:
    void displaysChanged();
    void changed();
    void statusChanged();
    void runtimeChanged();
private:
    LayoutFile file_;
    akpt::Layout committed_;
    akpt::PanelState state_;
    unsigned nextPanel_{1};
    unsigned nextGroup_{1};
    bool report(bool result);
    QString status_;
    QStringList runtimePanelIds_;
    bool previousAvailability_=false;
    void setStatus(const QString& message);
    void updateCounters();
    QString panelExecutable() const;
};
