// SPDX-License-Identifier: MIT
#include "runtime/ApplicationCatalog.hpp"

#include <QDirIterator>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QFileInfo>
#include <QFile>
#include <QHash>
#include <QLocale>
#include <QProcess>
#include <QSettings>
#include <QSet>
#include <QStandardPaths>
#include <algorithm>

namespace {
QString localizedValue(QSettings& desktop,const QString& key) {
    for(const auto& language:QLocale::system().uiLanguages()) {
        QString normalized=language;
        normalized.replace('-','_');
        const auto value=desktop.value(QString("%1[%2]").arg(key,normalized)).toString();
        if(!value.isEmpty())return value;
        const auto base=normalized.section('_',0,0);
        const auto baseValue=desktop.value(QString("%1[%2]").arg(key,base)).toString();
        if(!baseValue.isEmpty())return baseValue;
    }
    return desktop.value(key).toString();
}

QStringList expandExec(const QString& command,const QString& name,const QString& icon,const QString& desktopPath) {
    auto words=QProcess::splitCommand(command);
    QStringList result;
    for(auto word:words) {
        if(word=="%f"||word=="%F"||word=="%u"||word=="%U"||word=="%d"||word=="%D"||word=="%n"||word=="%N"||word=="%v"||word=="%m")continue;
        if(word=="%i") {if(!icon.isEmpty())result.append({"--icon",icon});continue;}
        word.replace("%c",name);
        word.replace("%k",desktopPath);
        word.replace("%%","%");
        word.remove("%f");word.remove("%F");word.remove("%u");word.remove("%U");
        if(!word.isEmpty())result.push_back(word);
    }
    return result;
}

QStringList desktopNames() {
    auto names=QString::fromLocal8Bit(qgetenv("XDG_CURRENT_DESKTOP")).split(':',Qt::SkipEmptyParts);
    if(names.isEmpty())names.push_back("KDE");
    return names;
}

bool intersectsDesktop(const QStringList& values,const QStringList& desktops) {
    for(const auto& value:values)for(const auto& desktop:desktops)
        if(value.compare(desktop,Qt::CaseInsensitive)==0)return true;
    return false;
}

QString rawDesktopValue(const QString& path,const QString& group,const QString& key) {
    QFile file(path); if(!file.open(QIODevice::ReadOnly))return {};
    QString current;
    while(!file.atEnd()) {
        auto line=QString::fromUtf8(file.readLine()).trimmed();
        if(line.startsWith('[')&&line.endsWith(']')){current=line.mid(1,line.size()-2);continue;}
        if(current!=group||line.startsWith('#'))continue;
        const auto equals=line.indexOf('=');
        if(equals>0&&line.left(equals).trimmed()==key)return line.mid(equals+1).trimmed();
    }
    return {};
}

QString rawLocalizedDesktopValue(const QString& path,const QString& group,const QString& key) {
    for(auto language:QLocale::system().uiLanguages()) {
        language.replace('-','_');
        auto value=rawDesktopValue(path,group,QString("%1[%2]").arg(key,language));
        if(!value.isEmpty())return value;
        value=rawDesktopValue(path,group,QString("%1[%2]").arg(key,language.section('_',0,0)));
        if(!value.isEmpty())return value;
    }
    return rawDesktopValue(path,group,key);
}

bool sendActivation(const QString& desktopId,const QString& action={}) {
    auto service=desktopId;
    if(service.endsWith(".desktop"))service.chop(8);
    if(service.isEmpty()||service.contains('-'))return false;
    auto path="/"+service;
    path.replace('.','/');
    path.replace('-','_');
    auto message=QDBusMessage::createMethodCall(service,path,"org.freedesktop.Application",action.isEmpty()?"Activate":"ActivateAction");
    if(action.isEmpty())message<<QVariantMap{};
    else message<<action<<QVariantList{}<<QVariantMap{};
    return QDBusConnection::sessionBus().send(message);
}
}

ApplicationCatalog::ApplicationCatalog(QObject* parent):QObject(parent) {refresh();}

QVariantList ApplicationCatalog::applications() const {
    QVariantList result;
    for(const auto& entry:entries_) {
        QVariantList actions;
        for(const auto& action:entry.actions)actions.push_back(QVariantMap{{"id",action.id},{"name",action.name},{"iconName",action.iconName}});
        result.push_back(QVariantMap{{"id",entry.id},{"name",entry.name},{"genericName",entry.genericName},{"iconName",entry.iconName},
            {"categories",entry.categories},{"keywords",entry.keywords},{"actions",actions}});
    }
    return result;
}

QStringList ApplicationCatalog::categories() const {
    static const QStringList order={"AudioVideo","Development","Education","HealthFitness","Game","Graphics","Network","Office","Science","Settings","System","Utility"};
    QStringList result;
    for(const auto& category:order)
        if(std::any_of(entries_.cbegin(),entries_.cend(),[&](const Entry& entry){return entry.categories.contains(category);}))result.push_back(category);
    return result;
}

const ApplicationCatalog::Entry* ApplicationCatalog::find(const QString& desktopId) const {
    auto normalized=desktopId;
    if(normalized.startsWith("applications:"))normalized.remove(0,13);
    const auto it=std::find_if(entries_.cbegin(),entries_.cend(),[&](const Entry& entry){return entry.id==normalized;});
    return it==entries_.cend()?nullptr:&*it;
}

