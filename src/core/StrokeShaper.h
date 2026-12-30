// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#pragma once

#include <QPointF>
#include <QVector>

namespace draw1 {

// ---------------------------------------------------------------------------
// Predictive Stroke: when the pen lifts, a stroke that was meant to be a
// straight line, a circle, an oval or a simple polygon is replaced by the clean
// shape; anything else is smoothed. Pure functions, so they can be tested alone.
// ---------------------------------------------------------------------------

enum class ShapeKind { None, Line, Circle, Ellipse, Polygon };

struct ShapeResult {
    ShapeKind kind = ShapeKind::None;
    QVector<QPointF> outline; // the clean shape as a polyline (closed shapes end where they start)
    int corners = 0;          // polygon only
};

// level: 1 = only near-perfect shapes are recognised ... 3 = generous
ShapeResult recogniseShape(const QVector<QPointF> &points, int level);

// Evens out the wobble of a freehand stroke; the ends stay where they were.
// Pressures (same length as points) are smoothed a little too.
QVector<QPointF> smoothPath(const QVector<QPointF> &points, QVector<double> *pressures, int level);

// ---------------------------------------------------------------------------
// Perspective guides
// ---------------------------------------------------------------------------

struct PerspectiveGuides {
    int mode = 0;          // 0 = off, 1, 2 or 3-point perspective
    QPointF vp[3];         // vanishing points, picture coordinates
};

// The guide line a stroke starting at `start` and heading for `current` should follow.
// Candidates: towards each vanishing point, plus verticals (1 and 2-point) and
// horizontals (1-point). Returns false when the guides are off or nothing has moved yet.
bool snapDirection(const PerspectiveGuides &guides, const QPointF &start, const QPointF &current, QPointF *direction);

// The point on the line through `origin` with unit `direction` closest to `p`.
QPointF projectOnto(const QPointF &p, const QPointF &origin, const QPointF &direction);

} // namespace draw1
