// SPDX-License-Identifier: MIT
#pragma once
#include <QObject>
#include <QTimer>
#include <QMap>
#include <QRect>
#include <QVariantList>
#include <memory>
class ApplicationCatalog;
class TaskAdapter final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList tasks READ tasks NOTIFY tasksChanged)
    Q_PROPERTY(bool nativeTasksAvailable READ nativeTasksAvailable NOTIFY tasksChanged)
  public:
    TaskAdapter(QStringList launchers, QRect screenGeometry, ApplicationCatalog* catalog,
                QObject* parent = nullptr);
    void configure(const QStringList& pins, const QRect& screen);
    ~TaskAdapter() override;
    QVariantList tasks() const;
    QVariantMap windowShortcut(int row) const;
    void refreshIcons() { ++iconRevision_; emit tasksChanged(); }
    bool nativeTasksAvailable() const;
    bool canPreview() const;
    void preview(int row, QObject* item);
    void stopPreviews();
    bool showingDesktop() const;
    void toggleDesktop();
    void windowAction(int row, const QString& action);
    QStringList launcherIds() const;
    QStringList sharedOrder() const;
    void adoptOrder(const QStringList& order);
    void moveTask(const QString& source, const QString& destination);
    bool hasDockedWindow(const QRect& screen, const QRect& workArea) const;
    bool hasWindowIntersecting(const QRect&) const;
    bool activateApplication(const QString& desktopId);
    void activateStudio(uint pid);
    Q_INVOKABLE void activate(int row);
    Q_INVOKABLE void newInstance(int row);
    Q_INVOKABLE void close(int row);
    Q_INVOKABLE void toggleMinimized(int row);
    Q_INVOKABLE void togglePinned(int row);
    Q_INVOKABLE void pinApplication(const QString& desktopId);
  signals:
    void tasksChanged();
    void desktopChanged();
    void launchersChanged();
    void orderMoved(const QStringList& order);

  private:
    quint64 iconRevision_ = 0;
    struct PendingLaunch {
        QString id;
        QTimer* timeout = nullptr;
    };
    QMap<QString, PendingLaunch> pending_;
    QStringList pendingOrder_;
    QString identity(const QString& app) const;
    void finishLaunch(const QString& key);
    struct Backend;
    std::unique_ptr<Backend> backend_;
    QStringList launchers_;
    QStringList sessionOrder_;
    QRect screen_;
    ApplicationCatalog* catalog_;
    QString appFor(int row) const;
};
