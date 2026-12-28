// SPDX-License-Identifier: MIT
#pragma once
#include <QObject>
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
    bool nativeTasksAvailable() const;
    QStringList launcherIds() const;
    bool hasWindowAtEdge(const QString&, const QRect&, int) const;
    Q_INVOKABLE void activate(int row);
    Q_INVOKABLE void newInstance(int row);
    Q_INVOKABLE void close(int row);
    Q_INVOKABLE void toggleMinimized(int row);
    Q_INVOKABLE void togglePinned(int row);
    Q_INVOKABLE void pinApplication(const QString& desktopId);
signals:
    void tasksChanged();
    void launchersChanged();

private:
    struct Backend;
    std::unique_ptr<Backend> backend_;
    QStringList launchers_;
    QRect screen_;
    ApplicationCatalog* catalog_;
    QString appFor(int row) const;
};
