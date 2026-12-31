// SPDX-License-Identifier: MIT
#include "runtime/WidgetProvider.hpp"
#include <QDir>
#include <QTextBoundaryFinder>
#include <pwd.h>
#include <unistd.h>
#include <QDateTime>
#include <QFile>
#include <QImageReader>
#include <QUrl>
#include <QTextStream>
#include <QDBusPendingReply>
#include <QDBusPendingCallWatcher>
#include <QDBusMessage>
namespace {
constexpr auto displayDevice = "/org/freedesktop/UPower/devices/DisplayDevice";
}
void WidgetProvider::refreshPower() {
    auto call = QDBusMessage::createMethodCall("org.freedesktop.UPower", displayDevice,
                                               "org.freedesktop.DBus.Properties", "GetAll");
    call.setAutoStartService(false);
    call << "org.freedesktop.UPower.Device";
    auto* w = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(call, 1500), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this](auto* done) {
        QDBusPendingReply<QVariantMap> reply = *done;
        done->deleteLater();
        auto next = reply.isError() ? QVariantMap{} : reply.value();
        if (!next.value("IsPresent").toBool() || !next.contains("Percentage"))
            next.clear();
        if (next == power_)
            return;
        power_ = next;
        refresh();
    });
}

namespace {
QString readText(const QString& path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()).trimmed() : QString{};
}
} // namespace

WidgetProvider::WidgetProvider(QObject* parent) : QObject(parent) {
    QDBusConnection::systemBus().connect("org.freedesktop.UPower", displayDevice,
                                         "org.freedesktop.DBus.Properties", "PropertiesChanged", this,
                                         SLOT(refreshPower()));
    refreshPower();
    connect(&bridge_, &ProviderBridge::invalidated, this, &WidgetProvider::providerInvalidated);
    connect(&bridge_, &ProviderBridge::registryChanged, this, &WidgetProvider::registryChanged);
    connect(&bridge_, &ProviderBridge::changed, this, [this] {
        emit extensionsChanged();
        ++revision_;
        emit changed();
    });
    // Re-align after every wakeup so startup time and delayed frames don't
    // leave the clock behind the system second. An early tick would repeat it.
    timer_.setTimerType(Qt::PreciseTimer);
    timer_.setSingleShot(true);
    const auto scheduleTick = [this] {
        timer_.start(1000 - QTime::currentTime().msec());
    };
    connect(&timer_, &QTimer::timeout, this, [this, scheduleTick, sample = false]() mutable {
        scheduleTick();
        if (sample)
            refresh();
        else {
            ++revision_;
            emit changed();
        }
        sample = !sample;
    });
    refresh();
    scheduleTick();
}

QString WidgetProvider::initials(const QString& name) {
    const auto words = name.simplified().split(' ', Qt::SkipEmptyParts);
    auto first = [](const QString& word) {
        QTextBoundaryFinder boundary(QTextBoundaryFinder::Grapheme, word);
        return word.left(boundary.toNextBoundary()).toUpper();
    };
    if (words.isEmpty())
        return "?";
    return first(words.front()) + (words.size() > 1 ? first(words.back()) : QString{});
}

QVariantMap WidgetProvider::info(const QString& plugin) const {
    if (plugin == "account") {
        // Resolve only on demand. Never copy the resolved name to a widget definition.
        static const auto account = [] {
            QByteArray buffer(65536, Qt::Uninitialized);
            passwd record{}, *result = nullptr;
            getpwuid_r(getuid(), &record, buffer.data(), buffer.size(), &result);
            const auto login = result ? QString::fromLocal8Bit(record.pw_name) : qEnvironmentVariable("USER");
            auto name = result ? QString::fromLocal8Bit(record.pw_gecos).section(',', 0, 0).simplified() : QString{};
            if (name.isEmpty())
                name = login;
            QString picture;
            for (const auto& path : {QString("/var/lib/AccountsService/icons/") + login,
                                     QDir::home().filePath(".face.icon"), QDir::home().filePath(".face")}) {
                const QFileInfo file(path);
                if (file.isFile() && file.isReadable() && QImageReader(path).canRead()) {
                    picture = QUrl::fromLocalFile(path).toString();
                    break;
                }
            }
            return QVariantMap{{"name", name}, {"login", login}, {"initials", initials(name)},
                               {"avatar", picture}, {"hasAvatar", !picture.isEmpty()}};
        }();
        return account;
    }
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
    if (!power_.isEmpty()) {
        const int percent = qBound(0, qRound(power_.value("Percentage").toDouble()), 100);
        const bool charging = power_.value("State").toInt() == 1;
        battery_ = {{"percent", percent},
                    {"text", QString::number(percent) + "%"},
                    {"toolTip", QString("%1%").arg(percent) + (charging ? " · Charging" : "")},
                    {"iconName", charging ? "battery-charging" : "battery"}};
    } else {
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
    }
    ++revision_;
    emit changed();
}

QVariantMap WidgetProvider::fields(const QString& id) const {
    if (id == "account")
        return {{"name", "string"}, {"login", "string"}, {"initials", "string"}, {"avatar", "string"}, {"hasAvatar", "boolean"}};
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

QString WidgetProvider::fieldDescription(const QString& id, const QString& key) const {
    if (id.startsWith("ext."))
        return bridge_.metadata(id).value("fieldDescriptions").toMap().value(key).toString();
    if (id == "clock")
        return key == "date" ? "Local calendar date" : "Current local time";
    if (id == "account" && key == "avatar") return "Local account picture URL";
    if (id == "account" && key == "hasAvatar") return "An account picture is available";
    if (id == "account")
        return key == "login" ? "Local login name" : key == "initials" ? "First and last initials" : "Local display name or login";
    if (key == "cpu")
        return "Processor utilization";
    if (key == "memory")
        return "Physical memory in use";
    if (key == "percent")
        return id == "battery" ? "Remaining charge" : "Processor utilization";
    if (key == "iconName")
        return "Desktop theme icon";
    return {};
}

QStringList WidgetProvider::compatibleFields(const QString& id, const QString& type) const {
    const auto schema = fields(id);
    QStringList result;
    for (auto it = schema.begin(); it != schema.end(); ++it) {
        const auto metadata = it.value().toString();
        if (type == "progress" && !metadata.startsWith("number"))
            continue;
        if (type == "icon" && (it.key() != "iconName" || metadata != "string"))
            continue;
        result.append(it.key());
    }
    return result;
}
