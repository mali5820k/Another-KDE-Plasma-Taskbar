// SPDX-License-Identifier: MIT
#pragma once
#include "runtime/ProviderBridge.hpp"
#include <QObject>
#include <QTimer>
#include <QVariantMap>

class WidgetProvider final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList extensions READ extensions NOTIFY extensionsChanged)
    Q_PROPERTY(QStringList providerIds READ providerIds NOTIFY registryChanged)
    Q_PROPERTY(int revision READ revision NOTIFY changed)
  public:
    explicit WidgetProvider(QObject* parent = nullptr);
    QStringList providerIds() const { return QStringList{"", "clock", "account", "system", "battery"} + bridge_.ids(); }
    Q_INVOKABLE static QString initials(const QString& name);
    Q_INVOKABLE QString providerName(const QString& id) const {
        return bridge_.metadata(id).value("name", id).toString();
    }
    Q_INVOKABLE QString fieldDescription(const QString& id, const QString& key) const;
    Q_INVOKABLE QStringList compatibleFields(const QString& id, const QString& type) const;
    Q_INVOKABLE QVariantMap fields(const QString& id) const;
    Q_INVOKABLE QString argumentType(const QString& id, const QString& action) const {
        return bridge_.metadata(id).value("argumentTypes").toMap().value(action, "string").toString();
    }
    Q_INVOKABLE QStringList actions(const QString& id) const {
        return bridge_.metadata(id).value("actions").toStringList();
    }
    QVariantList extensions() const { return bridge_.extensions(); }
    Q_INVOKABLE bool enableProvider(const QString& id, bool enabled) {
        return bridge_.setEnabled(id, enabled);
    }
    Q_INVOKABLE void reloadProviders() { bridge_.reload(); }
    bool invoke(const QString& id, const QString& action, const QString& argument,
                std::function<void(bool)> completion = {}) {
        return bridge_.invoke(id, action, argument, std::move(completion));
    }
    int revision() const { return revision_; }
    Q_INVOKABLE QVariantMap widgetInfo(const QString& p) const { return info(p); }
    Q_INVOKABLE QVariantMap info(const QString& plugin) const;
  signals:
    void providerInvalidated(const QString& id);
    void registryChanged();
    void extensionsChanged();
    void changed();

  private slots:
    void refreshPower();

  private:
    QVariantMap power_;
    ProviderBridge bridge_;
    QTimer timer_;
    int revision_ = 0;
    QVariantMap systemMonitor_;
    QVariantMap battery_;
    quint64 previousTotal_{0}, previousIdle_{0};
    void refresh();
};
