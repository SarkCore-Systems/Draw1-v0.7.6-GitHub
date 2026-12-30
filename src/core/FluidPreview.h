// Draw1 - SarkCore Systems (c) 2025-2026. Experimental fluid preview only.
#pragma once

#include "FluidPaint.h"
#include <QImage>
#include <QRect>
#include <QtGlobal>
#include <cmath>

namespace draw1 {

// Renders a transparent crop from a snapshot. This provisional linear-RGB
// mixture and opacity response are not a physical pigment model.
inline bool renderFluidPreview(const FluidSnapshot &snapshot, std::size_t maxTiles,
                               const QRect &region, QImage &out)
{
    if (region.x() < 0 || region.y() < 0 || region.width() <= 0 || region.height() <= 0
        || qint64(region.x()) + region.width() > snapshot.width
        || qint64(region.y()) + region.height() > snapshot.height
        || quint64(region.width()) * quint64(region.height()) > 16ull * 1024 * 1024)
        return false;
    FluidSurface verifier(snapshot.width, snapshot.height, maxTiles);
    if (!verifier.restore(snapshot)) return false;
    try {
        QImage result(region.size(), QImage::Format_ARGB32_Premultiplied);
        if (result.isNull()) return false;
        result.fill(Qt::transparent);
        const auto srgb = [](double linear) {
            const double encoded = linear <= 0.0031308 ? 12.92 * linear : 1.055 * std::pow(linear, 1.0 / 2.4) - 0.055;
            return std::clamp(qRound(encoded * 255.0), 0, 255);
        };
        for (const auto &record : snapshot.cells) {
            const FluidCell &cell = record.value;
            const double pigment = cell.pigment + cell.depositedPigment;
            const double red = cell.red + cell.depositedRed;
            const double green = cell.green + cell.depositedGreen;
            const double blue = cell.blue + cell.depositedBlue;
            if (!std::isfinite(pigment) || !std::isfinite(red) || !std::isfinite(green) || !std::isfinite(blue))
                return false;
            if (pigment == 0.0 || !region.contains(record.x, record.y)) continue;
            const int alpha = std::clamp(qRound(-std::expm1(-pigment) * 255.0), 0, 255);
            const QRgb pixel = qPremultiply(qRgba(srgb(red / pigment), srgb(green / pigment), srgb(blue / pigment), alpha));
            result.setPixel(record.x - region.x(), record.y - region.y(), pixel);
        }
        out = std::move(result);
        return true;
    } catch (const std::bad_alloc &) { return false; }
}
} // namespace draw1
