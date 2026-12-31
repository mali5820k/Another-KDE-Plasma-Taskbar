// SPDX-License-Identifier: MIT
#include "runtime/LaunchFeedback.hpp"
#include "xdg-activation-client.h"
#include <QGuiApplication>
#include <QTimer>
#include <utility>

namespace {
class Request final : public QObject {
  public:
    Request(QObject* parent, xdg_activation_token_v1* token, std::function<void(QString)> ready)
        : QObject(parent), token_(token), ready_(std::move(ready)) {
        static const xdg_activation_token_v1_listener listener{
            [](void* data, xdg_activation_token_v1*, const char* value) {
                static_cast<Request*>(data)->finish(QString::fromUtf8(value));
            }};
        xdg_activation_token_v1_add_listener(token_, &listener, this);
        QTimer::singleShot(250, this, [this] { finish({}); });
    }
    ~Request() override {
        if (token_)
            xdg_activation_token_v1_destroy(token_);
    }
  private:
    void finish(const QString& value) {
        if (!token_)
            return;
        xdg_activation_token_v1_destroy(std::exchange(token_, nullptr));
        deleteLater();
        auto ready = std::move(ready_);
        ready(value);
    }
    xdg_activation_token_v1* token_;
    std::function<void(QString)> ready_;
};
}

LaunchFeedback::LaunchFeedback(QObject* parent) : QObject(parent) {
    auto* native = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
    if (!native)
        return;
    registry_ = wl_display_get_registry(native->display());
    static const wl_registry_listener listener{
        [](void* data, wl_registry* registry, uint32_t name, const char* interface, uint32_t) {
            auto& self = *static_cast<LaunchFeedback*>(data);
            if (!self.activation_ && QByteArrayView(interface) == xdg_activation_v1_interface.name) {
                self.global_ = name;
                self.activation_ = static_cast<xdg_activation_v1*>(
                    wl_registry_bind(registry, name, &xdg_activation_v1_interface, 1));
            }
        },
        [](void* data, wl_registry*, uint32_t name) {
            auto& self = *static_cast<LaunchFeedback*>(data);
            if (self.activation_ && self.global_ == name)
                xdg_activation_v1_destroy(std::exchange(self.activation_, nullptr));
        }};
    wl_registry_add_listener(registry_, &listener, this);
}

LaunchFeedback::~LaunchFeedback() {
    if (activation_)
        xdg_activation_v1_destroy(activation_);
    if (registry_)
        wl_registry_destroy(registry_);
}

bool LaunchFeedback::request(QString desktopId, std::function<void(QString)> ready) {
    if (!activation_)
        return false;
    if (desktopId.endsWith(".desktop"))
        desktopId.chop(8);
    auto* native = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
    auto* token = xdg_activation_v1_get_activation_token(activation_);
    if (!token)
        return false;
    new Request(this, token, std::move(ready));
    if (native->lastInputSeat() && native->lastInputSerial())
        xdg_activation_token_v1_set_serial(token, native->lastInputSerial(), native->lastInputSeat());
    xdg_activation_token_v1_set_app_id(token, desktopId.toUtf8().constData());
    xdg_activation_token_v1_commit(token);
    return true;
}