bool ApplicationCatalog::launch(const QString& desktopId) {
    const auto* entry=find(desktopId);
    if(!entry)return false;
    if(entry->dbusActivatable&&sendActivation(entry->id))return true;
    auto command=expandExec(entry->exec,entry->name,entry->iconName,entry->desktopPath);
    if(command.isEmpty())return false;
    const auto program=command.takeFirst();
    if(entry->terminal) {
        const auto terminal=QStandardPaths::findExecutable("konsole");
        if(!terminal.isEmpty()) {command.prepend(program);command.prepend("-e");return QProcess::startDetached(terminal,command);}
        return false;
    }
    return QProcess::startDetached(program,command);
}

bool ApplicationCatalog::launchAction(const QString& desktopId,const QString& actionId) {
    const auto* entry=find(desktopId);
    if(!entry)return false;
    const auto action=std::find_if(entry->actions.cbegin(),entry->actions.cend(),[&](const Action& candidate){return candidate.id==actionId;});
    if(action==entry->actions.cend())return false;
    if(entry->dbusActivatable&&sendActivation(entry->id,actionId))return true;
    auto command=expandExec(action->exec,entry->name,action->iconName.isEmpty()?entry->iconName:action->iconName,entry->desktopPath);
    if(command.isEmpty())return false;
    const auto program=command.takeFirst();
    return QProcess::startDetached(program,command);
}

void ApplicationCatalog::refresh() {
    QHash<QString,Entry> discovered;
    QSet<QString> seen;
    const auto currentDesktops=desktopNames();
    for(const auto& root:QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation)) {
        const QDir applications(root+"/applications");
        if(!applications.exists())continue;
        QDirIterator iterator(applications.absolutePath(),{"*.desktop"},QDir::Files,QDirIterator::Subdirectories);
        while(iterator.hasNext()) {
            const auto path=iterator.next();
            auto id=applications.relativeFilePath(path); id.replace('/','-');
            if(seen.contains(id))continue;
            seen.insert(id);
            QSettings desktop(path,QSettings::IniFormat);
            desktop.beginGroup("Desktop Entry");
            if(desktop.value("Type").toString()!="Application"||desktop.value("Hidden").toBool()||desktop.value("NoDisplay").toBool())continue;
            const auto onlyShowIn=rawDesktopValue(path,"Desktop Entry","OnlyShowIn").split(';',Qt::SkipEmptyParts);
            const auto notShowIn=rawDesktopValue(path,"Desktop Entry","NotShowIn").split(';',Qt::SkipEmptyParts);
            if((!onlyShowIn.isEmpty()&&!intersectsDesktop(onlyShowIn,currentDesktops))||intersectsDesktop(notShowIn,currentDesktops))continue;
            const auto tryExec=desktop.value("TryExec").toString();
            if(!tryExec.isEmpty()) {
                const bool available=QFileInfo(tryExec).isAbsolute()?QFileInfo(tryExec).isExecutable():!QStandardPaths::findExecutable(tryExec).isEmpty();
                if(!available)continue;
            }
            const auto name=localizedValue(desktop,"Name");
            const auto genericName=localizedValue(desktop,"GenericName");
            const auto exec=desktop.value("Exec").toString();
            const bool dbusActivatable=desktop.value("DBusActivatable").toBool();
            if(name.isEmpty()||(exec.isEmpty()&&!dbusActivatable))continue;
            const auto categories=rawDesktopValue(path,"Desktop Entry","Categories").split(';',Qt::SkipEmptyParts);
            const auto keywords=rawLocalizedDesktopValue(path,"Desktop Entry","Keywords").split(';',Qt::SkipEmptyParts);
            const auto actionIds=rawDesktopValue(path,"Desktop Entry","Actions").split(';',Qt::SkipEmptyParts);
            const auto iconName=desktop.value("Icon").toString();
            const bool terminal=desktop.value("Terminal").toBool();
            desktop.endGroup();
            QList<Action> actions;
            for(const auto& actionId:actionIds) {
                desktop.beginGroup("Desktop Action "+actionId);
                const auto actionName=localizedValue(desktop,"Name");
                const auto actionExec=desktop.value("Exec").toString();
                if(!actionName.isEmpty()&&(!actionExec.isEmpty()||dbusActivatable))
                    actions.push_back({actionId,actionName,desktop.value("Icon").toString(),actionExec});
                desktop.endGroup();
            }
            discovered.insert(id,{id,name,genericName,iconName,exec,path,categories,keywords,actions,dbusActivatable,terminal});
        }
    }
    entries_=discovered.values();
    std::sort(entries_.begin(),entries_.end(),[](const Entry& left,const Entry& right){return QString::localeAwareCompare(left.name,right.name)<0;});
    emit applicationsChanged();
}

QVariantMap ApplicationCatalog::taskMetadata(QString id) const {
    if (id.startsWith("applications:")) id.remove(0,13);
    if (!id.endsWith(".desktop")) id+=".desktop";
    for (const auto& entry:entries_) {
        if (entry.id.compare(id,Qt::CaseInsensitive)==0)
            return {{"id",entry.id},{"name",entry.name},{"iconName",entry.iconName}};
    }
    return {};
}
