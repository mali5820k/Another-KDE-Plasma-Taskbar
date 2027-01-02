// SPDX-License-Identifier: MIT
#pragma once

#include <QStringList>

namespace KdeShortcut {
struct Result {
    QString current;
    QString error;
    QStringList conflict;
};
// Blocking D-Bus operations. Call from a worker thread.
Result read();
Result assign(int key, const QStringList& confirmedOwner);
Result installMeta(const QString& record);
Result restoreMeta(const QString& record);
QString label(int key);
} // namespace KdeShortcut
