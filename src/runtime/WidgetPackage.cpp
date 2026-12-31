// SPDX-License-Identifier: MIT
#include "runtime/WidgetStore.hpp"
#include <QBuffer>
#include <QCryptographicHash>
#include <QDir>
#include <QImageReader>
#include <QJsonDocument>
#include <QLockFile>
#include <QRegularExpression>
#include <QSaveFile>

namespace {
constexpr int MiB = 1024 * 1024;
QString digest(const QByteArray& bytes) {
    return QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}
QByteArray readFile(const QString& path, int limit) {
    QFileInfo info(path);
    QFile f(path);
    if (info.isSymLink() || !info.isFile() || info.size() > limit || !f.open(QIODevice::ReadOnly))
        return {};
    auto bytes = f.read(limit + 1);
    return bytes.size() <= limit ? bytes : QByteArray{};
}
QString documentDigest(const QVariantMap& doc) {
    return digest(QJsonDocument::fromVariant(doc).toJson(QJsonDocument::Compact));
}
bool local(const QUrl& url) {
    return url.isLocalFile() && url.host().isEmpty() && QDir::isAbsolutePath(url.toLocalFile());
}
// All incoming images are validated before any file is written. No package
// member name is ever used as an installation path.
struct Package {
    QVariantMap doc, encoded;
    QMap<QString, QByteArray> images;
    QStringList providers, actions;
    QString folder, destination;
    int nodes = 0;
    bool exporting = false;
    qint64 total = 0, pixels = 0;
    QSet<QString> used;
    bool image(QVariantMap& node, const QString& key) {
        const QString src = node.value(key).toString();
        if (src.isEmpty())
            return true;
        if (key == "source" && node.value("type") != "image")
            return false;
        QByteArray bytes;
        if (exporting) {
            if (!local(QUrl(src)))
                return false;
            bytes = readFile(QUrl(src).toLocalFile(), 2 * MiB);
        } else {
            static const QRegularExpression valid(R"(^assets/[a-zA-Z0-9_-]{1,80}\.(png|jpeg|jpg|gif)\z)");
            if (!valid.match(src).hasMatch())
                return false;
            used.insert(src);
            if (folder.isEmpty()) {
                if (encoded.value(src).typeId() != QMetaType::QString)
                    return false;
                bytes = QByteArray::fromBase64(encoded.value(src).toString().toLatin1(),
                                               QByteArray::AbortOnBase64DecodingErrors);
            } else {
                bytes = readFile(folder + "/" + src, 2 * MiB);
            }
        }
        if (bytes.isEmpty() || bytes.size() > 2 * MiB || (total += bytes.size()) > 8 * MiB)
            return false;
        const auto format = bytes.startsWith("\x89PNG\r\n\x1a\n") ? "png"
                            : bytes.startsWith("GIF87a") || bytes.startsWith("GIF89a") ? "gif"
                            : bytes.startsWith("\xff\xd8\xff")    ? "jpeg"
                                                                  : "";
        if (!*format)
            return false;
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::ReadOnly);
        QImageReader reader(&buffer, format);
        reader.setAutoDetectImageFormat(false);
        const auto size = reader.size();
        const int frames = reader.supportsAnimation() ? reader.imageCount() : 1;
        if (size.isEmpty() || size.width() > 4096 || size.height() > 4096 || frames < 1 || frames > 240 ||
            (pixels += qint64(size.width()) * size.height() * frames) > 16000000)
            return false;
        for (int i = 0; i < frames; ++i)
            if (reader.read().isNull())
                return false;
        const auto name = digest(bytes) + "." + format;
        images.insert(name, bytes);
        if (images.size() > 32)
            return false;
        node[key] =
            exporting ? "assets/" + name : QUrl::fromLocalFile(destination + "/" + name).toString();
        return true;
    }
    bool visit(QVariantMap& node, int depth = 0) {
        if (depth > 12 || ++nodes > 128 || !image(node, "source") || !image(node, "backgroundImage"))
            return false;
        for (const auto key : {"exec", "command", "script", "shell", "executable", "library"})
            if (node.contains(key))
                return false;
        for (const auto key : {"provider", "actionProvider"}) {
            const auto provider = node.value(key).toString();
            if (!provider.isEmpty() && !providers.contains(provider))
                providers.append(provider);
        }
        const auto action = node.value("action").toString();
        if (action == "sequence") {
            for (const auto& item : node.value("sequence").toMap().value("steps").toList()) {
                const auto step = item.toMap();
                const auto provider = step.value("provider").toString();
                if (!provider.isEmpty() && !providers.contains(provider))
                    providers.append(provider);
                const auto kind = step.value("kind").toString();
                if (kind == "launch" || kind == "provider")
                    actions.append("Run once · " + (provider.isEmpty() ? kind : provider) + " · " +
                                   step.value("target").toString());
            }
        }
        if (action == "launch" || action == "provider")
            actions.append(action + " · " + node.value("target").toString());
        if (node.contains("children")) {
            if (node.value("children").typeId() != QMetaType::QVariantList)
                return false;
            auto children = node.value("children").toList();
            for (auto& child : children) {
                auto next = child.toMap();
                if (!visit(next, depth + 1))
                    return false;
                child = next;
            }
            node["children"] = children;
        }
        return true;
    }
    QString parse(const QUrl& url) {
        if (!local(url))
            return "Choose a local package or widget directory";
        const auto path = url.toLocalFile();
        if (QFileInfo(path).isDir()) {
            folder = path;
            if (QFileInfo(path).isSymLink() || QFileInfo(path + "/assets").isSymLink())
                return "Linked package directories are unsupported";
            doc = QJsonDocument::fromJson(readFile(path + "/widget.json", 256 * 1024)).toVariant().toMap();
        } else {
            const auto envelope = QJsonDocument::fromJson(readFile(path, 12 * MiB)).toVariant().toMap();
            if (envelope.size() != 3 || QJsonValue::fromVariant(envelope.value("akptWidget")).toInt() != 1 ||
                envelope.value("assets").typeId() != QMetaType::QVariantMap)
                return "Invalid or unsupported widget package";
            encoded = envelope.value("assets").toMap();
            doc = envelope.value("widget").toMap();
        }
        if (encoded.size() > 32 || QJsonDocument::fromVariant(doc).toJson().size() > 256 * 1024)
            return "Package exceeds widget or image limits";
        for (const auto& key : doc.keys())
            if (!QStringList{"id", "version", "metadata", "root"}.contains(key))
                return "Unknown widget document field";
        if (doc.contains("metadata") && doc.value("metadata").typeId() != QMetaType::QVariantMap)
            return "Invalid package metadata";
        const auto meta = doc.value("metadata").toMap();
        for (const auto key : {"name", "author", "version", "license", "description"})
            if (meta.contains(key) &&
                (meta.value(key).typeId() != QMetaType::QString || meta.value(key).toString().size() > 512))
                return "Invalid package metadata";
        auto root = doc.value("root").toMap();
        if (!visit(root) || (!folder.isEmpty() ? used.size() > 32 : used.size() != encoded.size()))
            return "Invalid, missing, unused or oversized image. Use PNG, GIF or JPEG under assets/";
        doc["root"] = root;
        QString why;
        if (!WidgetStore::validate(doc, &why))
            return why;
        if (QJsonDocument::fromVariant(doc).toJson().size() > 256 * 1024)
            return "Installed widget exceeds 256 KiB";
        return {};
    }
};
} // namespace
QVariantMap WidgetStore::reviewPackage(const QUrl& url) {
    Package pkg;
    pkg.destination = directory() + "/assets";
    auto reason = pkg.parse(url);
    const auto id = pkg.doc.value("id").toString();
    if (reason.isEmpty() && !factory(id).isEmpty())
        reason = "Choose a unique ID outside the built-in widgets";
    if (!reason.isEmpty()) {
        fail(reason);
        return {};
    }
    const auto old = load(id);
    if (old.isEmpty() && QFileInfo::exists(directory() + "/" + id + ".json")) {
        fail("An unreadable definition already occupies this ID");
        return {};
    }
    error_.clear();
    return {{"id", id},
            {"metadata", pkg.doc.value("metadata").toMap()},
            {"providers", pkg.providers},
            {"actions", pkg.actions},
            {"images", pkg.images.size()},
            {"update", !old.isEmpty()},
            {"token", documentDigest(old) + documentDigest(pkg.doc)}};
}
bool WidgetStore::installPackage(const QUrl& url, const QString& token) {
    Package pkg;
    pkg.destination = directory() + "/assets";
    const auto reason = pkg.parse(url);
    if (!reason.isEmpty())
        return fail(reason);
    const auto id = pkg.doc.value("id").toString();
    const auto old = load(id);
    if (!factory(id).isEmpty() || token != documentDigest(old) + documentDigest(pkg.doc))
        return fail("The package or installed widget changed. Review it again.");
    if (!pkg.images.isEmpty() && (QFileInfo(pkg.destination).isSymLink() || !QDir().mkpath(pkg.destination)))
        return fail("Cannot create widget asset directory");
    for (auto it = pkg.images.cbegin(); it != pkg.images.cend(); ++it) {
        const auto path = pkg.destination + "/" + it.key();
        if (QFileInfo(path).isSymLink())
            return fail("Linked assets are unsupported");
        if (readFile(path, 2 * MiB) == it.value())
            continue;
        QSaveFile f(path);
        if (!f.open(QIODevice::WriteOnly) || f.write(it.value()) != it.value().size() || !f.commit())
            return fail("Could not install an image");
    }
    // The normal locked, compare-before-write save is the single activation point.
    return saveDocument(pkg.doc, old, SaveMode::ReplaceDraft);
}
bool WidgetStore::exportPackage(const QUrl& url, const QString& id, const QVariantMap& root) {
    if (!local(url) || !url.toLocalFile().endsWith(".akptwidget") || QFileInfo::exists(url.toLocalFile()) ||
        QFileInfo(url.toLocalFile()).isSymLink())
        return fail("Choose a new local .akptwidget filename");
    Package pkg;
    pkg.exporting = true;
    pkg.doc = load(id);
    const auto metadata = pkg.doc.value("metadata").toMap();
    pkg.doc = {{"id", id}, {"version", 1}};
    if (!metadata.isEmpty())
        pkg.doc["metadata"] = metadata;
    pkg.doc["root"] = root;
    QString reason;
    if (!validate(pkg.doc, &reason))
        return fail(reason);
    auto portable = root;
    if (!pkg.visit(portable))
        return fail("Use local PNG, GIF or JPEG images within the package limits");
    pkg.doc["root"] = portable;
    for (auto it = pkg.images.cbegin(); it != pkg.images.cend(); ++it)
        pkg.encoded["assets/" + it.key()] = QString::fromLatin1(it.value().toBase64());
    QVariantMap envelope{{"akptWidget", 1}, {"widget", pkg.doc}, {"assets", pkg.encoded}};
    const auto data = QJsonDocument::fromVariant(envelope).toJson(QJsonDocument::Compact);
    QSaveFile out(url.toLocalFile());
    if (data.size() > 12 * MiB || QJsonDocument::fromVariant(pkg.doc).toJson().size() > 256 * 1024 ||
        !out.open(QIODevice::WriteOnly) || out.write(data) != data.size() || !out.commit())
        return fail("Cannot write package or package exceeds size limits");
    error_.clear();
    return true;
}
bool WidgetStore::uninstall(const QString& id, const QVariantMap& expected) {
    if (expected.isEmpty() || !factory(id).isEmpty() || expected.value("id") != id || !validate(expected))
        return fail("Select an installed custom widget");
    const auto path = directory() + "/" + id + ".json";
    QLockFile lock(path + ".lock");
    if (!lock.tryLock(100) || load(id) != expected || !QFile::remove(path))
        return fail("Widget changed or could not be removed");
    lastGood_.remove(id);
    watch();
    ++revision_;
    emit filesChanged();
    emit changed();
    return true;
}
