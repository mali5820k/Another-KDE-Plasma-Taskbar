// SPDX-License-Identifier: MIT
#pragma once
#include <QObject>
#include <QTimer>
#include <QVariantMap>
#include "runtime/ProviderBridge.hpp"

class WidgetProvider final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringList providerIds READ providerIds NOTIFY registryChanged)
    Q_PROPERTY(int revision READ revision NOTIFY changed)
public:
    explicit WidgetProvider(QObject* parent = nullptr);
    QStringList providerIds() const { return QStringList{"", "clock", "system", "battery"} + bridge_.ids(); }
    Q_INVOKABLE QVariantMap fields(const QString& id) const;
    Q_INVOKABLE QStringList actions(const QString& id) const {
        return bridge_.metadata(id).value("actions").toStringList();
    }
    Q_INVOKABLE void reloadProviders() { bridge_.reload(); }
    bool invoke(const QString& id, const QString& action, const QString& argument) {
        return bridge_.invoke(id, action, argument);
    }
    int revision() const { return revision_; }
    Q_INVOKABLE QVariantMap widgetInfo(const QString& p) const { return info(p); }
    Q_INVOKABLE QVariantMap info(const QString& plugin) const;
signals:
    void registryChanged();
    void changed();

private:
    ProviderBridge bridge_;
    QTimer timer_;
    int revision_ = 0;
    QVariantMap systemMonitor_;
    QVariantMap battery_;
    quint64 previousTotal_{0}, previousIdle_{0};
    void refresh();
};
