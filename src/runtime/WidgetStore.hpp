// SPDX-License-Identifier: MIT
#pragma once
#include <QObject>
#include <QUrl>
#include <QFileSystemWatcher>
#include <QVariantMap>
class WidgetStore final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY changed)
    Q_PROPERTY(int revision READ revision NOTIFY filesChanged)
    Q_PROPERTY(QStringList ids READ ids NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QVariantMap document READ document NOTIFY changed)
public:
    explicit WidgetStore(QObject* parent = nullptr);
    bool canUndo() const { return !undo_.isEmpty(); }
    bool canRedo() const { return !redo_.isEmpty(); }
    int revision() const { return revision_; }
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE bool moveNode(const QString& path, int delta);
    QStringList ids() const;
    QString error() const { return error_; }
    QVariantMap document() const { return document_; }
    Q_INVOKABLE QVariantMap load(const QString& id) const;
    Q_INVOKABLE bool select(const QString& id);
    Q_INVOKABLE bool create(const QString& id);
    Q_INVOKABLE bool save();
    Q_INVOKABLE bool importWidget(const QUrl& url, const QString& newId);
    Q_INVOKABLE bool exportWidget(const QUrl& url);
    Q_INVOKABLE bool setNode(const QString& path, const QVariantMap& properties);
    Q_INVOKABLE bool addNode(const QString& path, const QString& type);
    Q_INVOKABLE bool removeNode(const QString& path);
    Q_INVOKABLE QVariantMap node(const QString& path) const;
    Q_INVOKABLE QVariantList tree() const;
    static bool validate(const QVariantMap& doc, QString* error = nullptr);
signals:
    void changed();
    void filesChanged();

private:
    QList<QVariantMap> undo_, redo_;
    QFileSystemWatcher files_;
    int revision_ = 0;
    void watch();
    void commit(const QVariantMap& next);
    QVariantMap document_, saved_;
    bool write(const QString& path);
    QString error_;
    QString directory() const;
    bool fail(const QString& s);
    bool mutate(const QString& path, const QVariantMap&, bool remove, bool add, int delta = 0);
};
