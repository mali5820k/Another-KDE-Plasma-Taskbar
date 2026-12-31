// SPDX-License-Identifier: MIT
#pragma once

#include <QObject>
#include <QStringList>

// This is a desktop preference, independent of panel drafts and shared presets.
class PlasmaBanners final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString position READ position NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QStringList positions READ positions CONSTANT)
  public:
    using QObject::QObject;
    QString position() const { return position_; }
    QString error() const { return error_; }
    bool busy() const { return busy_; }
    QStringList positions() const;
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void apply(const QString& position);
  signals:
    void changed();
  private:
    void run(bool write, const QString& requested);
    QString position_, error_;
    bool busy_ = false;
};
