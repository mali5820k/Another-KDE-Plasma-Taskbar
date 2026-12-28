// SPDX-License-Identifier: MIT
#pragma once

#include <QCryptographicHash>
#include <QString>

namespace akpt::runtime {
inline QString serviceNameForPanel(const QString& panelId) {
    const auto digest=QCryptographicHash::hash(panelId.toUtf8(),QCryptographicHash::Sha256).toHex().left(20);
    return "org.akpt.PanelRuntime.p"+QString::fromLatin1(digest);
}
}
