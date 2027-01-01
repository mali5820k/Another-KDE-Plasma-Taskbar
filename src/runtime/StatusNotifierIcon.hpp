// SPDX-License-Identifier: MIT
#pragma once
#include <QImage>
#include <QString>
#include <QVariant>

QImage decodeStatusNotifierArgb(int width,int height,const QByteArray& bytes);
QString statusNotifierPixmapDataUrl(const QVariant& value,int targetSize);
QString statusNotifierToolTipTitle(const QVariant& value);
QString flatpakTrayId(const QByteArray& cgroup);
