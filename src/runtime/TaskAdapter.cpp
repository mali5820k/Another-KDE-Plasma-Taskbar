// SPDX-License-Identifier: MIT
#include "runtime/TaskAdapter.hpp"
#include "runtime/AppImage.hpp"
#include "runtime/WindowIcon.hpp"
#include "runtime/IconTheme.hpp"
#include <QStandardPaths>
#include <QTemporaryFile>
#include "runtime/ApplicationCatalog.hpp"
#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QPointer>
#include <QSocketNotifier>
#include <QUrl>
#include <algorithm>
#include <cerrno>
#include <map>
#include <vector>
#include <wayland-client.h>

// Independently authored wire declarations; protocol ABI documented by KDE.
// Version 17 deliberately avoids newer optional events; no KDE library is linked.
namespace {
// KDE screencast v6 identifies a PipeWire object by its non-reused serial.
// Only stream_window is used. No output, region or cursor capture.
const wl_message streamRequests[] = {{"close", "", nullptr}};
const wl_message streamEvents[] = {
    {"closed", "", nullptr}, {"created", "u", nullptr}, {"failed", "s", nullptr}, {"serial", "6uu", nullptr}};
const wl_interface streamInterface = {
    "zkde_screencast_stream_unstable_v1", 6, 1, streamRequests, 4, streamEvents};
const wl_interface* streamArgs[] = {&streamInterface, nullptr, nullptr};
const wl_message castRequests[] = {
    {"stream_output", "nou", nullptr}, {"stream_window", "nsu", streamArgs}, {"destroy", "", nullptr}};
const wl_interface castInterface = {"zkde_screencast_unstable_v1", 6, 3, castRequests, 0, nullptr};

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
constexpr unsigned Active = 1, Minimized = 2, Maximized = 4, Fullscreen = 8, Attention = 0x80, Closable = 0x100, Minimizable = 0x200,
                   SkipTaskbar = 0x1000;
struct WindowOperation {
    const char* id;
    const char* label;
    unsigned flag;
    unsigned capability;
    unsigned opcode;
};
constexpr WindowOperation operations[] = {{"move", "Move", 0, 0x8000, 5},
                                          {"resize", "Resize", 0, 0x10000, 6},
                                          {"maximize", "Maximize", 4, 0x400, 0},
                                          {"fullscreen", "Fullscreen", 8, 0x800, 0},
                                          {"above", "Keep above others", 16, 0, 0},
                                          {"below", "Keep below others", 32, 0, 0},
                                          {"desktops", "On all desktops", 64, 0x20000, 0}};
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
        QByteArray uuid;
        // KWin sends these fields independently after announcing the UUID.
        QString app{}, title{}, icon{};
        QRect geometry{};
        QVariantMap bundle{};
        unsigned pid = 0;
        unsigned state = 0;
        bool ready = false;
        std::unique_ptr<WindowIconRead> transfer{};
        std::unique_ptr<QTemporaryFile> artwork{};
    };
    TaskAdapter* owner;
    wl_display* display = nullptr;
    wl_registry* registry = nullptr;
    wl_proxy* manager = nullptr;
    wl_proxy* cast = nullptr;
    unsigned castGlobal = 0;
    struct Stream {
        int row;
        QPointer<QObject> item;
        QMetaObject::Connection lifetime;
    };
    std::map<wl_proxy*, Stream> streams;
    void stop(wl_proxy* proxy) {
        auto it = streams.find(proxy);
        if (it == streams.end())
            return;
        QObject::disconnect(it->second.lifetime);
        const auto item = it->second.item;
        streams.erase(it);
        wl_proxy_marshal_flags(proxy, 0, nullptr, 6, WL_MARSHAL_FLAG_DESTROY);
        if (item)
            item->setProperty("visible", false);
    }
    void stopAll() {
        while (!streams.empty())
            stop(streams.begin()->first);
    }
    void releaseCast() {
        stopAll();
        if (cast)
            wl_proxy_marshal_flags(cast, 2, nullptr, 6, WL_MARSHAL_FLAG_DESTROY);
        cast = nullptr;
        castGlobal = 0;
    }
    static int streamEvent(const void* data, void* target, uint32_t op, const wl_message*,
                           wl_argument* args) {
        auto* self = const_cast<Backend*>(static_cast<const Backend*>(data));
        auto* proxy = static_cast<wl_proxy*>(target);
        const auto it = self->streams.find(proxy);
        if (it == self->streams.end())
            return 0;
        if (op == 3 && it->second.item) {
            const quint64 serial = (quint64(args[0].u) << 32) | args[1].u;
            it->second.item->setProperty("objectSerial", QVariant::fromValue(serial));
        } else if (op == 0 || op == 2) {
            self->stop(proxy);
        }
        return 0;
    }
    void preview(int row, QObject* item) {
        auto it = windows.find(row);
        if (!cast || !item || streams.size() >= 4 || it == windows.end() || !it->second.ready ||
            it->second.uuid.isEmpty() || (it->second.state & (SkipTaskbar | Minimized)) ||
            item->metaObject()->indexOfProperty("objectSerial") < 0)
            return;
        auto* stream =
            wl_proxy_marshal_flags(cast, 1, &streamInterface, 6, 0, nullptr, it->second.uuid.constData(), 1u);
        if (!stream)
            return;
        auto link = QObject::connect(item, &QObject::destroyed, owner, [this, stream] {
            stop(stream);
            flush();
        });
        streams.emplace(stream, Stream{row, item, link});
        wl_proxy_add_dispatcher(stream, &streamEvent, this, this);
        flush();
    }
    QSocketNotifier* notifier = nullptr;
    QSocketNotifier* writable = nullptr;
    bool desktop = false;
    unsigned global = 0;
    int next = 1;
    std::map<int, Window> windows;
    void requestIcon(Window& window) {
        window.transfer = std::make_unique<WindowIconRead>(
            [&window](int fd) { wl_proxy_marshal_flags(window.proxy, 8, nullptr, 17, 0, fd); },
            [this, &window](const QIcon& icon) {
                const auto runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
                if (runtime.isEmpty())
                    return;
                auto file = std::make_unique<QTemporaryFile>(runtime + "/akpt-window-XXXXXX.png");
                if (!file->open() || !icon.pixmap(128, 128).save(file.get(), "PNG"))
                    return;
                file->close();
                window.artwork = std::move(file);
                if (window.ready)
                    emit owner->tasksChanged();
            });
    }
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
                if (qstrcmp(interface, castInterface.name) == 0 && version >= 6 && !self->cast) {
                    self->castGlobal = name;
                    self->cast = static_cast<wl_proxy*>(wl_registry_bind(r, name, &castInterface, 6));
                }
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
                if (name == self->castGlobal)
                    self->releaseCast();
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
        releaseCast();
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
        stopAll();
        for (auto& [key, w] : windows)
            wl_proxy_destroy(w.proxy);
        windows.clear();
        if (manager)
            wl_proxy_destroy(manager);
        manager = nullptr;
        global = 0;
        desktop = false;
        emit owner->desktopChanged();
        emit owner->tasksChanged();
    }
    void disconnect() {
        notifier->setEnabled(false);
        writable->setEnabled(false);
        releaseCast();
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
        if (opcode == 0) {
            self->desktop = a[0].u == 1;
            emit self->owner->desktopChanged();
        }
        if (opcode == 4) {
            auto* p = wl_proxy_marshal_flags(self->manager, 2, &windowInterface, 17, 0, nullptr, a[1].s);
            if (p) {
                int key = self->next++;
                self->windows.emplace(key, Window{key, p, QByteArray(a[1].s)});
                wl_proxy_add_dispatcher(p, &dispatchWindow, self, self);
                self->flush();
            }
        }
        return 0;
    }
    static int dispatchWindow(const void* data, void* target, uint32_t opcode, const wl_message*,
                              wl_argument* a) {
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
        case 9:
            self->requestIcon(w);
            return 0;
        case 4:
            w.transfer.reset();
            w.artwork.reset();
            w.icon = QString::fromUtf8(a[0].s);
            break;
        case 5:
            wl_proxy_marshal_flags(w.proxy, 7, nullptr, 17, WL_MARSHAL_FLAG_DESTROY);
            for (auto s = self->streams.begin(); s != self->streams.end();) {
                const auto current = s++;
                if (current->second.row == w.key)
                    self->stop(current->first);
            }
            self->windows.erase(it);
            self->flush();
            emit self->owner->tasksChanged();
            return 0;
        case 6:
            w.ready = true;
            break;
        case 10:
            w.pid = a[0].u;
            break;
        case 8:
            w.geometry = QRect(a[0].i, a[1].i, int(a[2].u), int(a[3].u));
            break;
        default:
            return 0;
        }
        if (w.ready) {
            if ((opcode == 6 || opcode == 10 || opcode == 1) && !(w.state & SkipTaskbar)) {
                w.bundle = self->owner->catalog_->taskMetadata(w.app).isEmpty()
                               ? AppImage::inspect(w.pid) : QVariantMap{};
                if (w.app.isEmpty())
                    w.app = w.bundle.value("identity").toString();
            }
            if (!(w.state & SkipTaskbar) && !self->owner->pending_.isEmpty())
                self->owner->finishLaunch(self->owner->identity(w.app));
            emit self->owner->tasksChanged();
        }
        return 0;
    }
};
TaskAdapter::TaskAdapter(QStringList l, QRect screen, ApplicationCatalog* c, QObject* p)
    : QObject(p), launchers_(std::move(l)), screen_(screen), catalog_(c) {
    backend_ = std::make_unique<Backend>(this);
    connect(c, &ApplicationCatalog::launchStarted, this, [this](const QString& id) {
        const auto key = identity(id);
        if (key.isEmpty() || pending_.contains(key))
            return;
        for (const auto& [row, window] : backend_->windows)
            if (window.ready && !(window.state & SkipTaskbar) && identity(window.app) == key)
                return;
        // Background apps and unmatched Wayland identities may never map a window.
        auto* timer = new QTimer(this);
        timer->setSingleShot(true);
        connect(timer, &QTimer::timeout, this, [this, key] {
            finishLaunch(key);
            emit tasksChanged();
        });
        pending_.insert(key, {id, timer});
        pendingOrder_.append(key);
        timer->start(12000);
        emit tasksChanged();
    });
}
QString TaskAdapter::identity(const QString& app) const {
    return normalized(catalog_->taskMetadata(app).value("id", app).toString());
}
void TaskAdapter::finishLaunch(const QString& key) {
    if (auto* timer = pending_.take(key).timeout) {
        pendingOrder_.removeAll(key);
        timer->stop();
        timer->deleteLater();
    }
}
void TaskAdapter::configure(const QStringList& pins, const QRect& screen) {
    if (launchers_ == pins && screen_ == screen)
        return;
    // Peer order and the file watcher can arrive in either order.
    if (pins != launchers_ && !sessionOrder_.isEmpty()) {
        // A pin or unpin clears transient ordering on the source as well.
        if (pins.size() != launchers_.size())
            sessionOrder_.clear();
        int previous = -1;
        for (const auto& pin : pins) {
            const auto id = catalog_->taskMetadata(pin).value("id", pin).toString();
            const int rank = sessionOrder_.indexOf("app:" + normalized(id));
            if (rank < 0)
                continue; // Pins specific to this display keep their slots.
            if (rank <= previous) {
                sessionOrder_.clear();
                break;
            }
            previous = rank;
        }
    }
    launchers_ = pins;
    screen_ = screen;
    emit tasksChanged();
}
TaskAdapter::~TaskAdapter() = default;
bool TaskAdapter::canPreview() const { return backend_->cast != nullptr; }
void TaskAdapter::stopPreviews() {
    if (backend_->streams.empty())
        return;
    backend_->stopAll();
    backend_->flush();
}
void TaskAdapter::preview(int row, QObject* item) { backend_->preview(row, item); }
bool TaskAdapter::showingDesktop() const { return backend_ && backend_->desktop; }
void TaskAdapter::toggleDesktop() {
    if (!nativeTasksAvailable())
        return;
    wl_proxy_marshal_flags(backend_->manager, 0, nullptr, 17, 0, showingDesktop() ? 0u : 1u);
    backend_->flush();
}

