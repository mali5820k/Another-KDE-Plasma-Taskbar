#include "manager/ManagerBridge.hpp"
#include <QGuiApplication>
#include <QQuickWindow>
#include "runtime/RuntimeIdentity.hpp"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QTimer>
#include "runtime/WidgetStore.hpp"
#include "runtime/Appearance.hpp"
#include "runtime/WidgetProvider.hpp"
#include <QQmlApplicationEngine>
#include <QQmlError>
#include <cstdio>
#include <QQmlContext>
int main(int argc, char** argv) {
    QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("Another KDE Plasma Taskbar Manager"));
    app.setDesktopFileName("org.akpt.Manager");
    const auto args = app.arguments();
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
    ManagerBridge bridge;
    WidgetStore widgetStore;
    WidgetProvider previewProvider;
    Appearance appearance;
    bool warnings = false;
    QQmlApplicationEngine engine;
    if (app.arguments().contains("--smoke-test")) {
        QObject::connect(&engine, &QQmlEngine::warnings, &app, [&](const QList<QQmlError>& errors) {
            for (const auto& error : errors)
                std::fprintf(stderr, "%s\n", qPrintable(error.toString()));
            warnings = true;
        });
    }
    engine.rootContext()->setContextProperty("appearance", &appearance);
    engine.rootContext()->setContextProperty("manager", &bridge);
    engine.rootContext()->setContextProperty("widgetStore", &widgetStore);
    engine.rootContext()->setContextProperty("previewProvider", &previewProvider);
    engine.loadFromModule("AKPT.Manager", "Main");
    if (engine.rootObjects().isEmpty())
        return 1;
    if (app.arguments().contains("--smoke-test"))
        QTimer::singleShot(300, &app, [&] {
            int rendered = 0;
            for (auto* window : app.topLevelWindows()) {
                auto* quick = qobject_cast<QQuickWindow*>(window);
                if (quick && quick->isVisible() && !quick->grabWindow().isNull())
                    ++rendered;
            }
            if (rendered < (app.arguments().contains("--widget-studio") ? 2 : 1)) {
                std::fprintf(stderr, "Missing manager or Studio frame\n");
                warnings = true;
            }
            app.quit();
        });
    const int result = app.exec();
    return warnings ? 2 : result;
}
