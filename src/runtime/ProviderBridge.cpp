// SPDX-License-Identifier: MIT
#include "runtime/ProviderBridge.hpp"
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonValue>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

namespace {
QString registrations() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/akpt/providers";
}
QString disabledPath(const QString& id) { return registrations() + "/.disabled-" + id; }
const auto interfaceName = "org.akpt.Provider1";
QDBusMessage request(const QString& service, const QString& method) {
    auto call = QDBusMessage::createMethodCall(service, "/Provider", interfaceName, method);
    call.setAutoStartService(false);
    return call;
}
} // namespace

ProviderBridge::ProviderBridge(QObject* p) : QObject(p) {
    owners_.setConnection(QDBusConnection::sessionBus());
    connect(&owners_, &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](const QString& service, const QString&, const QString& owner) {
                for (const auto& id : ids()) {
                    if (metadata(id).value("service") != service)
                        continue;
                    epochs_[id] = ++serial_;
                    emit invalidated(id);
                    if (snapshots_.remove(id))
                        emit changed();
                    if (!owner.isEmpty())
                        fetchAgain(id);
                }
            });
    timer_.setInterval(2000);
    connect(&timer_, &QTimer::timeout, this, [this] {
        for (const auto& id : ids())
            if (!metadata(id).value("eventDriven").toBool() || !snapshots_.contains(id))
                fetchAgain(id);
    });
    files_.observe([this] { reload(); });
    reload();
}

void ProviderBridge::reload() {
    QDir dir(registrations());
    QSet<QString> paths;
    const auto parent = QFileInfo(dir.path()).absolutePath();
    if (dir.exists())
        paths.insert(dir.path());
    else
        paths.insert(QDir(parent).exists() ? parent : QFileInfo(parent).absolutePath());
    QVariantMap next, discovered;
    QSet<QString> conflicts;
    static const QRegularExpression idPattern(R"(^ext\.[A-Za-z0-9_.-]{1,64}$)");
    static const QRegularExpression servicePattern(
        R"(^org\.akpt\.Provider\.[A-Za-z_][A-Za-z0-9_]*(\.[A-Za-z_][A-Za-z0-9_]*)*$)");
    for (const auto& name : dir.entryList({"*.json"}, QDir::Files | QDir::NoSymLinks)) {
        QFile file(dir.filePath(name));
        paths.insert(file.fileName());
        if (!file.open(QIODevice::ReadOnly) || file.size() > 16384)
            continue;
        auto m = QJsonDocument::fromJson(file.read(16385)).toVariant().toMap();
        const auto id = m.value("id").toString(), service = m.value("service").toString();
        if (!idPattern.match(id).hasMatch())
            continue;
        if (discovered.contains(id))
            conflicts.insert(id);
        m["origin"] = file.fileName();
        QString issue;
        if (QJsonValue::fromVariant(m.value("version", 1)).toInt(-1) != 1)
            issue = "Unsupported provider API";
        else if (service.size() > 255 || !servicePattern.match(service).hasMatch() ||
                 (m.contains("fields") && m.value("fields").typeId() != QMetaType::QVariantMap) ||
                 (m.contains("actions") && m.value("actions").typeId() != QMetaType::QVariantList))
            issue = "Invalid registration";
        for (const auto& action : m.value("actions").toList())
            if (action.typeId() != QMetaType::QString || action.toString().isEmpty())
                issue = "Invalid action";
        for (const auto& field : m.value("fields").toMap())
            if (field.typeId() != QMetaType::QString)
                issue = "Invalid field type";
        if ((m.contains("argumentTypes") && m.value("argumentTypes").typeId() != QMetaType::QVariantMap) ||
            (m.contains("eventDriven") && m.value("eventDriven").typeId() != QMetaType::Bool))
            issue = "Invalid provider metadata";
        const auto args = m.value("argumentTypes").toMap();
        for (auto it = args.cbegin(); it != args.cend(); ++it) {
            if (!m.value("actions").toStringList().contains(it.key()) ||
                !QStringList{"none", "string", "boolean", "integer"}.contains(it->toString()))
                issue = "Invalid action argument type";
        }
        m["issue"] = issue;
        discovered.insert(id, m);
    }
    for (auto it = discovered.begin(); it != discovered.end(); ++it) {
        auto m = it->toMap();
        if (conflicts.contains(it.key()))
            m["issue"] = "Duplicate provider ID";
        const QFileInfo disabled(disabledPath(it.key()));
        if (m.value("issue").toString().isEmpty() && !disabled.exists() && !disabled.isSymLink())
            next.insert(it.key(), m);
        it.value() = m;
    }
    files_.setPaths(paths);
    if (discovered == discovered_ && next == manifests_)
        return;
    discovered_ = discovered;
    auto bus = QDBusConnection::sessionBus();
    for (const auto& m : std::as_const(manifests_))
        bus.disconnect(m.toMap().value("service").toString(), "/Provider", interfaceName, "Changed", this,
                       SLOT(refresh()));
    for (const auto& id : ids()) {
        if (next.value(id) != manifests_.value(id)) {
            epochs_.remove(id);
            emit invalidated(id);
            snapshots_.remove(id);
            dirty_.remove(id);
        }
    }
    manifests_ = next;
    QStringList services;
    for (const auto& id : ids()) {
        if (!epochs_.contains(id))
            epochs_[id] = ++serial_;
        services.append(metadata(id).value("service").toString());
    }
    services.removeDuplicates();
    owners_.setWatchedServices(services);
    for (const auto& m : std::as_const(manifests_))
        bus.connect(m.toMap().value("service").toString(), "/Provider", interfaceName, "Changed", this,
                    SLOT(refresh()));
    if (manifests_.isEmpty())
        timer_.stop();
    else
        timer_.start();
    emit registryChanged();
    emit changed();
    refresh();
}

