// SPDX-License-Identifier: MIT
#include "core/Version.hpp"
#include "manager/ManagerBridge.hpp"
#include "manager/LauncherShortcut.hpp"
#include "runtime/ApplicationCatalog.hpp"
#include <QGuiApplication>
#include <QFileInfo>
#include <QDir>
#include "runtime/IconTheme.hpp"
#include "runtime/DesktopIdentity.hpp"
#include "runtime/AvatarProvider.hpp"
#include <QQuickWindow>
#include "runtime/RuntimeIdentity.hpp"
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include "runtime/StudioRequest.hpp"
#include <QDBusMessage>
#include <QTimer>
#include <QTemporaryDir>
#include "runtime/WidgetStore.hpp"
#include "runtime/Appearance.hpp"
#include "runtime/WidgetProvider.hpp"
#include <QQmlApplicationEngine>
#include <QQmlError>
#include <cstdio>
#include <memory>
#include <QIcon>
#include <QQmlContext>

// Only expose navigation. Saving a shortcut always requires confirmation in Studio.
class StudioRequests final : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.akpt.PanelStudio")
public slots:
    Q_SCRIPTABLE void open(const QString& panel, bool pin, const QString& identity, uint pid, const QString& menu) {
        const QVariantMap request{{"panel", panel}, {"pin", pin}, {"identity", identity.left(255)},
                                  {"pid", pid}, {"menu", menu}};
        if (ready)
            emit requested(request);
        else
            pending.append(request);
    }
public:
    bool ready = false;
    QList<QVariantMap> pending;
signals:
    void requested(const QVariantMap& request);
};

