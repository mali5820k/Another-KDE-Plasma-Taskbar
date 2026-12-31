// SPDX-License-Identifier: MIT
#pragma once
#include <QObject>
#include <QTimer>
#include <QVariantMap>
#include <functional>

// One pending review or run per panel. The runner has no D-Bus export.
class ActionSequence final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QStringList review READ review NOTIFY changed)
    Q_PROPERTY(bool running READ running NOTIFY changed)
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
  public:
    using Completion = std::function<void(bool)>;
    using Dispatch = std::function<bool(const QVariantMap&, Completion)>;
    using Read = std::function<QVariant(const QString&, const QString&)>;
    ActionSequence(Dispatch dispatch, Read read);
    static QString validate(const QVariantMap& sequence);
    QString status() const { return status_; }
    QStringList review() const { return review_; }
    bool running() const { return running_; }
    bool ready() const { return ready_; }
    Q_INVOKABLE bool prepare(const QVariantMap& sequence);
    Q_INVOKABLE void runOnce();
    Q_INVOKABLE void cancel();
    void refresh();
    void invalidateProvider(const QString& id);
  signals:
    void changed();
  private:
    void advance();
    void finish(const QString& result);
    void complete(bool ok);
    bool matches() const;
    Dispatch dispatch_;
    Read read_;
    QTimer timer_;
    QVariantList steps_;
    QStringList review_;
    QString status_;
    int index_ = 0;
    quint64 generation_ = 0;
    bool ready_ = false, running_ = false, waiting_ = false;
};
