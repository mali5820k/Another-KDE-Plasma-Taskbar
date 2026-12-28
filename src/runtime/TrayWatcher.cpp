// SPDX-License-Identifier: MIT
#include "runtime/TrayWatcher.hpp"
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
TrayWatcher::TrayWatcher(QObject* p):QObject(p),watcher_(QString(),QDBusConnection::sessionBus(),QDBusServiceWatcher::WatchForUnregistration,this){
    connect(&watcher_,&QDBusServiceWatcher::serviceUnregistered,this,[this](const QString& service){for(const auto& item:QStringList(items_))if(item.startsWith(service+"/")){items_.removeAll(item);emit StatusNotifierItemUnregistered(item);emit itemsChanged();}watcher_.removeWatchedService(service);});
}
bool TrayWatcher::start(){auto bus=QDBusConnection::sessionBus();if(!bus.isConnected()||!bus.registerObject("/StatusNotifierWatcher",this,QDBusConnection::ExportAllSlots|QDBusConnection::ExportAllSignals|QDBusConnection::ExportAllProperties))return false;if(!bus.registerService("org.kde.StatusNotifierWatcher")){bus.unregisterObject("/StatusNotifierWatcher");return false;}return true;}
void TrayWatcher::RegisterStatusNotifierItem(const QString& value){if(!calledFromDBus())return;const auto caller=message().service();QString service=value.startsWith('/')?caller:value;QString path=value.startsWith('/')?value:"/StatusNotifierItem";auto bus=QDBusConnection::sessionBus();if(service!=caller){auto owner=bus.interface()->serviceOwner(service);if(!owner.isValid()||owner.value()!=caller)return;}const auto item=service+path;if(items_.contains(item))return;items_.append(item);watcher_.addWatchedService(service);emit StatusNotifierItemRegistered(item);emit itemsChanged();}
void TrayWatcher::RegisterStatusNotifierHost(const QString&){emit StatusNotifierHostRegistered();}
