// Draw1 - SarkCore Systems (c) 2025-2026. Experimental painted patterns.
#pragma once
#include <QColor>
#include <QImage>
#include <QVector>
#include <QPolygonF>
#include <cmath>
#include <limits>
#include <functional>
#include <utility>

namespace draw1 {
enum class GridPatchStyle { Grid, Rectangles, Triangles, Hexagons, Polygons };
enum class GridPatchStatus { Succeeded, Cancelled, Invalid, Failed };
struct GridPatchOptions {
    GridPatchStyle style = GridPatchStyle::Grid;
    int cellWidth = 64, cellHeight = 64, lineWidth = 1;
    int sides = 5, gap = 4;
    QColor lineColor = Qt::black;
    QVector<QColor> palette;
};

// Returns a complete owned image only on success. Selection is grayscale8;
// null means the full canvas. Pixel arithmetic uses premultiplied alpha.
inline GridPatchStatus renderGridPatch(const QImage &source, const QImage &mask,
                                      const GridPatchOptions &o, QImage &out,
                                      const std::function<bool()> &cancel = {})
{
    const int w = source.width(), h = source.height();
    if (source.isNull() || source.format() != QImage::Format_ARGB32_Premultiplied
        || w <= 0 || h <= 0 || quint64(w) * quint64(h) > 16ull * 1024 * 1024
        || o.cellWidth < 2 || o.cellHeight < 2 || o.cellWidth > 8192 || o.cellHeight > 8192
        || o.lineWidth < 0 || o.lineWidth > qMin(o.cellWidth, o.cellHeight) / 2
        || !o.lineColor.isValid() || (o.style != GridPatchStyle::Grid && o.palette.isEmpty())
        || o.palette.size() > 32 || o.sides < 3 || o.sides > 12 || o.gap < 0
        || (o.style == GridPatchStyle::Polygons && o.gap >= qMin(o.cellWidth, o.cellHeight) - 1)
        || ((o.style == GridPatchStyle::Polygons || o.style == GridPatchStyle::Hexagons) && quint64(w) * quint64(h) > 4ull * 1024 * 1024)
        || (!mask.isNull() && (mask.size() != source.size() || mask.format() != QImage::Format_Grayscale8)))
        return GridPatchStatus::Invalid;
    for (const QColor &color : o.palette) if (!color.isValid()) return GridPatchStatus::Invalid;
    if (o.style != GridPatchStyle::Grid && o.style != GridPatchStyle::Rectangles && o.style != GridPatchStyle::Triangles
        && o.style != GridPatchStyle::Hexagons && o.style != GridPatchStyle::Polygons)
        return GridPatchStatus::Invalid;
    try {
        if (cancel && cancel()) return GridPatchStatus::Cancelled;
        QImage result = source.copy();
        if (result.isNull()) return GridPatchStatus::Failed;
        QPolygonF polygon;
        if (o.style == GridPatchStyle::Polygons) {
            const double radius = (qMin(o.cellWidth, o.cellHeight) - o.gap) / 2.0;
            for (int i = 0; i < o.sides; ++i) {
                const double angle = -1.5707963267948966 + 6.283185307179586 * i / o.sides;
                polygon << QPointF(o.cellWidth / 2.0 + radius * std::cos(angle),
                                   o.cellHeight / 2.0 + radius * std::sin(angle));
            }
        }
        for (int y = 0; y < h; ++y) {
            if (cancel && cancel()) return GridPatchStatus::Cancelled;
            auto *target = reinterpret_cast<QRgb *>(result.scanLine(y));
            const uchar *selection = mask.isNull() ? nullptr : mask.constScanLine(y);
            for (int x = 0; x < w; ++x) {
                const int coverage = selection ? selection[x] : 255;
                if (!coverage) continue;
                const int u = x % o.cellWidth, v = y % o.cellHeight;
                const qint64 diagonal = qint64(u) * o.cellHeight + qint64(v) * o.cellWidth;
                bool line = o.lineWidth > 0 && (u < o.lineWidth || v < o.lineWidth
                    || (o.style == GridPatchStyle::Triangles && qAbs(diagonal - qint64(o.cellWidth) * o.cellHeight)
                        < qint64(o.lineWidth) * qMin(o.cellWidth, o.cellHeight)));
                if (!line && o.style == GridPatchStyle::Grid) continue;
                int index = (x / o.cellWidth + y / o.cellHeight) % qMax(1, int(o.palette.size()));
                if (o.style == GridPatchStyle::Triangles && !line &&
                    qint64(u) * o.cellHeight + qint64(v) * o.cellWidth >= qint64(o.cellWidth) * o.cellHeight)
                    index = (index + 1) % int(o.palette.size());
                if (o.style == GridPatchStyle::Polygons) {
                    if (!polygon.containsPoint(QPointF(u + 0.5, v + 0.5), Qt::OddEvenFill)) continue;
                    line = false;
                    if (o.lineWidth > 0) {
                        for (int i = 0; i < polygon.size(); ++i) {
                            const QPointF a = polygon[i], b = polygon[(i + 1) % polygon.size()];
                            const double dx = b.x()-a.x(), dy = b.y()-a.y();
                            const double dist = std::abs(dx * (v + 0.5 - a.y()) - dy * (u + 0.5 - a.x())) / std::hypot(dx, dy);
                            if (dist < o.lineWidth) { line = true; break; }
                        }
                    }
                } else if (o.style == GridPatchStyle::Hexagons) {
                    const double radius = o.cellWidth / 2.0, stepX = 1.5 * radius;
                    const double stepY = 1.7320508075688772 * radius;
                    const int baseCol = int(std::floor((x + 0.5) / stepX));
                    double best = std::numeric_limits<double>::max(), second = best;
                    int chosenCol = 0, chosenRow = 0;
                    for (int col = baseCol - 1; col <= baseCol + 1; ++col) {
                        const double shift = (col & 1) ? stepY / 2.0 : 0.0;
                        const int baseRow = int(std::floor((y + 0.5 - shift) / stepY));
                        for (int row = baseRow - 1; row <= baseRow + 1; ++row) {
                            const double dx = x + 0.5 - col * stepX, dy = y + 0.5 - (row * stepY + shift);
                            const double dist = dx * dx + dy * dy;
                            if (dist < best) { second = best; best = dist; chosenCol = col; chosenRow = row; }
                            else if (dist < second) second = dist;
                        }
                    }
                    index = ((chosenCol + chosenRow) % int(o.palette.size()) + int(o.palette.size())) % int(o.palette.size());
                    line = o.lineWidth > 0 && (second - best) < 2.0 * stepY * o.lineWidth;
                }
                const QColor c = line ? o.lineColor : o.palette[index];
                const int a = (c.alpha() * coverage + 127) / 255;
                const QRgb d = target[x];
                const int inv = 255 - a;
                const auto channel = [a, inv](int s, int d) { return (s * a + d * inv + 127) / 255; };
                target[x] = qRgba(channel(c.red(), qRed(d)), channel(c.green(), qGreen(d)),
                                  channel(c.blue(), qBlue(d)), a + (qAlpha(d) * inv + 127) / 255);
            }
        }
        if (cancel && cancel()) return GridPatchStatus::Cancelled;
        out = std::move(result);
        return GridPatchStatus::Succeeded;
    } catch (...) { return GridPatchStatus::Failed; }
}
} // namespace draw1
