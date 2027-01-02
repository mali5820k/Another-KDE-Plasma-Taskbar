// SPDX-License-Identifier: MIT
#pragma once
#include <QDBusMessage>
#include <QTimer>
#include <QVariantList>

// Fetch only the visible level. Children may be created by AboutToShow.
class TrayMenu final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList items READ items NOTIFY changed)
    Q_PROPERTY(bool canGoBack READ canGoBack NOTIFY changed)
public:
    explicit TrayMenu(QObject* parent = nullptr);
    int showIndex(const QStringList& names) const;
    void open(const QString& service, const QString& path);
    QVariantList items() const { return items_; }
    bool canGoBack() const { return parents_.size() > 1; }
    Q_INVOKABLE void select(int index);
    Q_INVOKABLE void back();
    Q_INVOKABLE void clear();
signals:
    void changed();
    void ready();
    void failed();
    void dismissed();
    void quitRequested(const QString& owner);
private slots:
    void scheduleRefresh();

private:
    QString service_, path_;
    QList<int> parents_;
    QVariantList items_;
    QTimer refresh_;
    quint64 generation_ = 0;
    QDBusMessage request(const QString& method) const;
    void load(bool announce);
};
