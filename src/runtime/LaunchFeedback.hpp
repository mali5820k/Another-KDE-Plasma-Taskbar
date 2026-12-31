// SPDX-License-Identifier: MIT
#pragma once
#include <QObject>
#include <functional>

struct wl_registry;
struct xdg_activation_v1;

// Use Qt's Wayland connection so the input serial and seat belong to the
// requesting client. Qt owns the display and dispatches the callbacks.
class LaunchFeedback final : public QObject {
  public:
    explicit LaunchFeedback(QObject* parent);
    ~LaunchFeedback() override;
    bool request(QString desktopId, std::function<void(QString)> ready);
  private:
    wl_registry* registry_ = nullptr;
    xdg_activation_v1* activation_ = nullptr;
    uint32_t global_ = 0;
};
