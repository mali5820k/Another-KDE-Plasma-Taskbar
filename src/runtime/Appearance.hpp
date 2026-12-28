// SPDX-License-Identifier: MIT
#pragma once
#include <QObject>
#include <QColor>
#include <QDBusVariant>
class Appearance final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QColor accent READ accent NOTIFY changed)
public:
    explicit Appearance(QObject* parent = nullptr);
    QColor accent() const { return accent_; }
public slots:
    void settingChanged(const QString& group, const QString& key, const QDBusVariant& value);
signals:
    void changed();

private:
    QColor accent_;
};
