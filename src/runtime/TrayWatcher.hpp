// SPDX-License-Identifier: MIT
#pragma once
#include <QDBusContext>
#include <QDBusServiceWatcher>
#include <QObject>
#include <QStringList>
// Optional standard watcher only when no existing owner exists. Never replaces it.
class TrayWatcher final : public QObject, protected QDBusContext {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.StatusNotifierWatcher")
    Q_PROPERTY(QStringList RegisteredStatusNotifierItems READ items NOTIFY itemsChanged)
    Q_PROPERTY(bool IsStatusNotifierHostRegistered READ hostRegistered NOTIFY StatusNotifierHostRegistered)
    Q_PROPERTY(int ProtocolVersion READ version CONSTANT)
  public:
    explicit TrayWatcher(QObject* parent = nullptr);
    bool start();
    QStringList items() const { return items_; }
    bool hostRegistered() const { return true; }
    int version() const { return 0; }
  public slots:
    void RegisterStatusNotifierItem(const QString& service);
    void RegisterStatusNotifierHost(const QString&);
  signals:
    void StatusNotifierItemRegistered(const QString&);
    void StatusNotifierItemUnregistered(const QString&);
    void StatusNotifierHostRegistered();
    void itemsChanged();

  private:
    QStringList items_;
    QDBusServiceWatcher watcher_;
};
