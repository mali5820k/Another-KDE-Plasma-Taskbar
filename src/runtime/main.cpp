// SPDX-License-Identifier: MIT
#include "core/Version.hpp"
#include "runtime/PanelController.hpp"
#include "runtime/PanelChild.hpp"
#include "runtime/PlasmaWorkArea.hpp"
#include "runtime/ActionSequence.hpp"
#include "runtime/DesktopStatus.hpp"
#include "runtime/RuntimeIdentity.hpp"
#include "runtime/IconTheme.hpp"
#include "runtime/TaskIconProvider.hpp"
#include "runtime/DesktopIdentity.hpp"
#include "runtime/AvatarProvider.hpp"
#include "runtime/WidgetStore.hpp"
#include "runtime/Appearance.hpp"
#include "runtime/TrayWatcher.hpp"

#include <LayerShellQt/Window>
#include <QCommandLineParser>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDBusPendingReply>
#include <QDBusPendingCallWatcher>
#include <QDBusServiceWatcher>
#include "config/LayoutFile.hpp"
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlError>
#include <cstdio>
#include <QQuickWindow>
#include <QQuickItem>
#include <QScreen>
#include <QProcess>
#include <QTimer>
#include <algorithm>

namespace {
constexpr auto objectPath = "/PanelRuntime";

QVariantMap findPanel(const akpt::PanelState& state, const QString& id) {
    for (const auto& panel : state.layout().panels)
        if (panel.id == id.toStdString())
            return LayoutFile::panelMap(panel);
    return {};
}

QScreen* selectScreen(const QString& name) {
    const auto screens = QGuiApplication::screens();
    const auto found = std::find_if(screens.begin(), screens.end(),
                                    [&](const QScreen* screen) { return screen->name() == name; });
    return found == screens.end() ? QGuiApplication::primaryScreen() : *found;
}

int resolvedLength(const QVariantMap& panel, int available) {
    if (available < 64)
        return std::max(1, available);
    const auto mode = panel.value("lengthMode").toString();
    const int value = panel.value("lengthValue").toInt();
    if (mode == "percent")
        return std::clamp((available * value) / 10000, 64, available);
    if (mode == "fixed")
        return std::clamp(value, 64, available);
    if (mode == "fit")
        return std::clamp((available * 55) / 100, 64, available);
    const int gap = std::clamp(panel.value("floatingMargin").toInt(), 0, 256);
    return std::max(64, available - 2 * gap);
}

LayerShellQt::Window::Anchors anchorsFor(const QVariantMap& panel, bool vertical) {
    using Window = LayerShellQt::Window;
    Window::Anchors anchors;
    const auto edge = panel.value("edge").toString();
    if (edge == "top")
        anchors |= Window::AnchorTop;
    else if (edge == "left")
        anchors |= Window::AnchorLeft;
    else if (edge == "right")
        anchors |= Window::AnchorRight;
    else
        anchors |= Window::AnchorBottom;
    const auto mode = panel.value("lengthMode").toString();
    const auto alignment = panel.value("alignment").toString();
    // A fill panel already has an explicit length. Anchoring both ends
    // makes KWin place a shorter floating surface at the leading edge.
    if (mode == "fill")
        return anchors;
    if (alignment == "start") {
        anchors |= vertical ? Window::AnchorTop : Window::AnchorLeft;
    } else if (alignment == "end") {
        anchors |= vertical ? Window::AnchorBottom : Window::AnchorRight;
    }
    return anchors;
}
} // namespace

