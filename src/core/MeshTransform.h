// Draw1 - SarkCore Systems (c) 2025-2026. Experimental mesh rasteriser.
#pragma once

#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <QTransform>
#include <QVector>
#include <cmath>

namespace draw1 {

inline QVector<QPointF> meshRegularGrid(const QRectF &bounds, int columns, int rows)
{
    if (columns < 1 || rows < 1 || columns > 30 || rows > 30 || !bounds.isValid())
        return {};
    QVector<QPointF> points;
    points.reserve((columns + 1) * (rows + 1));
    for (int y = 0; y <= rows; ++y)
        for (int x = 0; x <= columns; ++x)
            points << QPointF(bounds.left() + bounds.width() * x / columns,
                              bounds.top() + bounds.height() * y / rows);
    return points;
}

// Paint each triangle from the untouched source. Reject folded cells before
// allocation and publish the destination only after the complete render.
inline bool renderMesh(const QImage &source, QSize size, int columns, int rows,
                       const QVector<QPointF> &points, QImage *out)
{
    if (!out || source.isNull() || source.size() != size || size.width() <= 0 || size.height() <= 0
        || quint64(size.width()) * quint64(size.height()) > 16ull * 1024 * 1024
        || columns < 1 || rows < 1 || columns > 30 || rows > 30
        || points.size() != (columns + 1) * (rows + 1))
        return false;
    for (const QPointF &p : points)
        if (!std::isfinite(p.x()) || !std::isfinite(p.y()) || std::abs(p.x()) > 32768 || std::abs(p.y()) > 32768)
            return false;
    auto cross = [](const QPointF &a, const QPointF &b, const QPointF &c) {
        return (b.x()-a.x()) * (c.y()-a.y()) - (b.y()-a.y()) * (c.x()-a.x());
    };
    auto point = [&](int x, int y) { return points[y * (columns + 1) + x]; };
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < columns; ++x) {
            const QPointF a=point(x,y), b=point(x+1,y), c=point(x,y+1), d=point(x+1,y+1);
            if (cross(a,b,d) <= 1e-6 || cross(a,d,c) <= 1e-6)
                return false;
        }
    }
    const auto regular = meshRegularGrid(QRectF(QPointF(0,0), QSizeF(size)), columns, rows);
    if (points == regular) { *out = source; return true; }
    QImage result(size, QImage::Format_ARGB32_Premultiplied);
    if (result.isNull()) return false;
    result.fill(Qt::transparent);
    QPainter painter(&result);
    if (!painter.isActive()) return false;
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    auto triangle = [&](const QPointF &s0, const QPointF &s1, const QPointF &s2,
                        const QPointF &d0, const QPointF &d1, const QPointF &d2) {
        QPolygonF from, to;
        from << s0 << s1 << s1+s2-s0 << s2;
        to << d0 << d1 << d1+d2-d0 << d2;
        QTransform transform;
        if (!QTransform::quadToQuad(from, to, transform)) return false;
        QPainterPath clip;
        clip.moveTo(d0); clip.lineTo(d1); clip.lineTo(d2); clip.closeSubpath();
        painter.save();
        painter.setClipPath(clip);
        painter.setWorldTransform(transform);
        painter.drawImage(QPointF(0,0), source);
        painter.restore();
        return true;
    };
    for (int y = 0; y < rows; ++y) for (int x = 0; x < columns; ++x) {
        const QPointF a=regular[y*(columns+1)+x], b=regular[y*(columns+1)+x+1];
        const QPointF c=regular[(y+1)*(columns+1)+x], d=regular[(y+1)*(columns+1)+x+1];
        if (!triangle(a,b,d,point(x,y),point(x+1,y),point(x+1,y+1))
            || !triangle(a,d,c,point(x,y),point(x+1,y+1),point(x,y+1))) return false;
    }
    painter.end();
    *out = std::move(result);
    return true;
}
} // namespace draw1
