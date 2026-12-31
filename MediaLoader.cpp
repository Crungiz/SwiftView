#include "MediaLoader.h"
#include <QBuffer>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QImageReader>
#include <QMutex>
#include <QMutexLocker>
#include <QDir>
#include <QDataStream>
#include <QStandardPaths>
#include <cstring>

#ifdef Q_OS_WIN
#include <windows.h>
#include <wincodec.h>
#endif

namespace MediaLoader {

static bool isAnimatedWebPHeader(const QString& path) {
#ifdef Q_OS_WIN
    HANDLE hFile = CreateFileW(reinterpret_cast<LPCWSTR>(path.utf16()), GENERIC_READ,
                               FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                               nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return false;
    unsigned char buf[64];
    DWORD bytesRead = 0;
    BOOL ok = ReadFile(hFile, buf, sizeof(buf), &bytesRead, nullptr);
    CloseHandle(hFile);
    if (!ok || bytesRead < 30) return false;
    if (std::memcmp(buf, "RIFF", 4) != 0 || std::memcmp(buf + 8, "WEBP", 4) != 0) return false;
    if (std::memcmp(buf + 12, "VP8X", 4) == 0) {
        return (buf[20] & 0x02) != 0;
    }
    for (DWORD i = 12; i + 4 <= bytesRead; ++i) {
        if (std::memcmp(buf + i, "ANIM", 4) == 0) return true;
    }
    return false;
#else
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;
    QByteArray hdr = f.read(64);
    if (hdr.size() < 30) return false;
    if (std::memcmp(hdr.constData(), "RIFF", 4) != 0 || std::memcmp(hdr.constData() + 8, "WEBP", 4) != 0)
        return false;
    if (std::memcmp(hdr.constData() + 12, "VP8X", 4) == 0) {
        unsigned char flags = static_cast<unsigned char>(hdr.at(20));
        if ((flags & 0x02) != 0) return true;
    }
    return hdr.contains("ANIM");
#endif
}

static QMutex s_animMutex;
static QHash<QString, bool> s_animCache;
static bool s_animCacheLoaded = false;
static bool s_animCacheDirty = false;

static QString animCacheFilePath() {
    QString dir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    QDir().mkpath(dir);
    return dir + "/webp_anim_cache.bin";
}

static void ensureAnimCacheLoaded() {
    if (s_animCacheLoaded) return;
    s_animCacheLoaded = true;
    QFile f(animCacheFilePath());
    if (f.open(QIODevice::ReadOnly)) {
        QDataStream in(&f);
        in.setVersion(QDataStream::Qt_6_0);
        quint32 magic = 0;
        in >> magic;
        if (magic == 0x53574143) {
            in >> s_animCache;
        }
    }
}

void saveAnimCache() {
    QMutexLocker lock(&s_animMutex);
    if (!s_animCacheDirty || s_animCache.isEmpty()) return;
    QFile f(animCacheFilePath());
    if (f.open(QIODevice::WriteOnly)) {
        QDataStream out(&f);
        out.setVersion(QDataStream::Qt_6_0);
        out << quint32(0x53574143) << s_animCache;
        s_animCacheDirty = false;
    }
}

bool isAnimatedFile(const QString& path) {
    int dot = path.lastIndexOf(QLatin1Char('.'));
    QString ext = (dot >= 0) ? path.mid(dot + 1).toLower() : QString();
    if (ANIM_SET.contains(ext)) return true;
    if (ext != "webp") return false;

    {
        QMutexLocker lock(&s_animMutex);
        ensureAnimCacheLoaded();
        auto it = s_animCache.constFind(path);
        if (it != s_animCache.constEnd()) return it.value();
    }

    bool anim = isAnimatedWebPHeader(path);
    {
        QMutexLocker lock(&s_animMutex);
        s_animCache.insert(path, anim);
        s_animCacheDirty = true;
    }
    return anim;
}

static QImage decodeViaWindowsWIC(const QString& path) {
#ifdef Q_OS_WIN
    thread_local bool s_com = false;
    if (!s_com) { HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED); if (SUCCEEDED(hr) || hr == RPC_E_CHANGED_MODE) s_com = true; }

    QImage out;
    IWICImagingFactory* f = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f))) && f) {
        IWICBitmapDecoder* dec = nullptr;
        if (SUCCEEDED(f->CreateDecoderFromFilename(reinterpret_cast<LPCWSTR>(path.utf16()), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &dec)) && dec) {
            IWICBitmapFrameDecode* frame = nullptr;
            if (SUCCEEDED(dec->GetFrame(0, &frame)) && frame) {
                UINT w = 0, h = 0;
                frame->GetSize(&w, &h);
                IWICFormatConverter* conv = nullptr;
                if (w > 0 && h > 0 && SUCCEEDED(f->CreateFormatConverter(&conv)) && conv) {
                    if (SUCCEEDED(conv->Initialize(frame, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeMedianCut))) {
                        QImage img(int(w), int(h), QImage::Format_ARGB32_Premultiplied);
                        if (SUCCEEDED(conv->CopyPixels(nullptr, UINT(img.bytesPerLine()), UINT(img.sizeInBytes()), img.bits()))) {
                            out = img;
                        }
                    }
                    conv->Release();
                }
                frame->Release();
            }
            dec->Release();
        }
        f->Release();
    }

    
    return out;
#else
    Q_UNUSED(path);
    return QImage();
#endif
}

QImage decodeImageFast(const QString& path, const QSize& maxBounds) {
    QImageReader reader(path);
    reader.setAutoTransform(true);
    QSize orig = reader.size();
    if (orig.isValid() && !maxBounds.isEmpty() &&
        (orig.width() > maxBounds.width() || orig.height() > maxBounds.height())) {
        reader.setScaledSize(orig.scaled(maxBounds, Qt::KeepAspectRatio));
    }

    QImage img = reader.read();
    if (img.isNull()) {
        img = decodeViaWindowsWIC(path);
    }
    if (!img.isNull() && img.format() != QImage::Format_ARGB32_Premultiplied && img.format() != QImage::Format_RGB32) {
        img = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    }
    return img;
}

} // namespace MediaLoader