bool TaskAdapter::nativeTasksAvailable() const { return backend_ && backend_->manager; }
QStringList TaskAdapter::launcherIds() const { return launchers_; }
QVariantMap TaskAdapter::windowShortcut(int row) const {
    const auto it = backend_->windows.find(row);
    if (it == backend_->windows.end())
        return {};
    const auto& window = it->second;
    if (!window.pid || window.app.trimmed().isEmpty() || !window.bundle.isEmpty() ||
        !catalog_->taskMetadata(window.app).isEmpty())
        return {};
    // Resolve only the process KWin associated with this window. Never
    // inherit a launcher's command line, environment or project arguments.
    const auto proc = QString("/proc/%1/").arg(window.pid);
    if (QFileInfo(proc).ownerId() != geteuid())
        return {};
    const QFileInfo program(QFileInfo(proc + "exe").canonicalFilePath());
    const auto path = program.absoluteFilePath();
    if (!program.isAbsolute() || !program.isFile() || !program.isExecutable() ||
        path.contains("/.mount_") || path.startsWith("/memfd:"))
        return {};
    QVariantMap result{{"identity", window.app}, {"file", path}, {"name", program.fileName()},
                       {"menu", false}};
    if (QFileInfo(proc + "cwd").canonicalFilePath() == program.absolutePath())
        result["directory"] = program.absolutePath();
    if (window.artwork) {
        result["icon"] = window.artwork->fileName();
        result["bundleIcon"] = true;
    } else if (!window.icon.isEmpty() && !QIcon::fromTheme(window.icon).isNull()) {
        result["icon"] = window.icon;
    } else if (!QIcon::fromTheme(window.app).isNull()) {
        result["icon"] = window.app;
    }
    return result;
}

