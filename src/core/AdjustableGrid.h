// Draw1 - SarkCore Systems (c) 2025-2026. Adjustable line-grid renderer.
#pragma once
#include <QColor>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <algorithm>
#include <cmath>
#include <functional>
#include <utility>

namespace draw1 {
enum class AdjustableGridStatus { Succeeded, Cancelled, Invalid, Failed };
struct AdjustableGridOptions {
    int cellWidth = 64, cellHeight = 64, lineWidth = 1;
    double angleDegrees = 0.0, waveAmplitude = 0.0, wavePeriod = 256.0;
    QColor color = Qt::black;
};

inline bool adjustableGridWithinWorkLimit(QSize size, const AdjustableGridOptions &o) noexcept
{
    if (size.width() < 1 || size.height() < 1 || size.width() > 8192 || size.height() > 8192
        || o.cellWidth < 4 || o.cellHeight < 4 || o.cellWidth > 2048 || o.cellHeight > 2048
        || o.lineWidth < 1 || o.lineWidth > qMin(o.cellWidth, o.cellHeight) / 2
        || !std::isfinite(o.waveAmplitude) || std::abs(o.waveAmplitude) > 512
        || !std::isfinite(o.wavePeriod) || o.wavePeriod < 20 || o.wavePeriod > 4096)
        return false;
    const double extent = std::hypot(double(size.width()), double(size.height())) + std::abs(o.waveAmplitude) + o.lineWidth + 8.0;
    const double step = std::min(4.0, o.wavePeriod / 32.0);
    const qint64 nx = qint64(std::ceil(extent / o.cellWidth)), ny = qint64(std::ceil(extent / o.cellHeight));
    const qint64 pieces = qint64(std::ceil(2 * extent / step));
    return (2 * ny + 1) * pieces + (2 * nx + 1) * pieces <= 1000000;
}
inline AdjustableGridStatus renderAdjustableGrid(const QImage &source, const QImage &selection,
                                                  const AdjustableGridOptions &o, QImage &out,
                                                  const std::function<bool()> &cancel = {})
{
    const int w = source.width(), h = source.height();
    if (source.isNull() || source.format() != QImage::Format_ARGB32_Premultiplied || w < 1 || h < 1
        || quint64(w) * quint64(h) > 16ull * 1024 * 1024 || o.cellWidth < 4 || o.cellHeight < 4
        || o.cellWidth > 2048 || o.cellHeight > 2048 || o.lineWidth < 1
        || o.lineWidth > qMin(o.cellWidth, o.cellHeight) / 2 || !o.color.isValid()
        || !std::isfinite(o.angleDegrees) || !std::isfinite(o.waveAmplitude) || !std::isfinite(o.wavePeriod)
        || std::abs(o.angleDegrees) > 360 || std::abs(o.waveAmplitude) > 512 || o.wavePeriod < 20 || o.wavePeriod > 4096
        || (!selection.isNull() && (selection.size() != source.size() || selection.format() != QImage::Format_Grayscale8)))
        return AdjustableGridStatus::Invalid;
    const double extent = std::hypot(double(w), double(h)) + std::abs(o.waveAmplitude) + o.lineWidth + 8.0;
    const double step = std::min(4.0, o.wavePeriod / 32.0);
    const qint64 nx = qint64(std::ceil(extent / o.cellWidth)), ny = qint64(std::ceil(extent / o.cellHeight));
    const qint64 pieces = qint64(std::ceil(2 * extent / step));
    if (!adjustableGridWithinWorkLimit(source.size(), o)) return AdjustableGridStatus::Invalid;
    try {
        if (cancel && cancel()) return AdjustableGridStatus::Cancelled;
        QImage lines(source.size(), QImage::Format_ARGB32_Premultiplied);
        if (lines.isNull()) return AdjustableGridStatus::Failed;
        lines.fill(Qt::transparent);
        QPainter painter(&lines);
        if (!painter.isActive()) return AdjustableGridStatus::Failed;
        painter.setRenderHint(QPainter::Antialiasing, false);
        painter.setPen(QPen(Qt::white, o.lineWidth, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
        const double angle = o.angleDegrees * 3.14159265358979323846 / 180.0;
        const double c = std::cos(angle), s = std::sin(angle), cx = w / 2.0, cy = h / 2.0;
        const auto point = [&](double u, double v) {
            const double y = v + o.waveAmplitude * std::sin(6.283185307179586 * u / o.wavePeriod);
            return QPointF(cx + c*u - s*y, cy + s*u + c*y);
        };
        for (qint64 row = -ny; row <= ny; ++row) {
            if (cancel && cancel()) return AdjustableGridStatus::Cancelled;
            QPainterPath path; const double v = row * o.cellHeight;
            path.moveTo(point(-extent, v));
            for (qint64 k = 1; k <= pieces; ++k) path.lineTo(point(-extent + 2 * extent * k / pieces, v));
            painter.drawPath(path);
        }
        for (qint64 col = -nx; col <= nx; ++col) {
            if (cancel && cancel()) return AdjustableGridStatus::Cancelled;
            const double u = col * o.cellWidth;
            painter.drawLine(point(u, -extent), point(u, extent));
        }
        painter.end();
        QImage result = source.copy();
        if (result.isNull()) return AdjustableGridStatus::Failed;
        for (int y = 0; y < h; ++y) {
            if (cancel && cancel()) return AdjustableGridStatus::Cancelled;
            auto *dst = reinterpret_cast<QRgb *>(result.scanLine(y));
            const auto *ink = reinterpret_cast<const QRgb *>(lines.constScanLine(y));
            const uchar *mask = selection.isNull() ? nullptr : selection.constScanLine(y);
            for (int x = 0; x < w; ++x) {
                const int coverage = (qAlpha(ink[x]) * (mask ? mask[x] : 255) + 127) / 255;
                const int a = (o.color.alpha() * coverage + 127) / 255;
                if (!a) continue;
                const QRgb d = dst[x]; const int inv = 255 - a;
                const auto blend = [a, inv](int v, int d) { return (v*a + d*inv + 127) / 255; };
                dst[x] = qRgba(blend(o.color.red(), qRed(d)), blend(o.color.green(), qGreen(d)),
                               blend(o.color.blue(), qBlue(d)), a + (qAlpha(d)*inv + 127)/255);
            }
        }
        if (cancel && cancel()) return AdjustableGridStatus::Cancelled;
        out = std::move(result);
        return AdjustableGridStatus::Succeeded;
    } catch (...) { return AdjustableGridStatus::Failed; }
}
} // namespace draw1