QStringList ProviderBridge::ids() const { return manifests_.keys(); }
QVariantMap ProviderBridge::data(const QString& id) const { return snapshots_.value(id).toMap(); }
void ProviderBridge::refresh() {
    for (auto it = manifests_.cbegin(); it != manifests_.cend(); ++it) {
        fetchAgain(it.key());
    }
}

void ProviderBridge::fetchAgain(const QString& id) {
    if (!manifests_.contains(id))
        return;
    // Collapse bursts of Changed signals into one follow-up snapshot. The
    // epoch check below prevents a reply from a previous owner being published.
    if (pending_.contains(id)) {
        dirty_.insert(id);
        return;
    }
    pending_.insert(id);
    const auto epoch = epochs_.value(id);
    const auto manifest = manifests_.value(id).toMap();
    auto call = request(manifest.value("service").toString(), "Snapshot");
    auto* watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call, 1200), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, id, epoch](auto* done) {
        pending_.remove(id);
        QDBusPendingReply<QString> reply = *done;
        done->deleteLater();
        QVariantMap next;
        const auto json = !reply.isError() && reply.value().size() < 65536
                              ? QJsonDocument::fromJson(reply.value().toUtf8())
                              : QJsonDocument();
        next = json.toVariant().toMap();
        const auto fields = metadata(id).value("fields").toMap();
        for (auto field = fields.cbegin(); field != fields.cend(); ++field) {
            const auto value = QJsonValue::fromVariant(next.value(field.key()));
            const auto type = field->toString();
            if ((type == "string" && !value.isString()) || (type.startsWith("number") && !value.isDouble()) ||
                (type == "boolean" && !value.isBool()))
                next.remove(field.key());
        }
        if (epochs_.value(id) == epoch && (data(id) != next || snapshots_.contains(id) != json.isObject())) {
            if (json.isObject())
                snapshots_[id] = next;
            else
                snapshots_.remove(id);
            emit changed();
        }
        if (dirty_.remove(id))
            fetchAgain(id);
    });
}

bool ProviderBridge::invoke(const QString& id, const QString& action, const QString& argument,
                std::function<void(bool)> completion) {
    const auto m = manifests_.value(id).toMap();
    if (!snapshots_.contains(id) || m.isEmpty() || !m.value("actions").toStringList().contains(action) ||
        argument.size() > 1024)
        return false;
    const auto type = m.value("argumentTypes").toMap().value(action, "string").toString();
    bool numeric = false;
    const int integer = argument.toInt(&numeric);
    if ((type == "none" && !argument.isEmpty()) ||
        (type == "boolean" && argument != "true" && argument != "false") ||
        (type == "integer" && (!numeric || QString::number(integer) != argument)))
        return false;
    auto call = request(m.value("service").toString(), "Invoke");
    call << action << argument;
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return false;
    auto* watcher = new QDBusPendingCallWatcher(bus.asyncCall(call, 1200), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, id, epoch = epochs_.value(id), completion = std::move(completion)](auto* done) {
        QDBusPendingReply<> reply = *done;
        const bool current = epochs_.value(id) == epoch;
        if (completion)
            completion(current && !reply.isError());
        if (!current)
            return done->deleteLater();
        if (reply.isError())
            qWarning() << id << reply.error().message();
        else
            fetchAgain(id);
        done->deleteLater();
    });
    return true;
}

QVariantList ProviderBridge::extensions() const {
    QVariantList result;
    for (auto it = discovered_.cbegin(); it != discovered_.cend(); ++it) {
        auto info = it->toMap();
        info["enabled"] = manifests_.contains(it.key());
        info["online"] = snapshots_.contains(it.key());
        result.append(info);
    }
    return result;
}

bool ProviderBridge::setEnabled(const QString& id, bool enabled) {
    if (!discovered_.contains(id) || !discovered_.value(id).toMap().value("issue").toString().isEmpty())
        return false;
    const auto path = disabledPath(id);
    if (enabled) {
        if (QFileInfo::exists(path) && !QFile::remove(path))
            return false;
    } else {
        QSaveFile marker(path);
        if (QFileInfo(path).isSymLink() || !marker.open(QIODevice::WriteOnly) || !marker.commit())
            return false;
    }
    reload();
    return manifests_.contains(id) == enabled;
}