QVariantList TaskAdapter::tasks() const {
    QVariantList out;
    QHash<QString, int> groups;
    auto append = [&](const QString& app, int row, const Backend::Window* window) {
        const auto meta = catalog_->taskMetadata(app);
        const auto key = normalized(meta.value("id", app).toString());
        const auto fallback = app.isEmpty() ? QStringLiteral("Unknown application") : app;
        const auto name = meta.value("name", window ? window->bundle.value("name", fallback) : fallback).toString();
        const bool pinned = row < 0 && row >= -launchers_.size();
        if (key.isEmpty() || !groups.contains(key)) {
            if (!key.isEmpty())
                groups.insert(key, out.size());
            out.append(QVariantMap{{"appId", app},
                                   {"taskKey", key.isEmpty() ? "window:" + QString::number(row) : "app:" + key},
                                   {"name", name},
                                   {"genericName", meta.value("genericName", "")},
                                   {"desktopId", meta.value("id", "")},
                                   {"appImage", meta.value("appImage", false)},
                                   {"editable", meta.value("editable", false)},
                                   {"actions", meta.value("actions", QVariantList{})},
                                   {"more", QVariantList{}},
                                   {"title", name},
                                   {"row", row},
                                   {"iconName", meta.value("iconName", "")},
                                   {"newInstance", !meta.isEmpty()},
                                   {"pinned", pinned},
                                   {"launching", pending_.contains(key)},
                                   {"active", false},
                                   {"attention", false},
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
                           {"pid", window->pid},
                           {"title", window->title.isEmpty() ? name : window->title},
                           {"active", bool(state & Active)},
                           {"minimized", bool(state & Minimized)},
                           {"closable", bool(state & Closable)},
                           {"minimizable", bool(state & Minimizable)}};
        auto members = group.value("windows").toList();
        if (members.isEmpty() || state & Active) {
            group.insert(member);
            QVariantList more;
            for (const auto& op : operations)
                if (!op.capability || (state & op.capability))
                    more.append(
                        QVariantMap{{"id", op.id}, {"name", op.label}, {"checked", bool(state & op.flag)}});
            group["more"] = more;
            if (!window->bundle.isEmpty() && meta.isEmpty()) {
                group["bundlePid"] = window->pid;
                group["iconName"] = window->bundle.value("icon", "");
            }
            group["windowArtwork"] = window->artwork ? window->artwork->fileName() : QString{};
            group["windowIcon"] = window->icon;
        }
        if (state & Attention)
            group["attention"] = true;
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
        if (screen_.isValid() && w.geometry.isValid() && !screen_.contains(w.geometry.center()))
            continue;
        append(w.app, key, &w);
    }
    // Pending launches belong after existing groups, in launch order.
    int temporaryRow = -int(launchers_.size()) - 1;
    for (const auto& key : pendingOrder_)
        if (!groups.contains(key))
            append(pending_.value(key).id, temporaryRow--, nullptr);
    for (auto& value : out) {
        auto item = value.toMap();
        const auto icon = akpt::runtime::taskIcon(item.value("iconName").toString(), item.value("appId").toString(),
                                                  item.take("windowArtwork").toString(), item.take("windowIcon").toString());
        if (QFileInfo(icon).isAbsolute()) {
            item["iconSource"] = QUrl::fromLocalFile(icon).toString();
            item["iconName"] = QString{};
        } else {
            item["iconName"] = icon;
            if (!icon.isEmpty() && !icon.contains('/'))
                item["iconSource"] = QStringLiteral("image://akpt-task/") + QString::number(iconRevision_) +
                                     "/" + QString::fromLatin1(QUrl::toPercentEncoding(icon));
        }
        value = item;
    }
    if (!sessionOrder_.isEmpty()) {
        QHash<QString, int> rank;
        for (int i = 0; i < sessionOrder_.size(); ++i)
            rank.insert(sessionOrder_[i], i);
        const auto position = [&](const QVariant& task) {
            return rank.value(task.toMap().value("taskKey").toString(), rank.size());
        };
        // A peer can have a different set of pins or display-local windows.
        // Leave unshared tasks in their slots, just like saved launcher order.
        QVariantList shared;
        for (const auto& task : out)
            if (position(task) < rank.size())
                shared.append(task);
        std::stable_sort(shared.begin(), shared.end(), [&](const auto& a, const auto& b) {
            return position(a) < position(b);
        });
        auto it = shared.cbegin();
        for (auto& task : out)
            if (position(task) < rank.size())
                task = *it++;
    }
    return out;
}

QStringList TaskAdapter::sharedOrder() const {
    QStringList result;
    for (const auto& key : sessionOrder_)
        if (key.startsWith("app:"))
            result.append(key);
    return result;
}

void TaskAdapter::adoptOrder(const QStringList& order) {
    if (order.size() > 1024 || order == sessionOrder_)
        return;
    for (const auto& key : order)
        if (!key.startsWith("app:") || key.size() > 1024)
            return;
    sessionOrder_ = order;
    emit tasksChanged();
}

void TaskAdapter::moveTask(const QString& source, const QString& destination) {
    // Resolve both ends again at drop time. Focus changes can replace a group's row.
    QStringList order;
    QHash<QString, QString> pins;
    for (const auto& entry : tasks()) {
        const auto task = entry.toMap();
        const auto key = task.value("taskKey").toString();
        order.append(key);
        if (task.value("pinned").toBool())
            pins.insert(key, task.value("appId").toString());
    }
    const int from = order.indexOf(source), to = order.indexOf(destination);
    if (from < 0 || to < 0 || from == to)
        return;
    order.move(from, to);
    sessionOrder_ = order;
    // Only the relative order of pinned launchers belongs in the layout.
    // Preserve any aliases that the catalog grouped under the same task.
    QStringList reordered;
    for (const auto& key : order)
        if (pins.contains(key))
            reordered.append(pins.value(key));
    auto next = launchers_;
    int i = 0;
    for (auto& pin : next)
        if (reordered.contains(pin) && i < reordered.size())
            pin = reordered[i++];
    if (launchers_ != next) {
        launchers_ = next;
        emit launchersChanged();
    }
    if (!sessionOrder_.isEmpty())
        emit orderMoved(sharedOrder());
    emit tasksChanged();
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
bool TaskAdapter::activateApplication(const QString& desktopId) {
    // The matching window may be on a different output from the tray.
    const auto target = normalized(desktopId);
    int match = -1;
    for (const auto& [row, window] : backend_->windows) {
        if (!window.ready || (window.state & SkipTaskbar) || window.app.isEmpty())
            continue;
        if (identity(window.app) != target)
            continue;
        if (match < 0 || (window.state & Active))
            match = row;
    }
    if (match < 0)
        return false;
    activate(match);
    return true;
}

void TaskAdapter::activateStudio(uint pid) {
    // The editor may be on another output or grouped with a second Studio.
    if (!pid)
        return;
    for (const auto& [row, window] : backend_->windows) {
        if (window.ready && window.pid == pid && window.app == "org.akpt.Manager" &&
            !(window.state & SkipTaskbar)) {
            activate(row);
            return;
        }
    }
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
void TaskAdapter::windowAction(int row, const QString& action) {
    const auto found = backend_->windows.find(row);
    if (found == backend_->windows.end())
        return;
    const auto& window = found->second;
    for (const auto& op : operations) {
        if (action != op.id || (op.capability && !(window.state & op.capability)))
            continue;
        if (op.opcode)
            wl_proxy_marshal_flags(window.proxy, op.opcode, nullptr, 17, 0);
        else
            wl_proxy_marshal_flags(window.proxy, 0, nullptr, 17, 0, op.flag,
                                   (window.state & op.flag) ? 0u : op.flag);
        backend_->flush();
        return;
    }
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
    app = catalog_->taskMetadata(app).value("id", app).toString();
    if (app.isEmpty())
        return;
    auto i = std::find_if(launchers_.begin(), launchers_.end(),
                          [&](const auto& id) { return normalized(id) == normalized(app); });
    if (i != launchers_.end()) {
        sessionOrder_.clear();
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
    sessionOrder_.clear();
    launchers_.append(desktopId(app));
    emit launchersChanged();
    emit tasksChanged();
}
bool TaskAdapter::hasDockedWindow(const QRect& screen, const QRect& workArea) const {
    for (const auto& [key, w] : backend_->windows) {
        const auto& bounds = w.geometry;
        if (!w.ready || (w.state & (Minimized | SkipTaskbar)) || !bounds.isValid() ||
            !screen.contains(bounds.center()))
            continue;
        if (w.state & (Maximized | Fullscreen))
            return true;
        // KWin reports frame geometry but no quick-tile flag. Accept windows
        // spanning the work area against a side, allowing fractional rounding.
        const bool left = bounds.left() <= workArea.left() + 2;
        const bool right = bounds.right() >= workArea.right() - 2;
        const bool top = bounds.top() <= workArea.top() + 2;
        const bool bottom = bounds.bottom() >= workArea.bottom() - 2;
        if ((top && bottom && (left || right)) || (left && right && (top || bottom)))
            return true;
    }
    return false;
}

bool TaskAdapter::hasWindowIntersecting(const QRect& strip) const {
    for (const auto& [key, w] : backend_->windows)
        if (w.ready && !(w.state & (Minimized | SkipTaskbar)) && w.geometry.intersects(strip))
            return true;
    return false;
}
