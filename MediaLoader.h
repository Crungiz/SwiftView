#pragma once

#include <QImage>
#include <QSet>
#include <QSize>
#include <QString>

namespace MediaLoader {

inline const QSet<QString> IMAGE_SET = {
    "png", "jpg", "jpeg", "webp", "bmp", "ico", "tiff", "tif", "avif", "heic"
};

inline const QSet<QString> ANIM_SET = {
    "gif", "apng"
};

inline const QSet<QString> VIDEO_SET = {
    "mp4", "mkv", "webm", "mov", "avi", "m4v", "wmv", "ts", "m2ts", "flv", "3gp", "ogv"
};

bool isAnimatedFile(const QString& path);
void saveAnimCache();
QImage decodeImageFast(const QString& path, const QSize& maxBounds);

} // namespace MediaLoader
