// SPDX-License-Identifier: MIT
#pragma once

#include <QObject>
#include <QVariantList>

class ApplicationCatalog final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList applications READ applications NOTIFY applicationsChanged)
    Q_PROPERTY(QStringList categories READ categories NOTIFY applicationsChanged)
public:
    explicit ApplicationCatalog(QObject* parent=nullptr);

    QVariantList applications() const;
    QVariantMap taskMetadata(QString id) const;
    QStringList categories() const;
    Q_INVOKABLE bool launch(const QString& desktopId);
    Q_INVOKABLE bool launchAction(const QString& desktopId,const QString& actionId);
    Q_INVOKABLE void refresh();

signals:
    void applicationsChanged();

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
    };
    QList<Entry> entries_;
    const Entry* find(const QString& desktopId) const;
};
