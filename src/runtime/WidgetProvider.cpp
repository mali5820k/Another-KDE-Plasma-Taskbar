// SPDX-License-Identifier: MIT
#include "runtime/WidgetProvider.hpp"
#include <QDir>
#include <QDateTime>
#include <QFile>
#include <QTextStream>

namespace {
QString readText(const QString& path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()).trimmed() : QString{};
}
} // namespace

WidgetProvider::WidgetProvider(QObject* parent) : QObject(parent) {
    connect(&bridge_, &ProviderBridge::registryChanged, this, &WidgetProvider::registryChanged);
    connect(&bridge_, &ProviderBridge::changed, this, [this] {
        ++revision_;
        emit changed();
    });
    timer_.setInterval(1000);
    connect(&timer_, &QTimer::timeout, this, [this, sample = false]() mutable {
        if (sample)
            refresh();
        else {
            ++revision_;
            emit changed();
        }
        sample = !sample;
    });
    refresh();
    timer_.start();
}

QVariantMap WidgetProvider::info(const QString& plugin) const {
    if (plugin.startsWith("ext."))
        return bridge_.data(plugin);
    if (plugin == "clock" || plugin == "org.akpt.clock") {
        auto now = QDateTime::currentDateTime();
        return {{"text", now.toString("h:mm AP")}, {"date", now.toString("ddd, MMM d")}};
    }
    if (plugin == "system" || plugin == "org.akpt.systemmonitor")
        return systemMonitor_;
    if (plugin == "battery" || plugin == "org.akpt.battery")
        return battery_;
    return {{"text", "Widget"},
            {"toolTip", plugin.isEmpty() ? "Unconfigured widget" : plugin},
            {"iconName", "applications-system"}};
}

void WidgetProvider::refresh() {
    QFile stat("/proc/stat");
    quint64 total = 0, idle = 0;
    if (stat.open(QIODevice::ReadOnly)) {
        const auto fields = QString::fromUtf8(stat.readLine()).simplified().split(' ');
        for (int i = 1; i < fields.size() && i <= 8; ++i)
            total += fields[i].toULongLong();
        if (fields.size() > 4)
            idle = fields[4].toULongLong() + (fields.size() > 5 ? fields[5].toULongLong() : 0);
    }
    int cpu = 0;
    const auto totalDelta = total - previousTotal_, idleDelta = idle - previousIdle_;
    if (previousTotal_ && total >= previousTotal_ && idle >= previousIdle_ && totalDelta &&
        idleDelta <= totalDelta)
        cpu = qRound(100.0 * double(totalDelta - idleDelta) / double(totalDelta));
    previousTotal_ = total;
    previousIdle_ = idle;
    quint64 memoryTotal = 0, memoryAvailable = 0;
    QFile mem("/proc/meminfo");
    if (mem.open(QIODevice::ReadOnly))
        while (true) {
            const auto line = QString::fromUtf8(mem.readLine());
            if (line.isEmpty())
                break;
            if (line.startsWith("MemTotal:"))
                memoryTotal = line.section(' ', 1, 1, QString::SectionSkipEmpty).toULongLong();
            else if (line.startsWith("MemAvailable:"))
                memoryAvailable = line.section(' ', 1, 1, QString::SectionSkipEmpty).toULongLong();
        }
    const int memory =
        memoryTotal ? qRound(100.0 * double(memoryTotal - memoryAvailable) / double(memoryTotal)) : 0;
    systemMonitor_ = {{"cpu", cpu},
                      {"memory", memory},
                      {"percent", cpu},
                      {"text", QString("CPU %1%  RAM %2%").arg(cpu).arg(memory)},
                      {"toolTip", QString("Processor usage: %1%\nMemory usage: %2%").arg(cpu).arg(memory)},
                      {"iconName", "utilities-system-monitor"}};

    battery_ = {{"text", "AC"}, {"toolTip", "No battery detected"}, {"iconName", "battery-missing"}};
    QDir supplies("/sys/class/power_supply");
    for (const auto& name : supplies.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        if (readText(supplies.filePath(name + "/type")) == "Battery") {
            const int capacity = readText(supplies.filePath(name + "/capacity")).toInt();
            const auto status = readText(supplies.filePath(name + "/status"));
            battery_ = {{"percent", capacity},
                        {"text", QString("%1%").arg(capacity)},
                        {"toolTip", QString("Battery: %1%\n%2").arg(capacity).arg(status)},
                        {"iconName", status == "Charging" ? "battery-charging" : "battery"}};
            break;
        }
    ++revision_;
    emit changed();
}

QVariantMap WidgetProvider::fields(const QString& id) const {
    if (id == "clock")
        return {{"text", "string"}, {"date", "string"}};
    if (id == "system" || id == "battery") {
        QVariantMap fields{
            {"percent", "number (%)"}, {"text", "string"}, {"iconName", "string"}, {"toolTip", "string"}};
        if (id == "system") {
            fields["cpu"] = "number (%)";
            fields["memory"] = "number (%)";
        }
        return fields;
    }
    return bridge_.metadata(id).value("fields").toMap();
}
