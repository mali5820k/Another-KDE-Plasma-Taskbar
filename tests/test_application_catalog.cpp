// SPDX-License-Identifier: MIT
#include "runtime/ApplicationCatalog.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QDebug>
#include <QTemporaryDir>
#include <cstdlib>

int main(int argc,char** argv) {
    QTemporaryDir data;
    if(!data.isValid())return EXIT_FAILURE;
    qputenv("XDG_DATA_HOME",data.path().toUtf8());
    qputenv("XDG_DATA_DIRS",(data.path()+"/empty").toUtf8());
    QCoreApplication app(argc,argv);
    if(!QDir().mkpath(data.path()+"/applications"))return EXIT_FAILURE;
    QFile desktop(data.path()+"/applications/org.akpt.fixture.desktop");
    if(!desktop.open(QIODevice::WriteOnly))return EXIT_FAILURE;
    desktop.write("[Desktop Entry]\nType=Application\nName=Another KDE Plasma Taskbar Fixture\nGenericName=Panel Test\nIcon=akpt\nExec=/bin/true\nCategories=Utility;System;\nKeywords=panel;bar;\nActions=Settings;\n\n[Desktop Action Settings]\nName=Settings\nIcon=settings-configure\nExec=/bin/true\n");
    desktop.close();
    ApplicationCatalog catalog;
    const auto applications=catalog.applications();
    if(catalog.taskMetadata("ORG.AKPT.FIXTURE").value("id")!="org.akpt.fixture.desktop" || !catalog.taskMetadata("missing").isEmpty())return EXIT_FAILURE;
    if(applications.size()!=1){qCritical()<<"application count"<<applications;return EXIT_FAILURE;}
    const auto entry=applications.front().toMap();
    if(entry.value("id").toString()!="org.akpt.fixture.desktop"||entry.value("name").toString()!="Another KDE Plasma Taskbar Fixture"){qCritical()<<entry;return EXIT_FAILURE;}
    if(entry.value("genericName").toString()!="Panel Test"||!entry.value("categories").toStringList().contains("Utility")){qCritical()<<entry;return EXIT_FAILURE;}
    if(entry.value("actions").toList().size()!=1||!catalog.categories().contains("System")){qCritical()<<entry<<catalog.categories();return EXIT_FAILURE;}
    return EXIT_SUCCESS;
}
