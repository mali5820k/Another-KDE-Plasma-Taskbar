// SPDX-License-Identifier: MIT
#include "manager/KdeShortcut.hpp"

#include <QDBusConnection>
#include <QDBusMetaType>
#include <QDBusReply>
#include <QKeySequence>
#include <QFile>
#include <QSaveFile>
#include <QThread>
#include <algorithm>
#include <type_traits>

namespace {
// KGlobalAccel uses a(ai), with up to four strokes per shortcut. Keep
// other bindings intact when moving a key away from an existing action.
struct Sequence {
    QList<int> strokes;
    bool operator==(const Sequence&) const = default;
};
using Bindings = QList<Sequence>;
QDBusArgument& operator<<(QDBusArgument& arg, const Sequence& seq) {
    arg.beginStructure();
    arg << seq.strokes;
    arg.endStructure();
    return arg;
}
const QDBusArgument& operator>>(const QDBusArgument& arg, Sequence& seq) {
    arg.beginStructure();
    arg >> seq.strokes;
    arg.endStructure();
    return arg;
}

const QStringList launcher{"kwin", "AKPT Toggle Launcher", "KWin", "Another KDE Plasma Taskbar — Open menu at pointer"};

void registerTypes() {
    static const auto registered = [] {
        qDBusRegisterMetaType<QList<QStringList>>();
        qDBusRegisterMetaType<Sequence>();
        qDBusRegisterMetaType<Bindings>();
        return true;
    }();
    Q_UNUSED(registered)
}

template<typename T>
T call(const QString& method, const QVariantList& arguments) {
    registerTypes();
    auto msg = QDBusMessage::createMethodCall("org.kde.kglobalaccel", "/kglobalaccel", "org.kde.KGlobalAccel", method);
    msg.setAutoStartService(false);
    msg.setArguments(arguments);
    QDBusReply<T> reply = QDBusConnection::sessionBus().call(msg, QDBus::Block, 2000);
    if (!reply.isValid())
        throw QString("KDE shortcut service: %1").arg(reply.error().message());
    if constexpr (!std::is_void_v<T>)
        return reply.value();
}

Bindings bindings(const QStringList& id) {
    return call<Bindings>("shortcutKeys", {id});
}

// KGlobalAccel may return alternative bindings in a different order.
// Order within a multi-stroke sequence still matters.
bool sameBindings(const Bindings& a, const Bindings& b) {
    return std::is_permutation(a.cbegin(), a.cend(), b.cbegin(), b.cend());
}

void write(const QStringList& id, const Bindings& keys) {
    call<void>("setForeignShortcutKeys", {id, QVariant::fromValue(keys)});
    if (!sameBindings(bindings(id), keys))
        throw QString("KDE did not accept the shortcut. Check whether another action uses it.");
}

QString describe(const Bindings& keys) {
    QStringList labels;
    for (const auto& seq : keys) {
        QStringList parts;
        for (int key : seq.strokes)
            if (key)
                parts << KdeShortcut::label(key);
        if (!parts.isEmpty())
            labels << parts.join(", ");
    }
    return labels.join(" / ");
}
} // namespace

QString KdeShortcut::label(int key) {
    return key == Qt::Key_Meta ? QStringLiteral("Meta") : QKeySequence(key).toString(QKeySequence::NativeText);
}

KdeShortcut::Result KdeShortcut::read() {
    try {
        return {describe(bindings(launcher)), {}, {}};
    } catch (const QString& error) {
        return {{}, error, {}};
    }
}

