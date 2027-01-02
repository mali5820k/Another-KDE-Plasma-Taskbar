// SPDX-License-Identifier: MIT
#pragma once

#include <QObject>
#include <QStringList>

// This is a desktop preference, independent of panel drafts and Apply.
class LauncherShortcut final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(QString current READ current NOTIFY changed)
    Q_PROPERTY(bool conflict READ conflict NOTIFY changed)

  public:
    explicit LauncherShortcut(QObject* parent = nullptr);
    bool busy() const { return busy_; }
    QString message() const { return message_; }
    QString current() const { return current_; }
    bool conflict() const { return !owner_.isEmpty(); }
    static int runInstaller(bool restore);
    Q_INVOKABLE void refresh();
    Q_INVOKABLE QString label(int key) const;
    Q_INVOKABLE void configure(int key);
    Q_INVOKABLE void reassign();
    Q_INVOKABLE void cancel();

  signals:
    void changed();
    void saved();

  private slots:
    void bindingChanged(const QStringList& action);

  private:
    void checkScript(bool afterStart);
    void enable(bool loaded);
    void update(bool write);
    void finish(const QString& message);
    bool busy_ = false;
    int key_ = 0;
    QString message_;
    QString current_;
    QStringList owner_;
    QString writer_;
    QString installRecord_;
};