int main(int argc, char** argv) {
    if (akpt::printVersionIfRequested(argc, argv))
        return 0;
    // Installer requests must bypass Studio's single-instance handling,
    // including when an older editor is still running.
    if (argc == 2 && (QByteArray(argv[1]) == "--install-meta" || QByteArray(argv[1]) == "--restore-meta")) {
        QCoreApplication app(argc, argv);
        return LauncherShortcut::runInstaller(app.arguments().last() == "--restore-meta");
    }
    const auto previousStyle = qgetenv("QT_QUICK_CONTROLS_STYLE");
    qputenv("QT_QUICK_CONTROLS_STYLE", "Basic");
    const bool localStartup = akpt::runtime::prepareDesktopIdentity(QStringLiteral("org.akpt.Manager"));
    QCoreApplication::setApplicationName(QStringLiteral("Another KDE Plasma Taskbar Manager"));
    QCoreApplication::setApplicationVersion(QStringLiteral(AKPT_VERSION));
    QGuiApplication app(argc, argv);
    if (localStartup)
        qunsetenv("QT_NO_XDG_DESKTOP_PORTAL");
    akpt::runtime::ensureIconTheme();
    app.setWindowIcon(QIcon(":/packaging/org.akpt.Manager.png"));
    const auto args = app.arguments();
    if (args.contains("--start-saved")) {
        if (app.platformName() != "wayland")
            return 0;
        ManagerBridge manager;
        if (!QFileInfo::exists(manager.storagePath()))
            return 0;
        if (!manager.reloadLayout()) {
            std::fprintf(stderr, "%s\n", qPrintable(manager.status()));
            return 1;
        }
        if (previousStyle.isNull())
            qunsetenv("QT_QUICK_CONTROLS_STYLE");
        else
            qputenv("QT_QUICK_CONTROLS_STYLE", previousStyle);
        bool ok = true;
        for (const auto& panel : manager.panels()) {
            const auto id = panel.toMap().value("id").toString();
            if (!manager.runtimePanelIds().contains(id) && !manager.launchPanel(id)) {
                std::fprintf(stderr, "%s\n", qPrintable(manager.status()));
                ok = false;
            }
        }
        // Keep the login client alive until asynchronous activation settles.
        if (!manager.pendingPanelIds().isEmpty()) {
            QObject::connect(&manager, &ManagerBridge::runtimeChanged, &app, [&] {
                if (manager.pendingPanelIds().isEmpty())
                    app.quit();
            });
            QTimer::singleShot(7000, &app, &QCoreApplication::quit);
            app.exec();
        }
        for (const auto& id : manager.savedPanelIds())
            ok &= manager.runtimePanelIds().contains(id);
        return ok ? 0 : 1;
    }
    const auto shortcut = args.indexOf("--open-menu");
    if (shortcut >= 0) {
        const auto id = args.value(shortcut + 1);
        if (id.isEmpty()) {
            std::fprintf(stderr, "Usage: akpt-manager --open-menu PANEL_ID\n");
            return 2;
        }
        const auto call = QDBusMessage::createMethodCall(akpt::runtime::serviceNameForPanel(id), "/PanelRuntime",
                                                         "org.akpt.PanelRuntime", "openMenu");
        const auto reply = QDBusConnection::sessionBus().call(call, QDBus::Block, 1200);
        if (reply.type() == QDBusMessage::ReplyMessage)
            return 0;
        std::fprintf(stderr, "Cannot open menu: %s\n", qPrintable(reply.errorMessage()));
        return 1;
    }
#ifdef AKPT_STUDIO_TESTS
    std::unique_ptr<QTemporaryDir> testHome;
    if (args.contains("--smoke-test") && args.contains("--exercise") && !args.contains("--runtime-cycle")) {
        testHome=std::make_unique<QTemporaryDir>();
        if(!testHome->isValid())return 2;
        qputenv("XDG_CONFIG_HOME", testHome->path().toUtf8());
    }
#endif
    const int edit = args.contains("--edit-shortcut") ? args.indexOf("--edit-shortcut")
                                                      : args.indexOf("--relocate-appimage");
    StudioRequests requests;
    auto bus = QDBusConnection::sessionBus();
    if (edit < 0 && !args.contains("--smoke-test") && bus.isConnected() &&
        bus.registerObject("/Studio", &requests, QDBusConnection::ExportScriptableSlots)) {
        using Bus = QDBusConnectionInterface;
        // Manual Studio windows remain independent. The oldest takes panel requests.
        const auto registration = bus.interface()->registerService(akpt::runtime::studioService(), Bus::QueueService);
        const auto option = [&](const QString& prefix) {
            for (const auto& arg : args)
                if (arg.startsWith(prefix))
                    return arg.mid(prefix.size());
            return QString{};
        };
        const bool pin = args.contains("--add-shortcut");
        if (registration.isValid() && registration.value() == Bus::ServiceQueued &&
            (pin || args.contains("--show-studio") || !option("--panel=").isEmpty())) {
            const auto request = akpt::runtime::studioRequest(option("--panel="), pin, option("--associate="),
                                                             option("--bundle-pid=").toUInt(), option("--edit-menu="));
            const auto reply = bus.call(request, QDBus::Block, 5000);
            if (reply.type() == QDBusMessage::ReplyMessage)
                return 0;
            std::fprintf(stderr, "Cannot reach Panel Studio: %s\n", qPrintable(reply.errorMessage()));
            return 1;
        }
    }
    ApplicationCatalog catalog;
    ManagerBridge bridge;
    WidgetStore widgetStore;
    WidgetProvider previewProvider;
    Appearance appearance;
    bool warnings = false;
    QQmlApplicationEngine engine;
    engine.addImageProvider("akpt-avatar", new AvatarProvider);
    if (app.arguments().contains("--smoke-test")) {
        QObject::connect(&engine, &QQmlEngine::warnings, &app, [&](const QList<QQmlError>& errors) {
            for (const auto& error : errors)
                std::fprintf(stderr, "%s\n", qPrintable(error.toString()));
            warnings = true;
        });
    }
    engine.rootContext()->setContextProperty("studioRequests", &requests);
    engine.rootContext()->setContextProperty("appearance", &appearance);
    engine.rootContext()->setContextProperty("applicationCatalog", &catalog);
    engine.rootContext()->setContextProperty("manager", &bridge);
    engine.rootContext()->setContextProperty("widgetStore", &widgetStore);
    engine.rootContext()->setContextProperty("previewProvider", &previewProvider);
    auto updateCatalog = [&] {
        engine.rootContext()->setContextProperty("installedCategories", catalog.categories());
        engine.rootContext()->setContextProperty("installedApps", catalog.applications());
    };
    QObject::connect(&catalog, &ApplicationCatalog::applicationsChanged, &engine, updateCatalog);
    updateCatalog();
    if (edit >= 0)
        engine.setInitialProperties({{"shortcutId", args.value(edit + 1)},
                                     {"catalog", QVariant::fromValue(&catalog)}});
    engine.loadFromModule("AKPT.Manager", edit >= 0 ? "ShortcutSettings" : "Main");
    // Keep the Studio style local to this process. Detached panels inherit the desktop style.
    if (previousStyle.isNull())
        qunsetenv("QT_QUICK_CONTROLS_STYLE");
    else
        qputenv("QT_QUICK_CONTROLS_STYLE", previousStyle);
    if (engine.rootObjects().isEmpty())
        return 1;

    requests.ready = true;
    for (const auto& request : std::as_const(requests.pending))
        emit requests.requested(request);
    requests.pending.clear();

    if (app.arguments().contains("--smoke-test")) {
#ifdef AKPT_STUDIO_TESTS
        if (args.contains("--runtime-cycle") && qEnvironmentVariable("WAYLAND_DISPLAY") != "akpt-test")
            return 2;
        if (args.contains("--guide-scene")) {
            engine.setInitialProperties({
                {"studio", QVariant::fromValue(engine.rootObjects().first())},
                {"backend", QVariant::fromValue(&bridge)},
                {"scene", args.value(args.indexOf("--guide-scene") + 1)},
                {"packageUrl", QUrl::fromLocalFile(QDir::current().filePath("counter.akptwidget"))}});
            engine.load(QUrl("qrc:/tests/GuideFlow.qml"));
            if (engine.rootObjects().size() != 2)
                return 1;
        }
        if (args.contains("--exercise")) {
            const QUrl package = testHome ? QUrl::fromLocalFile(testHome->filePath("studio.akptwidget")) : QUrl{};
            engine.setInitialProperties({{"studioWindow", QVariant::fromValue(engine.rootObjects().first())},
                                         {"manager", QVariant::fromValue(&bridge)},
                                         {"studioRequests", QVariant::fromValue(&requests)},
                                         {"widgetStore", QVariant::fromValue(&widgetStore)},
                                         {"samplePackage", package}});
            engine.load(QUrl("qrc:/tests/StudioFlow.qml"));
            if (engine.rootObjects().size() != 2)
                return 1;
        }
#endif
        auto* checkFrame = new QTimer(&app);
        checkFrame->setSingleShot(true);
        QObject::connect(checkFrame, &QTimer::timeout, &app, [&] {
            if (args.contains("--guide-scene") && args.value(args.indexOf("--guide-scene") + 1) == "banners" &&
                !engine.rootObjects().last()->property("capturedSelection").toBool()) {
                std::fprintf(stderr, "Banner selection incomplete. Check for KDE 6 configuration tools.\n");
                warnings = true;
            }
            if (args.contains("--exercise") &&
                !engine.rootObjects().last()->property("completedFlow").toBool()) {
                std::fprintf(stderr, "Studio flow incomplete at step %d\n",
                             engine.rootObjects().last()->property("step").toInt());
                warnings = true;
            }
            int rendered = 0;
            for (auto* window : app.topLevelWindows()) {
                auto* quick = qobject_cast<QQuickWindow*>(window);
                if (quick && quick->isVisible() && !quick->grabWindow().isNull())
                    ++rendered;
                if (quick && quick->isVisible() && qEnvironmentVariableIsSet("AKPT_CAPTURE"))
                    quick->grabWindow().save(qEnvironmentVariable("AKPT_CAPTURE"));
            }
            if (rendered != 1 ||
                !engine.rootObjects().first()->findChild<QObject*>(edit >= 0 ? "newLocation" : "studioCanvas")) {
                std::fprintf(stderr, "Missing manager or Studio frame\n");
                warnings = true;
            }
            // Smoke fixtures may deliberately leave an unsaved draft.
            app.exit(0);
        });
#ifdef AKPT_STUDIO_TESTS
        if (args.contains("--exercise")) {
            // Check the rendered frame as soon as the final assertion runs.
            // Keep a separate watchdog for a stalled step on a busy builder.
            checkFrame->setInterval(0);
            QObject::connect(engine.rootObjects().last(), SIGNAL(completedFlowChanged()),
                             checkFrame, SLOT(start()));
            QTimer::singleShot(12000, checkFrame, SLOT(start()));
        } else
#endif
        {
            checkFrame->start(500);
        }
    }
    const int result = app.exec();
    return warnings ? 2 : result;
}

#include "main.moc"
