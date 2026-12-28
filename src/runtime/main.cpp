// SPDX-License-Identifier: MIT
#include "runtime/PanelController.hpp"
#include "runtime/RuntimeIdentity.hpp"
#include "runtime/WidgetStore.hpp"
#include "runtime/Appearance.hpp"
#include "runtime/TrayWatcher.hpp"

#include <LayerShellQt/Window>
#include <QCommandLineParser>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDBusServiceWatcher>
#include "config/LayoutFile.hpp"
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlError>
#include <cstdio>
#include <QQmlContext>
#include <QQuickWindow>
#include <QQuickItem>
#include <QScreen>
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
    return available;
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
    if (mode == "fill") {
        if (vertical) {
            anchors |= Window::AnchorTop;
            anchors |= Window::AnchorBottom;
        } else {
            anchors |= Window::AnchorLeft;
            anchors |= Window::AnchorRight;
        }
    } else if (alignment == "start") {
        anchors |= vertical ? Window::AnchorTop : Window::AnchorLeft;
    } else if (alignment == "end") {
        anchors |= vertical ? Window::AnchorBottom : Window::AnchorRight;
    }
    return anchors;
}
} // namespace

int main(int argc, char** argv) {
    const bool preview = std::any_of(argv + 1, argv + argc, [](const char* argument) {
        return QString::fromLocal8Bit(argument) == "--preview-window";
    });
    if (!preview) {
        qputenv("QT_QPA_PLATFORM", "wayland");
    }
    QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("Another KDE Plasma Taskbar Panel"));
    app.setDesktopFileName("org.akpt.Panel");
    QCommandLineParser parser;
    parser.addHelpOption();
    QCommandLineOption layoutOption("layout", "Another KDE Plasma Taskbar layout file", "path");
    QCommandLineOption panelOption("panel-id", "Logical panel to render", "id");
    QCommandLineOption previewOption("preview-window", "Render as a regular window for automated UI checks");
    QCommandLineOption exitOption("exit-after-ms", "Exit automatically after a test interval", "milliseconds");
    QCommandLineOption checkOption("check-render", "Check the rendered preview before exiting");
    parser.addOptions({layoutOption, panelOption, previewOption, exitOption, checkOption});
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
    auto* screen = selectScreen(model.value("display").toString());
    if (!screen)
        return 1;
    TrayWatcher trayWatcher;
    if (!preview)
        trayWatcher.start();
    PanelController controller(model, screen->geometry());
    if (!preview)
        QObject::connect(&controller, &PanelController::pinsEdited, &app,
                         [&](const QStringList& before, const QStringList& after) {
                             if (!layout.updatePins(panelId, before, after)) {
                                 controller.restorePins(before);
                                 qWarning() << layout.error();
                             }
                         });
    auto bus = QDBusConnection::sessionBus();
    if (!preview && bus.isConnected()) {
        const auto runtimeService = akpt::runtime::serviceNameForPanel(parser.value(panelOption));
        if (!bus.registerService(runtimeService))
            qFatal("This Another KDE Plasma Taskbar panel is already running");
        if (!bus.registerObject(objectPath, &controller,
                                QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllProperties))
            qFatal("Cannot register the Another KDE Plasma Taskbar panel control object");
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
        qWarning("No D-Bus session is available; use the panel's right-click Close action to stop it");
    }

    WidgetStore widgetStore;
    Appearance appearance;
    bool warnings = false;
    QQmlApplicationEngine engine;
    if (preview && parser.isSet(exitOption)) {
        QObject::connect(&engine, &QQmlEngine::warnings, &app, [&](const QList<QQmlError>& errors) {
            for (const auto& error : errors)
                std::fprintf(stderr, "%s\n", qPrintable(error.toString()));
            warnings = true;
        });
    }
    engine.rootContext()->setContextProperty("appearance", &appearance);
    engine.rootContext()->setContextProperty("widgetStore", &widgetStore);
    engine.rootContext()->setContextProperty("panelController", &controller);

    engine.loadFromModule("AKPT.Panel", "Panel");
    if (engine.rootObjects().isEmpty())
        return 1;
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().front());
    if (!window)
        qFatal("The Another KDE Plasma Taskbar panel root must be a Window");

    auto* layerWindow = preview ? nullptr : LayerShellQt::Window::get(window);
    QMetaObject::Connection geometryConnection;
    QTimer reconfigure;
    reconfigure.setSingleShot(true);
    auto apply = [&] {
        auto* screen = selectScreen(model.value("display").toString());
        if (!screen) {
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
        controller.configure(model, screen->geometry());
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
            layerWindow->setScope(QStringLiteral("akpt-panel"));
            layerWindow->setLayer(LayerShellQt::Window::LayerTop);
            layerWindow->setAnchors(anchorsFor(model, vertical));
            layerWindow->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityOnDemand);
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
            layerWindow->setExclusiveZone(model.value("visibility").toString() == "always" ? thickness + margin
                                                                                           : 0);
        }
        controller.attachWindow(window, layerWindow, window->size(), preview);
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
        if (next != model) {
            model = next;
            reconfigure.start(0);
        }
    });
    apply();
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
                        if (!grid->boundingRect().contains(item->mapRectToItem(grid, item->boundingRect()))) {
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
