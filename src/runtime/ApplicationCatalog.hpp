// SPDX-License-Identifier: MIT
#pragma once

#include <QObject>
#include <QFutureWatcher>
#include <functional>
class LaunchFeedback;
#include <QTimer>
#include <QUrl>
#include "runtime/FileWatch.hpp"
#include <QVariantList>

class ApplicationCatalog final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList applications READ applications NOTIFY applicationsChanged)
    Q_PROPERTY(QStringList categories READ categories NOTIFY applicationsChanged)
  public:
    explicit ApplicationCatalog(QObject* parent = nullptr);

    Q_INVOKABLE void searchAppImage(const QString& original, const QString& folder);
    Q_INVOKABLE void cancelAppImageSearch();
    Q_INVOKABLE QVariantMap appImageInfo(uint pid) const;
    Q_INVOKABLE QVariantMap shortcutDetails(const QString& id) const;
    Q_INVOKABLE QString updateShortcut(const QString& id, const QString& revision, const QVariantMap& fields);
    Q_INVOKABLE QVariantMap createShortcut(const QVariantMap& input);
    Q_INVOKABLE QUrl iconPreview(const QString& path) const;
    Q_INVOKABLE QString localPath(const QUrl& url) const;
    Q_INVOKABLE QVariantMap taskMetadata(QString id) const;
    QVariantList applications() const;
    QVariantMap trayMetadata(QString id) const;
    bool matchesTrayExecutable(const QString& identity, const QString& executable) const;
    QStringList categories() const;
    bool launchWithCompletion(const QString& desktopId, const QString& actionId, std::function<void(bool)> done);
    Q_INVOKABLE bool launch(const QString& desktopId);
    Q_INVOKABLE bool launchAction(const QString& desktopId, const QString& actionId);
    Q_INVOKABLE void refresh();

  signals:
    void appImageSuggestions(const QVariantList& matches);
    void shortcutMissing(const QString& id);
    void applicationsChanged();
    void launchStarted(const QString& desktopId);

  private:
    struct Action {
        QString id;
        QString name;
        QString iconName;
        QString exec;
    };
    struct Entry {
        QString id;
        QString name;
        QString genericName;
        QString iconName;
        QString exec;
        QString desktopPath;
        QStringList categories;
        QStringList keywords;
        QList<Action> actions;
        bool dbusActivatable{false};
        bool terminal{false};
        QString startupClass;
        QString directory;
        bool listed = true;
        QString appImage;
        QString revision;
    };
    QFutureWatcher<QVariantList>* search_ = nullptr;
    LaunchFeedback* feedback_ = nullptr;
    FileWatch files_;
    QTimer reload_;
    QList<Entry> entries_;
    const Entry* find(const QString& desktopId) const;
};
