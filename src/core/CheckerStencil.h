// Draw1 - SarkCore Systems (c) 2025-2026. Experimental checker selection.
#pragma once
#include <QImage>
#include <QPoint>
#include <QSize>
#include <QtGlobal>
#include <functional>
#include <utility>

namespace draw1 {
enum class CheckerStatus { Succeeded, Cancelled, Invalid, Failed };
inline CheckerStatus makeCheckerStencil(QSize canvas, QSize cell, QPoint origin, bool reverse,
                                        const QImage &limit, QImage &out,
                                        const std::function<bool()> &cancel = {})
{
    if (canvas.width() < 1 || canvas.height() < 1 || quint64(canvas.width()) * quint64(canvas.height()) > 16ull * 1024 * 1024
        || cell.width() < 1 || cell.height() < 1 || cell.width() > 8192 || cell.height() > 8192
        || (!limit.isNull() && (limit.size() != canvas || limit.format() != QImage::Format_Grayscale8)))
        return CheckerStatus::Invalid;
    const auto floorDivide = [](qint64 a, qint64 b) { const qint64 q = a / b, r = a % b; return q - (r < 0 ? 1 : 0); };
    try {
        if (cancel && cancel()) return CheckerStatus::Cancelled;
        QImage result(canvas, QImage::Format_Grayscale8);
        if (result.isNull()) return CheckerStatus::Failed;
        for (int y = 0; y < canvas.height(); ++y) {
            if (cancel && cancel()) return CheckerStatus::Cancelled;
            uchar *dst = result.scanLine(y);
            const uchar *src = limit.isNull() ? nullptr : limit.constScanLine(y);
            const qint64 row = floorDivide(qint64(y) - origin.y(), cell.height());
            for (int x = 0; x < canvas.width(); ++x) {
                const qint64 col = floorDivide(qint64(x) - origin.x(), cell.width());
                const bool selected = ((col + row) % 2 == 0) != reverse;
                dst[x] = selected ? (src ? src[x] : 255) : 0;
            }
        }
        if (cancel && cancel()) return CheckerStatus::Cancelled;
        out = std::move(result);
        return CheckerStatus::Succeeded;
    } catch (...) { return CheckerStatus::Failed; }
}
} // namespace draw1
