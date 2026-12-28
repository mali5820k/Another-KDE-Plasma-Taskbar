// SPDX-License-Identifier: MIT
#include "runtime/ProviderBridge.hpp"
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QRegularExpression>

namespace {
const auto interfaceName = "org.akpt.Provider1";
QDBusMessage request(const QString& service, const QString& method) {
    auto call = QDBusMessage::createMethodCall(service, "/Provider", interfaceName, method);
    call.setAutoStartService(false);
    return call;
}
} // namespace

ProviderBridge::ProviderBridge(QObject* p) : QObject(p) {
    timer_.setInterval(2000);
    connect(&timer_, &QTimer::timeout, this, &ProviderBridge::refresh);
    connect(&files_, &QFileSystemWatcher::directoryChanged, this, &ProviderBridge::reload);
    connect(&files_, &QFileSystemWatcher::fileChanged, this, &ProviderBridge::reload);
    reload();
}

void ProviderBridge::reload() {
    QDir dir(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/akpt/providers");
    if (!files_.files().isEmpty())
        files_.removePaths(files_.files());
    if (dir.exists() && !files_.directories().contains(dir.path()))
        files_.addPath(dir.path());
    const auto parent = QFileInfo(dir.path()).absolutePath();
    const auto root = QFileInfo(parent).absolutePath();
    if (QDir(parent).exists() && files_.directories().contains(root))
        files_.removePath(root);
    const auto closest = QDir(parent).exists() ? parent : root;
    if (QDir(closest).exists() && !files_.directories().contains(closest))
        files_.addPath(closest);
    QVariantMap next;
    static const QRegularExpression idPattern(R"(^ext\.[A-Za-z0-9_.-]{1,64}$)");
    static const QRegularExpression servicePattern(
        R"(^org\.akpt\.Provider\.[A-Za-z_][A-Za-z0-9_]*(\.[A-Za-z_][A-Za-z0-9_]*)*$)");
    for (const auto& name : dir.entryList({"*.json"}, QDir::Files | QDir::NoSymLinks)) {
        QFile file(dir.filePath(name));
        files_.addPath(file.fileName());
        if (!file.open(QIODevice::ReadOnly) || file.size() > 16384)
            continue;
        const auto m = QJsonDocument::fromJson(file.readAll()).toVariant().toMap();
        const auto id = m.value("id").toString(), service = m.value("service").toString();
        if (m.value("version", 1).toInt() != 1 || !idPattern.match(id).hasMatch() || service.size() > 255 ||
            !servicePattern.match(service).hasMatch())
            continue;
        next.insert(id, m);
    }
    if (next == manifests_)
        return;
    auto bus = QDBusConnection::sessionBus();
    for (const auto& m : std::as_const(manifests_))
        bus.disconnect(m.toMap().value("service").toString(), "/Provider", interfaceName, "Changed", this,
                       SLOT(refresh()));
    manifests_ = next;
    snapshots_.clear();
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

QStringList ProviderBridge::ids() const {
    return manifests_.keys();
}
QVariantMap ProviderBridge::data(const QString& id) const {
    return snapshots_.value(id).toMap();
}
void ProviderBridge::refresh() {
    for (auto it = manifests_.cbegin(); it != manifests_.cend(); ++it) {
        fetchAgain(it.key());
    }
}

void ProviderBridge::fetchAgain(const QString& id) {
    if (!manifests_.contains(id))
        return;
    if (pending_.contains(id)) {
        dirty_.insert(id);
        return;
    }
    pending_.insert(id);
    const auto manifest = manifests_.value(id).toMap();
    auto call = request(manifest.value("service").toString(), "Snapshot");
    auto* watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call, 1200), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, id, manifest](auto* done) {
        pending_.remove(id);
        QDBusPendingReply<QString> reply = *done;
        done->deleteLater();
        QVariantMap next;
        if (!reply.isError() && reply.value().size() < 65536)
            next = QJsonDocument::fromJson(reply.value().toUtf8()).toVariant().toMap();
        if (manifests_.value(id).toMap() == manifest && data(id) != next) {
            snapshots_[id] = next;
            emit changed();
        }
        if (dirty_.remove(id))
            fetchAgain(id);
    });
}

bool ProviderBridge::invoke(const QString& id, const QString& action, const QString& argument) {
    const auto m = manifests_.value(id).toMap();
    if (m.isEmpty() || !m.value("actions").toStringList().contains(action) || argument.size() > 1024)
        return false;
    auto call = request(m.value("service").toString(), "Invoke");
    call << action << argument;
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return false;
    auto* watcher = new QDBusPendingCallWatcher(bus.asyncCall(call, 1200), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, id](auto* done) {
        QDBusPendingReply<> reply = *done;
        if (reply.isError())
            qWarning() << id << reply.error().message();
        else
            fetchAgain(id);
        done->deleteLater();
    });
    return true;
}
