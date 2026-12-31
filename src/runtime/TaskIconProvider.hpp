// SPDX-License-Identifier: MIT
#pragma once
#include <QIcon>
#include <QQuickImageProvider>
#include <QUrl>
#include <algorithm>

// A non-interactive template can inherit Disabled from its parent button.
// Request normal artwork explicitly and let TaskFace handle visual states.
class TaskIconProvider final : public QQuickImageProvider {
  public:
    TaskIconProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}
    QImage requestImage(const QString& id, QSize* size, const QSize& requested) override {
        // First path segment is the theme revision for Qt Quick's image cache.
        const auto name = QUrl::fromPercentEncoding(id.section('/', 1).toUtf8());
        if (name.isEmpty() || name.contains('/'))
            return {};
        const int extent = std::clamp(requested.isValid() ? requested.width() : 64, 1, 256);
        const auto image = QIcon::fromTheme(name).pixmap(extent, extent, QIcon::Normal, QIcon::Off).toImage();
        if (size)
            *size = image.size();
        return image;
    }
};
