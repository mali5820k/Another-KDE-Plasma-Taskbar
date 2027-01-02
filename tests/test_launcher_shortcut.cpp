// SPDX-License-Identifier: MIT
#include "manager/LauncherShortcut.hpp"
#include <QCoreApplication>
#include <QDBusConnection>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

class FakeScripting : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.kwin.Scripting")
  public:
    int starts = 0;
  public slots:
    bool isScriptLoaded(const QString& name) { return name == "akpt-launcher" && starts > 0; }
    void start() { ++starts; }
};

class ShortcutTest : public QObject {
    Q_OBJECT
  private slots:
    void setup() {
        if (qEnvironmentVariable("AKPT_PRIVATE_SHORTCUT_BUS") != "1")
            QSKIP("Run through CTest on a private session bus");
        QTemporaryDir home;
        QVERIFY(home.isValid());
        qputenv("XDG_DATA_HOME", home.path().toUtf8());
        qputenv("HOME", home.path().toUtf8());
        qputenv("PATH", home.path().toUtf8());
        for (const auto& tool : {"kwriteconfig6"}) {
            QFile file(home.filePath(tool));
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("#!/bin/sh\necho \"$@\" >> \"$0.calls\"\n");
            QVERIFY(file.setPermissions(QFile::ReadOwner | QFile::ExeOwner));
        }
        LauncherShortcut shortcut;
        const auto script = home.filePath("kwin/scripts/akpt-launcher/contents/code/main.js");
        shortcut.configure(Qt::Key_Meta);
        QTRY_VERIFY(!shortcut.busy());
        QVERIFY(!QFile::exists(script));
        FakeScripting fake;
        auto bus = QDBusConnection::sessionBus();
        QVERIFY(bus.registerService("org.kde.KWin"));
        QVERIFY(bus.registerObject("/Scripting", &fake, QDBusConnection::ExportAllSlots));

        for (int count = 1; count <= 2; ++count) {
            shortcut.configure(Qt::Key_Meta);
            QTRY_VERIFY(!shortcut.busy());
            QVERIFY(shortcut.message().contains("shortcut service"));
            QCOMPARE(fake.starts, 1);
            QVERIFY(QFile::exists(script));
        }
        QVERIFY(!QFile::exists(home.filePath("systemsettings.calls")));
        QFile config(home.filePath("kwriteconfig6.calls"));
        QVERIFY(config.open(QIODevice::ReadOnly));
        QCOMPARE(config.readAll(), QByteArray("--file kwinrc --group Plugins --key akpt-launcherEnabled true\n").repeated(2));
        QFile changed(script);
        QVERIFY(changed.setPermissions(QFile::ReadOwner | QFile::WriteOwner));
        QVERIFY(changed.open(QIODevice::WriteOnly));
        changed.write("custom");
        changed.close();
        shortcut.configure(Qt::Key_Meta);
        QTRY_VERIFY(!shortcut.busy());
        QVERIFY(shortcut.message().contains("modified"));
        QCOMPARE(changed.size(), 6);
    }
};
QTEST_GUILESS_MAIN(ShortcutTest)
#include "test_launcher_shortcut.moc"
