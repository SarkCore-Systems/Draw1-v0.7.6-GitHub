// Draw1 - SarkCore Systems (c) 2025-2026. Active-layer greyscale conversion.
#pragma once

#include <QImage>
#include <QtGlobal>
#include <functional>

namespace draw1 {
enum class GreyscaleStatus { Succeeded, Cancelled, Invalid, Failed };

// Uses Qt's simple sRGB-weighted luminance approximation on premultiplied
// pixels. Alpha is unchanged; this is not an ICC-managed colour conversion.
inline GreyscaleStatus convertLayerToGreyscale(const QImage &source, QImage &out, bool &changed,
                                               const std::function<bool()> &cancel = {})
{
    if (source.isNull() || source.format() != QImage::Format_ARGB32_Premultiplied
        || source.width() <= 0 || source.height() <= 0
        || quint64(source.width()) * quint64(source.height()) > 16ull * 1024 * 1024)
        return GreyscaleStatus::Invalid;
    try {
        if (cancel && cancel()) return GreyscaleStatus::Cancelled;
        QImage result(source.size(), QImage::Format_ARGB32_Premultiplied);
        if (result.isNull()) return GreyscaleStatus::Failed;
        bool anyChanged = false;
        for (int y = 0; y < source.height(); ++y) {
            if (cancel && cancel()) return GreyscaleStatus::Cancelled;
            const auto *input = reinterpret_cast<const QRgb *>(source.constScanLine(y));
            auto *target = reinterpret_cast<QRgb *>(result.scanLine(y));
            for (int x = 0; x < source.width(); ++x) {
                const QRgb pixel = input[x];
                if (qRed(pixel) > qAlpha(pixel) || qGreen(pixel) > qAlpha(pixel) || qBlue(pixel) > qAlpha(pixel))
                    return GreyscaleStatus::Invalid;
                const int value = qGray(pixel);
                const QRgb grey = qRgba(value, value, value, qAlpha(pixel));
                target[x] = grey;
                anyChanged = anyChanged || grey != pixel;
            }
        }
        if (cancel && cancel()) return GreyscaleStatus::Cancelled;
        out = anyChanged ? std::move(result) : source;
        changed = anyChanged;
        return GreyscaleStatus::Succeeded;
    } catch (...) { return GreyscaleStatus::Failed; }
}
} // namespace draw1
