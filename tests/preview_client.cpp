// SPDX-License-Identifier: MIT
// Separate Wayland clients give the hover test ten independent task identities.
#include <QGuiApplication>
#include <QQuickWindow>
#include <QTimer>
#include <QIcon>

int main(int argc, char** argv) {
    QGuiApplication app(argc, argv);
    if (argc > 2 || qEnvironmentVariable("WAYLAND_DISPLAY") != "akpt-test")
        return 1;
    const int index = argc == 1 ? -4 : QString::fromUtf8(argv[1]).toInt();
    if (argc == 1)
        QTimer::singleShot(8000, &app, &QCoreApplication::quit);
    app.setDesktopFileName(index == -1 ? QStringLiteral("org.akpt.Probe") : "org.akpt.PreviewFixture" + QString::number(qMin(index, 10)));
    QQuickWindow window;
    window.setTitle("Preview fixture " + QString::number(index));
    window.resize(320, 180);
    window.setColor(QColor::fromHsv(30 * qMax(0, index), 210, 240));
    if (index == -2) {
        window.setFlag(Qt::FramelessWindowHint);
        auto report = [&] {
            printf("%d %d\n", window.width(), window.height());
            fflush(stdout);
        };
        QObject::connect(&window, &QWindow::heightChanged, &window, report);
        window.showMaximized();
        QTimer::singleShot(15000, &app, &QCoreApplication::quit);
        return app.exec();
    }
    if (index == -4) {
        QPixmap logo(64, 64);
        logo.fill(QColor("#b136af"));
        window.setIcon(QIcon(logo));
    }
    window.show();
    QTimer pulse;
    QObject::connect(&pulse, &QTimer::timeout, &window, [&] {
        window.setColor(window.color().value() > 200 ? QColor("#1bb897") : QColor("#e97742"));
    });
    pulse.start(320);
    return app.exec();
}