int main(int argc, char** argv) {
    if (akpt::printVersionIfRequested(argc, argv))
        return 0;
    const bool preview = std::any_of(argv + 1, argv + argc, [](const char* argument) {
        return QString::fromLocal8Bit(argument) == "--preview-window";
    });
    if (!preview) {
        qputenv("QT_QPA_PLATFORM", "wayland");
    }
    const auto previousStyle = qgetenv("QT_QUICK_CONTROLS_STYLE");
    qputenv("QT_QUICK_CONTROLS_STYLE", "Basic");
    const bool localStartup = akpt::runtime::prepareDesktopIdentity(QStringLiteral("org.akpt.Panel"));
    QCoreApplication::setApplicationName(QStringLiteral("Another KDE Plasma Taskbar Panel"));
    QCoreApplication::setApplicationVersion(QStringLiteral(AKPT_VERSION));
    QGuiApplication app(argc, argv);
    if (localStartup)
        qunsetenv("QT_NO_XDG_DESKTOP_PORTAL");
    akpt::runtime::ensureIconTheme();
    QCommandLineParser parser;
    parser.addHelpOption();
    QCommandLineOption layoutOption("layout", "Another KDE Plasma Taskbar layout file", "path");
    QCommandLineOption panelOption("panel-id", "Logical panel to render", "id");
    QCommandLineOption previewOption("preview-window", "Render as a regular window for automated UI checks");
    QCommandLineOption exitOption("exit-after-ms", "Exit automatically after a test interval", "milliseconds");
    QCommandLineOption checkOption("check-render", "Fail on QML warnings and verify timed preview frames");
    QCommandLineOption mirrorOption("mirror-display", "Render a secondary surface owned by the running panel", "output");
    parser.addOptions({mirrorOption, layoutOption, panelOption, previewOption, exitOption, checkOption});
    parser.process(app);
    if (!parser.isSet(layoutOption) || !parser.isSet(panelOption))
        qFatal("--layout and --panel-id are required");

    const auto panelId = parser.value(panelOption);
    LayoutFile layout(parser.value(layoutOption));
    akpt::PanelState state;
    if (!layout.read(state)) {
        qCritical() << layout.error();
        return 1;
    }
    auto model = findPanel(state, panelId);
    if (model.isEmpty()) {
        qCritical() << "Unknown panel" << panelId;
        return 1;
    }
    const auto mirror = parser.value(mirrorOption);
    const auto ownerService = akpt::runtime::serviceNameForPanel(panelId);
    const auto mirrorName = [](const QString& owner, const QString& output) {
        return owner + ".m" + QString::fromLatin1(QCryptographicHash::hash(output.toUtf8(), QCryptographicHash::Sha256).toHex().left(20));
    };
    const auto mirrorService = [&](const QString& output) { return mirrorName(ownerService, output); };
    const auto wantsMirror = [&](const QString& output) {
        const auto* primary = selectScreen(model.value("display").toString());
        return model.value("mirrorDisplays").toBool() && primary && output != primary->name() &&
               !model.value("excludedDisplays").toStringList().contains(output);
    };
    auto* initialScreen = selectScreen(mirror.isEmpty() ? model.value("display").toString() : mirror);
    if (!mirror.isEmpty() && (preview || !wantsMirror(mirror) || !initialScreen || initialScreen->name() != mirror))
        return 0;
    if (!initialScreen)
        return 1;
    TrayWatcher trayWatcher;
    if (!preview)
        trayWatcher.start();
    PanelController controller(model, initialScreen->geometry());
    if (!preview)
        QObject::connect(&controller, &PanelController::pinsEdited, &app,
                         [&](const QStringList& before, const QStringList& after) {
                             if (!layout.updatePins(panelId, before, after)) {
                                 controller.updatePins(before);
                                 qWarning() << layout.error();
                             }
                         });
    auto bus = QDBusConnection::sessionBus();
    if (!preview && bus.isConnected()) {
        const auto runtimeService = mirror.isEmpty() ? ownerService : mirrorService(mirror);
        if (!mirror.isEmpty()) {
            auto* watcher = new QDBusServiceWatcher(ownerService, bus, QDBusServiceWatcher::WatchForUnregistration, &app);
            QObject::connect(watcher, &QDBusServiceWatcher::serviceUnregistered, &app, &QCoreApplication::quit);
            if (!bus.interface()->isServiceRegistered(ownerService).value()) return 0;
        }
        if (!bus.registerService(runtimeService)) {
            // Concurrent login and Apply can race after the manager checks the bus.
            if (bus.interface() && bus.interface()->isServiceRegistered(runtimeService).value())
                return 0;
            qWarning() << "Could not register panel" << bus.lastError().message();
            return 1;
        }
        if (!bus.registerObject(objectPath, &controller,
                                QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllProperties | QDBusConnection::ExportScriptableSignals))
            qFatal("Cannot register the Another KDE Plasma Taskbar panel control object");
        // Share only stable application identities. Window handles stay in their
        // owning process and transient task order never enters the layout file.
        auto peers = [&, runtimeService](const QString& method, const QStringList& order) {
            if (!controller.sharesOrder()) return;
            QStringList destinations;
            for (const auto& peer : state.layout().panels) {
                const auto id = QString::fromStdString(peer.id);
                if (id != panelId && (!peer.syncTaskOrder || !model.value("syncTaskOrder", true).toBool()))
                    continue;
                const auto owner = akpt::runtime::serviceNameForPanel(id);
                destinations.append(owner);
                if (!peer.mirrorDisplays) continue;
                auto* primary = selectScreen(QString::fromStdString(peer.display));
                for (auto* output : QGuiApplication::screens())
                    if (output != primary && !std::ranges::count(peer.excludedDisplays, output->name().toStdString()))
                        destinations.append(mirrorName(owner, output->name()));
            }
            for (const auto& destination : destinations) {
                if (destination == runtimeService) continue;
                auto msg = QDBusMessage::createMethodCall(destination, objectPath, "org.akpt.PanelRuntime", method);
                msg.setAutoStartService(false);
                if (!order.isEmpty()) {
                    msg << order;
                    bus.send(msg);
                    continue;
                }
                auto* reply = new QDBusPendingCallWatcher(bus.asyncCall(msg, 1000), &controller);
                QObject::connect(reply, &QDBusPendingCallWatcher::finished, &controller, [&controller, reply] {
                    QDBusPendingReply<QStringList> result = *reply;
                    reply->deleteLater();
                    if (result.isValid() && controller.sharedTaskOrder().isEmpty())
                        controller.adoptTaskOrder(result.value());
                });
            }
        };
        QObject::connect(&controller, &PanelController::taskOrderMoved, &controller, [peers](const QStringList& order) {
            if (!order.isEmpty())
                peers("adoptTaskOrder", order);
        });
        peers("sharedTaskOrder", {});
        const QString watcherName = "org.kde.StatusNotifierWatcher";
        auto registerHost = [bus, runtimeService, watcherName, &controller]() mutable {
            auto request = QDBusMessage::createMethodCall(watcherName, "/StatusNotifierWatcher", watcherName,
                                                          "RegisterStatusNotifierHost");
            request.setAutoStartService(false);
            request << runtimeService;
            bus.asyncCall(request, 1000);
            controller.refreshTrayItems();
        };
        auto* owners =
            new QDBusServiceWatcher(watcherName, bus, QDBusServiceWatcher::WatchForOwnerChange, &controller);
        QObject::connect(
            owners, &QDBusServiceWatcher::serviceOwnerChanged, &controller,
            [&trayWatcher, registerHost](const QString&, const QString&, const QString& owner) mutable {
                if (owner.isEmpty())
                    trayWatcher.start();
                registerHost();
            });
        registerHost();
    } else if (!preview) {
        if (!mirror.isEmpty()) return 1;
        qWarning("No D-Bus session is available; use the panel's right-click Close action to stop it");
    }

    WidgetStore widgetStore;
    bool testSequence = false;
#ifdef AKPT_PANEL_TESTS
    testSequence = qEnvironmentVariable("WAYLAND_DISPLAY") == "akpt-test" &&
                   qEnvironmentVariableIsSet("AKPT_TEST_TASK_CLICK") && qEnvironmentVariableIsSet("AKPT_TEST_PACKAGE");
#endif
    ActionSequence runner(
        [&](const QVariantMap& step, ActionSequence::Completion done) {
            if (preview || (parser.isSet(checkOption) && !testSequence))
                return false;
            const auto target = step.value("target").toString();
            if (step.value("kind") == "launch") {
                return controller.launchForSequence(target, std::move(done));
            }
            return controller.widgetProvider().invoke(step.value("provider").toString(), target,
                                                      step.value("argument").toString(), std::move(done));
        },
        [&](const QString& provider, const QString& field) {
            if (!controller.widgetProvider().fields(provider).contains(field))
                return QVariant{};
            return controller.widgetInfo(provider).value(field);
        });
    QObject::connect(&controller.widgetProvider(), &WidgetProvider::providerInvalidated, &runner,
                     &ActionSequence::invalidateProvider);
    QObject::connect(&controller.widgetProvider(), &WidgetProvider::changed, &runner, &ActionSequence::refresh);
    QObject::connect(&widgetStore, &WidgetStore::filesChanged, &runner, &ActionSequence::cancel);
    QObject::connect(&controller, &PanelController::panelChanged, &runner, &ActionSequence::cancel);
    Appearance appearance;
    bool warnings = false;
    DesktopStatus desktopStatus;
    bool fallbackRequested = false;
    auto configureTray = [&](const QVariantMap& panel) {
        if (preview)
            return;
        QStringList peers;
        if (panel.value("syncTaskOrder", true).toBool())
            for (const auto& peer : state.layout().panels)
                if (peer.syncTaskOrder)
                    peers.append(QString::fromStdString(peer.id));
        desktopStatus.setPanel(panelId, peers);
        const auto items = panel.value("elements").toList();
        fallbackRequested = std::any_of(items.begin(), items.end(), [](const QVariant& item) {
            const auto element = item.toMap();
            return element.value("type") == "tray" &&
                   element.value("options").toMap().value("notificationFallback", true).toBool();
        });
        desktopStatus.setAudioBadges(std::any_of(items.begin(), items.end(), [](const QVariant& item) {
            const auto element = item.toMap();
            return element.value("type") == "launchers" &&
                   element.value("options").toMap().value("showAudioBadge", true).toBool();
        }));
    };
    configureTray(model);
    if (!preview && !parser.isSet(checkOption))
        desktopStatus.start();
    QQmlApplicationEngine engine;
    engine.addImageProvider("akpt-task", new TaskIconProvider);
    engine.addImageProvider("akpt-avatar", new AvatarProvider);
    if ((preview && parser.isSet(exitOption)) || parser.isSet(checkOption)) {
        QObject::connect(&engine, &QQmlEngine::warnings, &app, [&](const QList<QQmlError>& errors) {
            for (const auto& error : errors)
                std::fprintf(stderr, "%s\n", qPrintable(error.toString()));
            warnings = true;
        });
    }
    engine.setInitialProperties({{"desktopStatus", QVariant::fromValue(&desktopStatus)},
                                 {"previewWindow", preview},
                                 {"appearance", QVariant::fromValue(&appearance)},
                                 {"sequenceRunner", QVariant::fromValue(&runner)},
                                 {"widgetStore", QVariant::fromValue(&widgetStore)},
                                 {"panelController", QVariant::fromValue(&controller)}});
    engine.loadFromModule("AKPT.Panel", "Panel");
    if (previousStyle.isNull())
        qunsetenv("QT_QUICK_CONTROLS_STYLE");
    else
        qputenv("QT_QUICK_CONTROLS_STYLE", previousStyle);
    if (engine.rootObjects().isEmpty())
        return 1;
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().front());
    if (!window)
        qFatal("The Another KDE Plasma Taskbar panel root must be a Window");

    auto* layerWindow = preview ? nullptr : LayerShellQt::Window::get(window);
    // D-Bus keeps one owner per display and promotes the next eligible panel
    // when the owner stops, moves or loses its Start button.
    QString launcherService;
    auto routeLauncher = [&](QScreen* output) {
        if (preview || !bus.interface()) return;
        const auto items = model.value("elements").toList();
        const bool hasMenu = std::any_of(items.begin(), items.end(), [](const QVariant& item) {
            return item.toMap().value("type") == "menu";
        });
        QString next;
        if (hasMenu && output && !output->name().isEmpty())
            next = "org.akpt.Launcher.o" + QString::fromLatin1(output->name().toUtf8().toHex());
        if (next == launcherService) return;
        if (!launcherService.isEmpty()) bus.interface()->unregisterService(launcherService);
        launcherService.clear();
        if (next.isEmpty() || next.size() > 255) return;
        const auto result = bus.interface()->registerService(next, QDBusConnectionInterface::QueueService);
        if (result.isValid() && result.value() != QDBusConnectionInterface::ServiceNotRegistered)
            launcherService = next;
        else
            qWarning() << "Could not register launcher for" << output->name() << result.error().message();
    };
    PlasmaWorkArea desktopArea(preview || !bus.isConnected() ? QString{} :
                               mirror.isEmpty() ? ownerService : mirrorService(mirror));
    QHash<QString, PanelChild*> mirrors;
    QMetaObject::Connection geometryConnection;
    QTimer reconfigure;
    reconfigure.setSingleShot(true);
    auto apply = [&] {
        auto* screen = selectScreen(mirror.isEmpty() ? model.value("display").toString() : mirror);
        routeLauncher(screen);
        if (!mirror.isEmpty() && (!wantsMirror(mirror) || !screen || screen->name() != mirror)) {
            QTimer::singleShot(0, &app, &QCoreApplication::quit);
            return;
        }
        // Mirrors share the owner's layout and exit on removal, unplug or owner loss.
        // Only the owner creates them. D-Bus registration serializes concurrent starts.
        if (!preview && mirror.isEmpty() && bus.isConnected() && model.value("mirrorDisplays").toBool()) {
            for (auto* output : QGuiApplication::screens()) {
                const auto name = output->name();
                if (name.isEmpty() || !wantsMirror(name) || bus.interface()->isServiceRegistered(mirrorService(name)).value())
                    continue;
                if (mirrors.contains(name))
                    continue;
                auto* child = new PanelChild(&app, QCoreApplication::applicationFilePath(),
                    {"--layout", parser.value(layoutOption), "--panel-id", panelId, "--mirror-display", name},
                    [&, name] {
                        const auto* output = selectScreen(name);
                        return output && output->name() == name && wantsMirror(name);
                    },
                    [&, name] { mirrors.take(name)->deleteLater(); });
                mirrors.insert(name, child);
                child->start();
            }
        }
        if (!screen) {
            desktopStatus.setNotificationFallback(false);
            desktopArea.update({}, {});
            window->hide();
            return;
        }
        QObject::disconnect(geometryConnection);
        geometryConnection =
            QObject::connect(screen, &QScreen::geometryChanged, &reconfigure, [&] { reconfigure.start(0); });
        if (screen != window->screen()) {
            window->hide();
            window->destroy();
        }
        auto surfaceModel = model;
        if (!mirror.isEmpty()) surfaceModel["display"] = mirror;
        controller.configure(surfaceModel, screen->geometry());
        window->setScreen(screen);
        const bool vertical =
            model.value("edge").toString() == "left" || model.value("edge").toString() == "right";
        const int thickness = std::clamp(model.value("height").toInt(), 16, 256);
        const auto geometry = screen->geometry();
        const int length = resolvedLength(model, vertical ? geometry.height() : geometry.width());
        window->resize(vertical ? thickness : length, vertical ? length : thickness);
        const int margin = std::clamp(model.value("floatingMargin").toInt(), 0, 256);
        const auto edge = model.value("edge").toString();
        if (!preview) {
            // Since LayerShellQt 6.6 the layer can retain its own output across remaps.
            if (layerWindow->metaObject()->indexOfProperty("screen") >= 0)
                layerWindow->setProperty("screen", QVariant::fromValue(screen));
            layerWindow->setCloseOnDismissed(false);
            // KWin uses the layer-shell scope to classify the surface.
            // Show Desktop leaves docks in place but hides ordinary windows.
            layerWindow->setScope(QStringLiteral("dock"));
            layerWindow->setActivateOnShow(false);
            layerWindow->setLayer(LayerShellQt::Window::LayerTop);
            layerWindow->setAnchors(anchorsFor(model, vertical));
            layerWindow->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
            QMargins margins;
            if (edge == "top")
                margins.setTop(margin);
            else if (edge == "left")
                margins.setLeft(margin);
            else if (edge == "right")
                margins.setRight(margin);
            else
                margins.setBottom(margin);
            layerWindow->setMargins(margins);
            LayerShellQt::Window::Anchor exclusiveEdge = LayerShellQt::Window::AnchorBottom;
            if (edge == "top")
                exclusiveEdge = LayerShellQt::Window::AnchorTop;
            else if (edge == "left")
                exclusiveEdge = LayerShellQt::Window::AnchorLeft;
            else if (edge == "right")
                exclusiveEdge = LayerShellQt::Window::AnchorRight;
            layerWindow->setExclusiveEdge(exclusiveEdge);
            // KWin adds the anchored edge margin to a positive exclusive zone.
            layerWindow->setExclusiveZone(model.value("visibility").toString() == "always" ? thickness : 0);
        }
        // Reserve the floating footprint even while docked so desktop icons
        // do not reshuffle when a window is maximized or restored.
        const int inset = thickness + margin;
        const QRect area = geometry.adjusted(edge == "left" ? inset : 0, edge == "top" ? inset : 0,
                                            edge == "right" ? -inset : 0, edge == "bottom" ? -inset : 0);
        desktopArea.update(screen->name(), model.value("visibility") == "always" ? area : QRect{});
        controller.attachWindow(window, layerWindow, window->size(), preview);
        desktopStatus.setNotificationFallback(fallbackRequested);
        window->show();
    };
    QObject::connect(&reconfigure, &QTimer::timeout, &app, apply);
    QObject::connect(&app, &QGuiApplication::screenAdded, &app, [&] { reconfigure.start(0); });
    QObject::connect(&app, &QGuiApplication::screenRemoved, &app, [&] { reconfigure.start(0); });
    QObject::connect(&layout, &LayoutFile::modified, &app, [&] {
        if (!layout.read(state)) {
            qWarning() << layout.error();
            return;
        }
        auto next = findPanel(state, panelId);
        if (next.isEmpty()) {
            app.quit();
            return;
        }
        configureTray(next); // Membership can change without an edit to this panel.
        if (next != model) {
            // Pin edits must not resize/remap the layer or reconstruct its regions.
            auto pinsOnly = model;
            pinsOnly["launchers"] = next.value("launchers");
            pinsOnly["launchersText"] = next.value("launchersText");
            model = next;
            if (pinsOnly == next)
                controller.updatePins(next.value("launchers").toStringList());
            else
                reconfigure.start(0);
        }
    });
    apply();
