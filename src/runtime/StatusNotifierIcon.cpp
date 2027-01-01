// SPDX-License-Identifier: MIT
#include "runtime/StatusNotifierIcon.hpp"
#include <QBuffer>
#include <QDBusArgument>
#include <QRegularExpression>
#include <QVector>
#include <limits>

QImage decodeStatusNotifierArgb(int width,int height,const QByteArray& bytes) {
    if(width<=0||height<=0||width>1024||height>1024||bytes.size()!=width*height*4)return {};
    QImage image(width,height,QImage::Format_ARGB32);
    if (image.isNull()) return {};
    const auto* p=reinterpret_cast<const unsigned char*>(bytes.constData());
    for(int y=0;y<height;++y)for(int x=0;x<width;++x) {
        const int i=(y*width+x)*4;
        image.setPixel(x,y,qRgba(p[i+1],p[i+2],p[i+3],p[i]));
    }
    return image;
}

QString statusNotifierPixmapDataUrl(const QVariant& value,int targetSize) {
    if(!value.canConvert<QDBusArgument>())return {};
    const auto argument=value.value<QDBusArgument>();
    if (argument.currentSignature()!="a(iiay)") return {};
    QImage best; int bestDistance=std::numeric_limits<int>::max();
    argument.beginArray();
    while(!argument.atEnd()) {
        int width=0,height=0; QByteArray bytes;
        argument.beginStructure(); argument>>width>>height>>bytes; argument.endStructure();
        auto candidate=decodeStatusNotifierArgb(width,height,bytes);
        if(candidate.isNull())continue;
        const int distance=qAbs(qMax(width,height)-targetSize);
        if(!candidate.isNull()&&distance<bestDistance){best=candidate;bestDistance=distance;}
    }
    argument.endArray();
    if(best.isNull())return {};
    QByteArray png; QBuffer buffer(&png); buffer.open(QIODevice::WriteOnly); best.save(&buffer,"PNG");
    return "data:image/png;base64,"+QString::fromLatin1(png.toBase64());
}

QString statusNotifierToolTipTitle(const QVariant& value) {
    const auto argument = value.value<QDBusArgument>();
    if (!value.canConvert<QDBusArgument>() || argument.currentSignature() != "(sa(iiay)ss)")
        return {};
    QString icon, title, description;
    argument.beginStructure();
    argument >> icon;
    argument.asVariant(); // Skip the tooltip pixmaps. The tray uses IconPixmap.
    argument >> title >> description;
    argument.endStructure();
    return title.trimmed();
}

QString flatpakTrayId(const QByteArray& cgroup) {
    // Flatpak scopes end in a per-launch number. Keep only the stable desktop ID.
    static const QRegularExpression scope(
        R"((?:^|/)app-flatpak-([A-Za-z0-9_]+(?:\.[A-Za-z0-9_-]+){2,})-[0-9]+\.scope(?=/|\n|$))");
    auto path = QString::fromUtf8(cgroup);
    path.replace("\\x2d", "-");
    return scope.match(path).captured(1);
}