namespace {
const QStringList plasmaLauncher{"plasmashell", "activate application launcher"};
const Sequence meta{{Qt::Key_Meta, 0, 0, 0}};

KdeShortcut::Result applyKey(int key, const QStringList& confirmedOwner, const QString& record = {}) {
    using namespace KdeShortcut;
    try {
        // Loading a KWin script and registering its action are asynchronous.
        if (key) {
            for (int attempt = 0; ; ++attempt) {
                const auto actions = call<QList<QStringList>>("allActionsForComponent", {QStringList{"kwin"}});
                if (std::any_of(actions.cbegin(), actions.cend(), [](const auto& id) {
                        return id.value(1) == launcher[1];
                    }))
                    break;
                if (attempt == 19)
                    throw QString("KWin has not registered the launcher yet. Try again.");
                QThread::msleep(75);
            }
        }
        const auto previous = bindings(launcher);
        const Sequence stroke{{key, 0, 0, 0}};
        const auto owner = key ? call<QStringList>("action", {key}) : QStringList{};
        if (!record.isEmpty()) {
            // Only the standard Plasma launcher may be displaced unattended.
            // Save the original owner before either D-Bus write.
            if (!previous.isEmpty() || (!owner.isEmpty() && owner.mid(0, 2) != plasmaLauncher))
                return {{}, "Keeping your existing shortcut. Use Panel Studio to change it.", {}};
            QSaveFile file(record);
            const QByteArray original = owner.isEmpty() ? "free" : "plasma";
            if (QFile::exists(record) || !file.open(QIODevice::WriteOnly) ||
                file.write(original) != original.size() || !file.commit())
                throw QString("Could not save the previous Meta assignment.");
        }
        if (!owner.isEmpty() && owner.mid(0, 2) != launcher.mid(0, 2)) {
            if (record.isEmpty() && owner != confirmedOwner)
                return {describe(previous), {}, owner};
            const auto original = bindings(owner);
            auto remaining = original;
            if (!remaining.removeOne(stroke))
                throw QString("The shortcut changed. Record the key again.");
            try {
                write(owner, remaining);
                write(launcher, {stroke});
            } catch (const QString&) {
                // Avoid clobbering a concurrent edit in System Settings.
                if (sameBindings(bindings(owner), remaining) && call<QStringList>("action", {key}).isEmpty())
                    write(owner, original);
                throw;
            }
        } else {
            write(launcher, key ? Bindings{stroke} : Bindings{});
        }
        return {key ? label(key) : QString{}, {}, {}};
    } catch (const QString& error) {
        auto result = read();
        result.error = error;
        return result;
    }
}
} // namespace

KdeShortcut::Result KdeShortcut::assign(int key, const QStringList& confirmedOwner) {
    return applyKey(key, confirmedOwner);
}

KdeShortcut::Result KdeShortcut::installMeta(const QString& record) {
    if (QFile::exists(record))
        return {{}, "Meta setup has already been recorded.", {}};
    auto result = applyKey(Qt::Key_Meta, {}, record);
    if (!result.error.isEmpty() && QFile::exists(record)) {
        const auto rollback = restoreMeta(record);
        if (!rollback.error.isEmpty())
            result.error += " " + rollback.error;
    }
    return result;
}

KdeShortcut::Result KdeShortcut::restoreMeta(const QString& record) {
    QFile file(record);
    if (!file.open(QIODevice::ReadOnly))
        return {{}, "Could not read the previous Meta assignment.", {}};
    const auto original = file.read(7);
    if (original != "free" && original != "plasma")
        return {{}, "Invalid Meta assignment record.", {}};

    try {
        const auto owner = call<QStringList>("action", {int(Qt::Key_Meta)}).mid(0, 2);
        // Keep later edits to other shortcuts on both actions. If another
        // action took Meta in the meantime, the user's newer choice wins.
        if (owner == launcher.mid(0, 2)) {
            auto keys = bindings(launcher);
            if (!keys.removeOne(meta))
                throw QString("The Meta shortcut changed during restoration.");
            write(launcher, keys);
        }
        if (original == "plasma" && call<QStringList>("action", {int(Qt::Key_Meta)}).isEmpty()) {
            const auto actions = call<QList<QStringList>>("allActionsForComponent", {QStringList{"plasmashell"}});
            const auto it = std::find_if(actions.cbegin(), actions.cend(), [](const auto& id) {
                return id.mid(0, 2) == plasmaLauncher;
            });
            if (it == actions.cend())
                throw QString("Plasma launcher unavailable. Retry restoration in Plasma.");
            auto keys = bindings(*it);
            if (!keys.contains(meta))
                keys.append(meta);
            write(*it, keys);
        }
        if (!file.remove())
            throw QString("Could not remove the Meta assignment record.");
        return {};
    } catch (const QString& error) {
        return {{}, error, {}};
    }
}