#ifdef AKPT_PANEL_TESTS
    if (preview && parser.isSet(checkOption) && qEnvironmentVariableIsSet("AKPT_GUIDE_HOVER")) {
        engine.setInitialProperties({{"panel", QVariant::fromValue(window)}});
        engine.load(QUrl("qrc:/tests/GuideHover.qml"));
        if (engine.rootObjects().size() != 2)
            return 2;
    }
    if (parser.isSet(checkOption) && qEnvironmentVariable("WAYLAND_DISPLAY") == "akpt-test" &&
        qEnvironmentVariableIsSet("AKPT_TEST_TASK_CLICK")) {
        desktopStatus.startNotifications();
        const auto mode = qgetenv("AKPT_TEST_LIVE");
        engine.setInitialProperties({
            {"testedPanel", QVariant::fromValue(window)},
            {"testLive", !mode.isEmpty() && mode != "disconnected"},
            {"testDisconnected", mode == "disconnected"},
            {"testPackage", QUrl::fromLocalFile(qEnvironmentVariable("AKPT_TEST_PACKAGE"))},
            {"testCycles", qMax(1, qEnvironmentVariableIntValue("AKPT_TEST_CYCLES"))},
        });
        engine.load(QUrl("qrc:/tests/PanelFlow.qml"));
        if (engine.rootObjects().size() != 2)
            return 2;
        QObject::connect(engine.rootObjects().last(), &QObject::objectNameChanged, &app, [](const QString& name) {
            if (name.startsWith("package-") || name.startsWith("cycle-") || name == "task-rows")
                std::fprintf(stderr,"AKPT %s\n",qPrintable(name));
            if (name == "disabled" || name == "swept" || name == "released" || name == "scrolled")
                std::fprintf(stderr,"AKPT preview %s\n",qPrintable(name));
            if (name == "studio-focused")
                std::fprintf(stderr, "AKPT Studio focus verified\n");
            if (name == "grouped")
                std::fprintf(stderr, "AKPT grouped menu checks passed\n");
            if (name == "dismissed")
                std::fprintf(stderr, "AKPT click-away checks passed\n");
        });
    }
