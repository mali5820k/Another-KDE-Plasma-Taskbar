// SPDX-License-Identifier: MIT
#pragma once

#include <QFileInfo>
#include <QImageReader>
#include <QPainter>
#include <QPainterPath>
#include <QQuickImageProvider>
#include <QUrl>

// Crop once on Qt's image-loading thread. This also works with the software scene graph.
class AvatarProvider final : public QQuickImageProvider {
public:
    AvatarProvider() : QQuickImageProvider(Image) {}

    QImage requestImage(const QString& id, QSize* size, const QSize&) override {
        const QUrl url(QUrl::fromPercentEncoding(QByteArray::fromBase64(id.toLatin1())));
        const QFileInfo file(url.toLocalFile());
        QImage photo;
        if (url.isLocalFile() && url.host().isEmpty() && file.isAbsolute() && file.isFile() &&
            QList<QByteArray>{"png", "jpeg", "webp"}.contains(QImageReader::imageFormat(file.absoluteFilePath()))) {
            QImageReader reader(file.absoluteFilePath());
            reader.setAutoTransform(true);
            const auto original = reader.size();
            if (!original.isEmpty() && qint64(original.width()) * original.height() <= 64000000) {
                if (original.width() > 1024 || original.height() > 1024)
                    reader.setScaledSize(original.scaled(1024, 1024, Qt::KeepAspectRatio));
                photo = reader.read();
            }
        }
        QImage result(384, 384, QImage::Format_ARGB32_Premultiplied);
        result.fill(Qt::transparent);
        QPainter painter(&result);
        painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        QPainterPath circle;
        circle.addEllipse(QRectF(result.rect()));
        painter.setClipPath(circle);
        if (photo.isNull()) {
            painter.fillRect(result.rect(), QColor("#35404e"));
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor("#d9e1eb"));
            painter.drawEllipse(QPoint(192, 138), 69, 69);
            painter.drawEllipse(QPoint(192, 363), 140, 130);
        } else {
            const int side = std::min(photo.width(), photo.height());
            painter.drawImage(result.rect(), photo, QRect((photo.width() - side) / 2, (photo.height() - side) / 2, side, side));
        }
        if (size)
            *size = result.size();
        return result;
    }
};
