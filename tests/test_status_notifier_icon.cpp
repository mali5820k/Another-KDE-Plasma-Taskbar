// SPDX-License-Identifier: MIT
#include "runtime/StatusNotifierIcon.hpp"
#include <QCoreApplication>
#include <cstdlib>

int main(int argc,char** argv){
    QCoreApplication app(argc,argv);
    const QByteArray bytes=QByteArray::fromRawData("\x80\x11\x22\x33",4);
    const auto image=decodeStatusNotifierArgb(1,1,bytes);
    if(image.isNull())return EXIT_FAILURE;
    if(!decodeStatusNotifierArgb(65536,65536,{}).isNull() ||
       !decodeStatusNotifierArgb(1,2,bytes).isNull())return EXIT_FAILURE;
    const auto pixel=image.pixel(0,0);
    return qAlpha(pixel)==0x80&&qRed(pixel)==0x11&&qGreen(pixel)==0x22&&qBlue(pixel)==0x33?EXIT_SUCCESS:EXIT_FAILURE;
}
