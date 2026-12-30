// Draw1 - SarkCore Systems (c) 2025-2026. Experimental pen tilt mapping.
#pragma once
#include <QPointF>
#include <QTransform>
#include <algorithm>
#include <cmath>

namespace draw1 {
struct PenTilt {
    bool available = false;
    double strength = 0.0;
    QPointF direction;
};

// Maps screen/view-space tilt into canvas-space direction. 60 degrees is an
// artistic normalisation, not a claim about a particular tablet's calibration.
// The caller must supply a real device-capability flag and the canvas-to-view
// transform. On failure the previously returned result remains untouched.
inline bool mapPenTilt(bool available, double xDegrees, double yDegrees,
                       const QTransform &canvasToView, PenTilt &out) noexcept
{
    if (!available) { out = {}; return true; }
    if (!std::isfinite(xDegrees) || !std::isfinite(yDegrees)) return false;
    const double x = std::clamp(xDegrees, -60.0, 60.0);
    const double y = std::clamp(yDegrees, -60.0, 60.0);
    const double length = std::hypot(x, y);
    PenTilt result; result.available = true;
    result.strength = std::min(1.0, length / 60.0);
    if (length > 1e-12) {
        bool invertible = false;
        const QTransform inverse = canvasToView.inverted(&invertible);
        if (!invertible || !inverse.isAffine()) return false;
        const QPointF p = inverse.map(QPointF(x, y)) - inverse.map(QPointF(0, 0));
        const double magnitude = std::hypot(p.x(), p.y());
        if (!std::isfinite(magnitude) || magnitude < 1e-12) return false;
        result.direction = p / magnitude;
    }
    out = result;
    return true;
}
} // namespace draw1
