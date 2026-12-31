// SPDX-License-Identifier: MIT
#include "runtime/WidgetProvider.hpp"
#include <QCoreApplication>
#include <cstdlib>

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    WidgetProvider provider;
    if (provider.info("account").value("name").toString().isEmpty() ||
        WidgetProvider::initials("  Ruby   Mae Diaz ") != "RD" || WidgetProvider::initials("alex") != "A" ||
        WidgetProvider::initials("Émile Zola") != "ÉZ" || WidgetProvider::initials("") != "?")
        return EXIT_FAILURE;
    const auto monitor = provider.info("org.akpt.systemmonitor");
    if (!monitor.value("text").toString().contains("CPU") || !monitor.contains("toolTip"))
        return EXIT_FAILURE;
    const auto battery = provider.info("org.akpt.battery");
    if (battery.value("text").toString().isEmpty() || battery.value("iconName").toString().isEmpty())
        return EXIT_FAILURE;
    if (provider.info("org.example.unknown").value("text").toString() != "Widget")
        return EXIT_FAILURE;
    const auto numeric = provider.compatibleFields("system", "progress");
    if (!numeric.contains("cpu") || numeric.contains("text") ||
        !provider.compatibleFields("clock", "icon").isEmpty() ||
        provider.fieldDescription("clock", "date").isEmpty())
        return EXIT_FAILURE;
    return EXIT_SUCCESS;
}