#endif
    bool validInterval = false;
    const int exitInterval = parser.value(exitOption).toInt(&validInterval);
    if (validInterval && exitInterval > 0)
        QTimer::singleShot(exitInterval, &app, [&] {
            if (preview && parser.isSet(checkOption)) {
                QStringList ids;
                int buttons = 0;
                auto collect = [&](auto&& self, QQuickItem* item) -> void {
                    if (item->objectName().startsWith("element:") && item->isVisible())
                        ids.append(item->objectName().mid(8));
                    if (item->objectName() == "taskButton" && item->isVisible()) {
                        ++buttons;
                        auto* grid = item->parentItem();
                        // Scene transforms can round a flush edge a few ulps past its parent.
                        constexpr qreal epsilon = 1e-7;
                        if (!grid->boundingRect().adjusted(-epsilon, -epsilon, epsilon, epsilon)
                                 .contains(item->mapRectToItem(grid, item->boundingRect()))) {
                            std::fprintf(stderr, "Task button outside its grid\n");
                            warnings = true;
                        }
                    }
                    for (auto* child : item->childItems())
                        self(self, child);
                };
                collect(collect, window->contentItem());
                int taskLists = 0;
                for (const auto& entry : model.value("elements").toList())
                    if (entry.toMap().value("type") == "launchers")
                        ++taskLists;
                if (buttons != taskLists * controller.tasks().size()) {
                    std::fprintf(stderr, "Unexpected task button count\n");
                    warnings = true;
                }
                const auto frame = window->grabWindow();
                if (qEnvironmentVariableIsSet("AKPT_CAPTURE"))
                    frame.save(qEnvironmentVariable("AKPT_CAPTURE"));
                if (frame.isNull() || frame.pixelColor(frame.width() / 2, frame.height() / 2).alpha() == 0) {
                    std::fprintf(stderr, "No rendered panel background\n");
                    warnings = true;
                }
                for (const auto& element : model.value("elements").toList()) {
                    const auto id = element.toMap().value("id").toString();
                    if (ids.count(id) != 1) {
                        std::fprintf(stderr, "Expected one visible delegate for %s, found %lld\n", qPrintable(id),
                                     static_cast<long long>(ids.count(id)));
                        warnings = true;
                    }
                }
            }
            app.quit();
        });
    const int result = app.exec();
    return warnings ? 2 : result;
}
