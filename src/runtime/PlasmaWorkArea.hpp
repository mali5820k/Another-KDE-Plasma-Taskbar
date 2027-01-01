// SPDX-License-Identifier: MIT
#pragma once

#include <QDBusServiceWatcher>
#include <QRect>
#include <QTimer>

// KWin's layer-shell exclusive zone governs application windows. Plasma
// separately tracks space for desktop icons and notification popups.
class PlasmaWorkArea final : public QObject {
  public:
    explicit PlasmaWorkArea(const QString& service);
    void update(const QString& screen, const QRect& available);

  private:
    void publish(const QString& screen, const QRect& available);
    QString service_, screen_;
    QRect available_;
    QDBusServiceWatcher watcher_;
    QTimer retry_;
};
