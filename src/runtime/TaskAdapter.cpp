// SPDX-License-Identifier: MIT
#include "runtime/TaskAdapter.hpp"
#include "runtime/ApplicationCatalog.hpp"
#include <QGuiApplication>
#include <QIcon>
#include <QSocketNotifier>
#include <cerrno>
#include <wayland-client.h>
#include <map>
#include <vector>
#include <algorithm>

// Independently authored wire declarations; protocol ABI documented by KDE.
// Version 17 deliberately avoids newer optional events; no KDE library is linked.
namespace {
extern const wl_interface windowInterface;
extern const wl_interface managerInterface;
const wl_interface* newWindow[] = {&windowInterface, nullptr};
const wl_interface* parentWindow[] = {&windowInterface};
const wl_interface* surfaceArgs[] = {&wl_surface_interface, nullptr, nullptr, nullptr, nullptr};
const wl_interface* surfaceOnly[] = {&wl_surface_interface};
const wl_interface* outputArgs[] = {&wl_output_interface};
const wl_interface stackingInterface = {"org_kde_plasma_stacking_order", 17, 0, nullptr, 0, nullptr};
const wl_interface* stackingArgs[] = {&stackingInterface};
const wl_message managerRequests[] = {{"show_desktop", "u", nullptr},
                                      {"get_window", "nu", newWindow},
                                      {"get_window_by_uuid", "12ns", newWindow},
                                      {"get_stacking_order", "17n", stackingArgs}};
const wl_message managerEvents[] = {
    {"show_desktop_changed", "u", nullptr},     {"window", "u", nullptr},
    {"stacking_order_changed", "11a", nullptr}, {"stacking_order_uuid_changed", "12s", nullptr},
    {"window_with_uuid", "13us", nullptr},      {"stacking_order_changed_2", "17", nullptr}};
const wl_interface managerInterface = {
    "org_kde_plasma_window_management", 17, 4, managerRequests, 6, managerEvents};
const wl_message windowRequests[] = {{"set_state", "uu", nullptr},
                                     {"set_virtual_desktop", "u", nullptr},
                                     {"set_minimized_geometry", "ouuuu", surfaceArgs},
                                     {"unset_minimized_geometry", "o", surfaceOnly},
                                     {"close", "", nullptr},
                                     {"request_move", "3", nullptr},
                                     {"request_resize", "3", nullptr},
                                     {"destroy", "4", nullptr},
                                     {"get_icon", "7h", nullptr},
                                     {"request_enter_virtual_desktop", "8s", nullptr},
                                     {"request_enter_new_virtual_desktop", "8", nullptr},
                                     {"request_leave_virtual_desktop", "8s", nullptr},
                                     {"request_enter_activity", "14s", nullptr},
                                     {"request_leave_activity", "14s", nullptr},
                                     {"send_to_output", "15o", outputArgs}};
const wl_message windowEvents[] = {{"title_changed", "s", nullptr},
                                   {"app_id_changed", "s", nullptr},
                                   {"state_changed", "u", nullptr},
                                   {"virtual_desktop_changed", "i", nullptr},
                                   {"themed_icon_name_changed", "s", nullptr},
                                   {"unmapped", "", nullptr},
                                   {"initial_state", "4", nullptr},
                                   {"parent_window", "5?o", parentWindow},
                                   {"geometry", "6iiuu", nullptr},
                                   {"icon_changed", "7", nullptr},
                                   {"pid_changed", "8u", nullptr},
                                   {"virtual_desktop_entered", "8s", nullptr},
                                   {"virtual_desktop_left", "8s", nullptr},
                                   {"application_menu", "10ss", nullptr},
                                   {"activity_entered", "14s", nullptr},
                                   {"activity_left", "14s", nullptr},
                                   {"resource_name_changed", "16s", nullptr}};
const wl_interface windowInterface = {"org_kde_plasma_window", 17, 15, windowRequests, 17, windowEvents};
constexpr unsigned Active = 1, Minimized = 2, Closable = 0x100, Minimizable = 0x200, SkipTaskbar = 0x1000;
QString normalized(QString s) {
    s.remove("applications:");
    if (s.endsWith(".desktop"))
        s.chop(8);
    return s.toLower();
}
QString desktopId(QString s) {
    s.remove("applications:");
    if (!s.endsWith(".desktop"))
        s += ".desktop";
    return s;
}
} // namespace
struct TaskAdapter::Backend {
    struct Window {
        int key;
        wl_proxy* proxy;
        QString app, title, icon;
        QRect geometry;
        unsigned state = 0;
        bool ready = false;
    };
    TaskAdapter* owner;
    wl_display* display = nullptr;
    wl_registry* registry = nullptr;
    wl_proxy* manager = nullptr;
    QSocketNotifier* notifier = nullptr;
    QSocketNotifier* writable = nullptr;
    unsigned global = 0;
    int next = 1;
    std::map<int, Window> windows;
    explicit Backend(TaskAdapter* o) : owner(o) {
        if (QGuiApplication::platformName() != "wayland" &&
            !QGuiApplication::platformName().startsWith("wayland-"))
            return;
        display = wl_display_connect(nullptr);
        if (!display)
            return;
        registry = wl_display_get_registry(display);
        static const wl_registry_listener listener = {
            [](void* d, wl_registry* r, uint32_t name, const char* interface, uint32_t version) {
                auto* self = static_cast<Backend*>(d);
                if (QString::fromLatin1(interface) == QString::fromLatin1(managerInterface.name) &&
                    version >= 17 && !self->manager) {
                    self->global = name;
                    self->manager = static_cast<wl_proxy*>(wl_registry_bind(r, name, &managerInterface, 17));
                    wl_proxy_add_dispatcher(self->manager, &dispatchManager, self, self);
                    emit self->owner->tasksChanged();
                }
            },
            [](void* d, wl_registry*, uint32_t name) {
                auto* self = static_cast<Backend*>(d);
                if (name == self->global)
                    self->releaseManager();
            }};
        wl_registry_add_listener(registry, &listener, this);
        notifier = new QSocketNotifier(wl_display_get_fd(display), QSocketNotifier::Read, owner);
        QObject::connect(notifier, &QSocketNotifier::activated, owner, [this] {
            if (display && wl_display_dispatch(display) < 0)
                disconnect();
            else
                flush();
        });
        writable = new QSocketNotifier(wl_display_get_fd(display), QSocketNotifier::Write, owner);
        QObject::connect(writable, &QSocketNotifier::activated, owner, [this] { flush(); });
        flush();
    }
    ~Backend() {
        delete notifier;
        delete writable;
        if (!display)
            return;
        for (auto& [key, w] : windows)
            wl_proxy_destroy(w.proxy);
        if (manager)
            wl_proxy_destroy(manager);
        if (registry)
            wl_registry_destroy(registry);
        wl_display_disconnect(display);
    }
    void releaseManager() {
        for (auto& [key, w] : windows)
            wl_proxy_destroy(w.proxy);
        windows.clear();
        if (manager)
            wl_proxy_destroy(manager);
        manager = nullptr;
        global = 0;
        emit owner->tasksChanged();
    }
    void disconnect() {
        notifier->setEnabled(false);
        writable->setEnabled(false);
        releaseManager();
    }
    void flush() {
        const int result = wl_display_flush(display);
        writable->setEnabled(result < 0 && errno == EAGAIN);
        if (result < 0 && !writable->isEnabled())
            disconnect();
    }
    static int dispatchManager(const void* data, void*, uint32_t opcode, const wl_message*, wl_argument* a) {
        auto* self = const_cast<Backend*>(static_cast<const Backend*>(data));
        if (opcode == 4) {
            auto* p = wl_proxy_marshal_flags(self->manager, 2, &windowInterface, 17, 0, nullptr, a[1].s);
            if (p) {
                int key = self->next++;
                self->windows.emplace(key, Window{key, p});
                wl_proxy_add_dispatcher(p, &dispatchWindow, self, self);
                self->flush();
            }
        }
        return 0;
    }
    static int dispatchWindow(const void* data, void* target, uint32_t opcode, const wl_message*, wl_argument* a) {
        auto* self = const_cast<Backend*>(static_cast<const Backend*>(data));
        auto it = std::find_if(self->windows.begin(), self->windows.end(),
                               [&](auto& entry) { return entry.second.proxy == target; });
        if (it == self->windows.end())
            return 0;
        auto& w = it->second;
        switch (opcode) {
        case 0:
            w.title = QString::fromUtf8(a[0].s);
            break;
        case 1:
            w.app = QString::fromUtf8(a[0].s);
            break;
        case 2:
            w.state = a[0].u;
            break;
        case 4:
            w.icon = QString::fromUtf8(a[0].s);
            break;
        case 5:
            wl_proxy_marshal_flags(w.proxy, 7, nullptr, 17, WL_MARSHAL_FLAG_DESTROY);
            self->windows.erase(it);
            self->flush();
            emit self->owner->tasksChanged();
            return 0;
        case 6:
            w.ready = true;
            break;
        case 8:
            w.geometry = QRect(a[0].i, a[1].i, int(a[2].u), int(a[3].u));
            break;
        default:
            return 0;
        }
        if (w.ready)
            emit self->owner->tasksChanged();
        return 0;
    }
};
TaskAdapter::TaskAdapter(QStringList l, QRect screen, ApplicationCatalog* c, QObject* p)
    : QObject(p), launchers_(std::move(l)), screen_(screen), catalog_(c) {
    backend_ = std::make_unique<Backend>(this);
}
void TaskAdapter::configure(const QStringList& pins, const QRect& screen) {
    if (launchers_ == pins && screen_ == screen)
        return;
    launchers_ = pins;
    screen_ = screen;
    emit tasksChanged();
}
TaskAdapter::~TaskAdapter() = default;
bool TaskAdapter::nativeTasksAvailable() const {
    return backend_ && backend_->manager;
}
QStringList TaskAdapter::launcherIds() const {
    return launchers_;
}
QVariantList TaskAdapter::tasks() const {
    QVariantList out;
    QHash<QString, int> groups;
    auto append = [&](const QString& app, int row, const Backend::Window* window) {
        const auto key = normalized(app);
        const auto meta = catalog_->taskMetadata(app);
        const auto name = meta.value("name", app.isEmpty() ? "Unknown application" : app).toString();
        const bool pinned = row < 0;
        if (key.isEmpty() || !groups.contains(key)) {
            if (!key.isEmpty())
                groups.insert(key, out.size());
            out.append(QVariantMap{{"appId", app},
                                   {"name", name},
                                   {"title", name},
                                   {"row", row},
                                   {"iconName", meta.value("iconName", "")},
                                   {"newInstance", !meta.isEmpty()},
                                   {"pinned", pinned},
                                   {"active", false},
                                   {"window", false},
                                   {"minimized", false},
                                   {"windows", QVariantList{}}});
        }
        if (!window)
            return;
        const int index = groups.value(key, out.size() - 1);
        auto group = out.at(index).toMap();
        const auto state = window->state;
        QVariantMap member{{"row", row},
                           {"title", window->title.isEmpty() ? name : window->title},
                           {"active", bool(state & Active)},
                           {"minimized", bool(state & Minimized)},
                           {"closable", bool(state & Closable)},
                           {"minimizable", bool(state & Minimizable)}};
        auto members = group.value("windows").toList();
        if (members.isEmpty() || state & Active) {
            group.insert(member);
            if (!window->icon.isEmpty())
                group["iconName"] = window->icon;
        }
        members.append(member);
        group["window"] = true;
        group["windows"] = members;
        out[index] = group;
    };
    for (int i = 0; i < launchers_.size(); ++i)
        append(launchers_[i], -i - 1, nullptr);
    for (const auto& [key, w] : backend_->windows) {
        if (!w.ready || (w.state & SkipTaskbar))
            continue;
        if (w.geometry.isValid() && !screen_.contains(w.geometry.center()))
            continue;
        append(w.app, key, &w);
    }
    for (auto& value : out) {
        auto item = value.toMap();
        if (!QIcon::hasThemeIcon(item.value("iconName").toString())) {
            item["iconName"] = QString{};
            value = item;
        }
    }
    return out;
}
QString TaskAdapter::appFor(int row) const {
    if (row < 0)
        return launchers_.value(-(row + 1));
    auto i = backend_->windows.find(row);
    return i == backend_->windows.end() ? QString{} : i->second.app;
}
void TaskAdapter::newInstance(int row) {
    auto app = appFor(row);
    if (!app.isEmpty())
        catalog_->launch(catalog_->taskMetadata(app).value("id").toString());
}
void TaskAdapter::activate(int row) {
    if (row < 0) {
        newInstance(row);
        return;
    }
    auto i = backend_->windows.find(row);
    if (i == backend_->windows.end())
        return;
    wl_proxy_marshal_flags(i->second.proxy, 0, nullptr, 17, 0, Active | Minimized, Active);
    backend_->flush();
}
void TaskAdapter::close(int row) {
    auto i = backend_->windows.find(row);
    if (i == backend_->windows.end() || !(i->second.state & Closable))
        return;
    wl_proxy_marshal_flags(i->second.proxy, 4, nullptr, 17, 0);
    backend_->flush();
}
void TaskAdapter::toggleMinimized(int row) {
    auto i = backend_->windows.find(row);
    if (i == backend_->windows.end() || !(i->second.state & Minimizable))
        return;
    wl_proxy_marshal_flags(i->second.proxy, 0, nullptr, 17, 0, Minimized,
                           (i->second.state & Minimized) ? 0u : Minimized);
    backend_->flush();
}
void TaskAdapter::togglePinned(int row) {
    auto app = appFor(row);
    if (app.isEmpty())
        return;
    auto i = std::find_if(launchers_.begin(), launchers_.end(),
                          [&](const auto& id) { return normalized(id) == normalized(app); });
    if (i != launchers_.end()) {
        launchers_.erase(i);
        emit launchersChanged();
        emit tasksChanged();
    } else
        pinApplication(desktopId(app));
}
void TaskAdapter::pinApplication(const QString& app) {
    if (app.isEmpty() || std::any_of(launchers_.begin(), launchers_.end(),
                                     [&](const auto& id) { return normalized(id) == normalized(app); }))
        return;
    launchers_.append(desktopId(app));
    emit launchersChanged();
    emit tasksChanged();
}
bool TaskAdapter::hasWindowAtEdge(const QString& edge, const QRect& screen, int depth) const {
    QRect strip = screen;
    if (edge == "top")
        strip.setHeight(depth);
    else if (edge == "bottom")
        strip.setTop(screen.bottom() - depth + 1);
    else if (edge == "left")
        strip.setWidth(depth);
    else
        strip.setLeft(screen.right() - depth + 1);
    for (const auto& [key, w] : backend_->windows)
        if (w.ready && !(w.state & (Minimized | SkipTaskbar)) && w.geometry.intersects(strip) &&
            !w.app.contains("akpt", Qt::CaseInsensitive))
            return true;
    return false;
}
