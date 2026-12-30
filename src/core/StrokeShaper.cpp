// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#include "StrokeShaper.h"

#include <algorithm>
#include <cmath>
#include <functional>

namespace draw1 {

namespace {

const double kPi = 3.14159265358979323846;

double dist(const QPointF &a, const QPointF &b) { return std::hypot(a.x() - b.x(), a.y() - b.y()); }

double distToSegment(const QPointF &p, const QPointF &a, const QPointF &b)
{
    const QPointF ab = b - a;
    const double len2 = ab.x() * ab.x() + ab.y() * ab.y();
    if (len2 < 1e-12)
        return dist(p, a);
    const double t = std::clamp(((p.x() - a.x()) * ab.x() + (p.y() - a.y()) * ab.y()) / len2, 0.0, 1.0);
    return dist(p, a + ab * t);
}

double pathLength(const QVector<QPointF> &pts)
{
    double l = 0.0;
    for (int i = 1; i < pts.size(); ++i)
        l += dist(pts[i - 1], pts[i]);
    return l;
}

// Douglas-Peucker: the few points that keep the path within `eps`.
void simplify(const QVector<QPointF> &pts, int first, int last, double eps, QVector<int> &keep)
{
    double worst = 0.0;
    int at = -1;
    for (int i = first + 1; i < last; ++i) {
        const double d = distToSegment(pts[i], pts[first], pts[last]);
        if (d > worst) {
            worst = d;
            at = i;
        }
    }
    if (at >= 0 && worst > eps) {
        simplify(pts, first, at, eps, keep);
        keep.push_back(at);
        simplify(pts, at, last, eps, keep);
    }
}

// Angle at corner b, in degrees (180 = straight on).
double cornerAngle(const QPointF &a, const QPointF &b, const QPointF &c)
{
    const QPointF u = a - b, v = c - b;
    const double nu = std::hypot(u.x(), u.y()), nv = std::hypot(v.x(), v.y());
    if (nu < 1e-9 || nv < 1e-9)
        return 180.0;
    const double cosA = std::clamp((u.x() * v.x() + u.y() * v.y()) / (nu * nv), -1.0, 1.0);
    return std::acos(cosA) * 180.0 / kPi;
}

} // namespace

ShapeResult recogniseShape(const QVector<QPointF> &input, int level)
{
    ShapeResult none;
    level = std::clamp(level, 1, 3);
    // drop repeated samples
    QVector<QPointF> pts;
    for (const QPointF &p : input) {
        if (!std::isfinite(p.x()) || !std::isfinite(p.y()))
            return none;
        if (pts.isEmpty() || dist(pts.last(), p) > 0.3)
            pts.push_back(p);
    }
    if (pts.size() < 6)
        return none;
    double minX = pts[0].x(), maxX = minX, minY = pts[0].y(), maxY = minY;
    for (const QPointF &p : pts) {
        minX = std::min(minX, p.x());
        maxX = std::max(maxX, p.x());
        minY = std::min(minY, p.y());
        maxY = std::max(maxY, p.y());
    }
    const double size = std::max(maxX - minX, maxY - minY);
    if (size < 12.0)
        return none;
    const double length = pathLength(pts);

    // ---- straight line
    const double lineTol[] = { 0.0, 0.022, 0.035, 0.055 };
    const double chord = dist(pts.first(), pts.last());
    if (chord > 0.9 * length) {
        double worst = 0.0;
        for (const QPointF &p : pts)
            worst = std::max(worst, distToSegment(p, pts.first(), pts.last()));
        if (worst <= lineTol[level] * chord + 1.0) {
            ShapeResult r;
            r.kind = ShapeKind::Line;
            r.outline = { pts.first(), pts.last() };
            return r;
        }
    }

    // ---- closed shapes: the stroke ends near where it began
    const double closeTol[] = { 0.0, 0.16, 0.24, 0.32 };
    if (chord > closeTol[level] * size || length < 2.2 * size)
        return none;

    // polygon: a few straight sides with clear corners
    {
        QVector<QPointF> loop = pts;
        loop.push_back(pts.first());
        QVector<int> keep{ 0 };
        const double eps = (0.045 + 0.015 * level) * size;
        simplify(loop, 0, int(loop.size()) - 1, eps, keep);
        keep.push_back(int(loop.size()) - 1);
        QVector<QPointF> corners;
        for (int i : keep) {
            if (corners.isEmpty() || dist(corners.last(), loop[i]) > 0.12 * size)
                corners.push_back(loop[i]);
        }
        if (corners.size() > 2 && dist(corners.first(), corners.last()) < 0.12 * size)
            corners.removeLast(); // the closing point is the first corner again
        // the start of the stroke is rarely a real corner: drop it if it lies on a straight side
        if (corners.size() >= 4 && cornerAngle(corners.last(), corners.first(), corners[1]) > 150.0)
            corners.removeFirst();
        const int n = int(corners.size());
        if (n >= 3 && n <= 5) {
            bool sharp = true;
            for (int i = 0; i < n; ++i)
                sharp = sharp && cornerAngle(corners[(i + n - 1) % n], corners[i], corners[(i + 1) % n]) < 145.0;
            double worst = 0.0;
            for (const QPointF &p : pts) {
                double d = 1e9;
                for (int i = 0; i < n; ++i)
                    d = std::min(d, distToSegment(p, corners[i], corners[(i + 1) % n]));
                worst = std::max(worst, d);
            }
            if (sharp && worst <= (0.06 + 0.02 * level) * size) {
                ShapeResult r;
                r.kind = ShapeKind::Polygon;
                r.corners = n;
                r.outline = corners;
                r.outline.push_back(corners.first());
                return r;
            }
        }
    }

    // ellipse: principal axes of the path, radii from its spread. Each point is weighted
    // by the length of path around it, so the fit does not lean towards where the pen
    // slowed down and samples bunched up.
    const int np = int(pts.size());
    QVector<double> w(np);
    double wsum = 0;
    for (int i = 0; i < np; ++i) {
        const QPointF &prev = pts[(i + np - 1) % np], &next = pts[(i + 1) % np];
        w[i] = 0.5 * (dist(prev, pts[i]) + dist(pts[i], next)) + 1e-6;
        wsum += w[i];
    }
    double cx = 0, cy = 0;
    for (int i = 0; i < np; ++i) {
        cx += pts[i].x() * w[i];
        cy += pts[i].y() * w[i];
    }
    cx /= wsum;
    cy /= wsum;
    double sxx = 0, syy = 0, sxy = 0;
    for (int i = 0; i < np; ++i) {
        const double dx = pts[i].x() - cx, dy = pts[i].y() - cy;
        sxx += dx * dx * w[i];
        syy += dy * dy * w[i];
        sxy += dx * dy * w[i];
    }
    sxx /= wsum;
    syy /= wsum;
    sxy /= wsum;
    const double tr = sxx + syy, det = sxx * syy - sxy * sxy;
    const double disc = std::sqrt(std::max(0.0, tr * tr / 4.0 - det));
    const double l1 = tr / 2.0 + disc, l2 = std::max(1e-9, tr / 2.0 - disc);
    const double theta = 0.5 * std::atan2(2.0 * sxy, sxx - syy);
    double a = std::sqrt(2.0 * l1), b = std::sqrt(2.0 * l2);
    const double ct = std::cos(theta), st = std::sin(theta);
    // how far the points are from the ellipse, and how much of the way round the stroke
    // goes: the arc between each pair of samples counts, so a quick stroke with few
    // samples (or a pen that reports sparsely) is judged the same as a slow one
    double err = 0.0;
    bool covered[36] = {};
    double prevAngle = 0.0;
    for (int i = 0; i < np; ++i) {
        const QPointF &p = pts[i];
        const double u = (p.x() - cx) * ct + (p.y() - cy) * st;
        const double v = -(p.x() - cx) * st + (p.y() - cy) * ct;
        err += std::abs(std::sqrt((u / a) * (u / a) + (v / b) * (v / b)) - 1.0) * w[i];
        const double ang = std::atan2(v / b, u / a);
        if (i > 0) {
            const double step = std::remainder(ang - prevAngle, 2 * kPi);
            if (std::abs(step) < kPi / 2) { // a jump across the middle is not "going round"
                const int n = std::max(1, int(std::ceil(std::abs(step) / (2 * kPi / 72))));
                for (int k = 0; k <= n; ++k) {
                    const double t = prevAngle + step * k / n;
                    const double tn = std::remainder(t, 2 * kPi);
                    covered[std::clamp(int((tn + kPi) / (2 * kPi) * 36), 0, 35)] = true;
                }
            }
        }
        prevAngle = ang;
    }
    err /= wsum;
    int around = 0;
    for (bool c : covered)
        around += c ? 1 : 0;
    const double ellTol[] = { 0.0, 0.055, 0.085, 0.12 };
    if (err > ellTol[level] || around < 31)
        return none;
    ShapeResult r;
    const bool circle = b / a > 0.86 - 0.03 * level;
    if (circle) {
        a = b = (a + b) / 2.0;
        // least-squares circle (Kasa): x^2 + y^2 + D x + E y + F = 0, about the centroid
        double m[3][4] = {};
        for (int i = 0; i < np; ++i) {
            const double x = pts[i].x() - cx, y = pts[i].y() - cy, z = x * x + y * y;
            const double row[3] = { x, y, 1.0 };
            for (int rowIndex = 0; rowIndex < 3; ++rowIndex) {
                for (int columnIndex = 0; columnIndex < 3; ++columnIndex)
                    m[rowIndex][columnIndex] += row[rowIndex] * row[columnIndex] * w[i];
                m[rowIndex][3] -= row[rowIndex] * z * w[i];
            }
        }
        bool ok = true;
        for (int col = 0; col < 3 && ok; ++col) {
            int piv = col;
            for (int rowIndex = col + 1; rowIndex < 3; ++rowIndex)
                if (std::abs(m[rowIndex][col]) > std::abs(m[piv][col]))
                    piv = rowIndex;
            if (std::abs(m[piv][col]) < 1e-12) {
                ok = false;
                break;
            }
            for (int c = 0; c < 4; ++c)
                std::swap(m[col][c], m[piv][c]);
            for (int rowIndex = 0; rowIndex < 3; ++rowIndex) {
                if (rowIndex == col)
                    continue;
                const double f = m[rowIndex][col] / m[col][col];
                for (int c = col; c < 4; ++c)
                    m[rowIndex][c] -= f * m[col][c];
            }
        }
        if (ok) {
            const double D = m[0][3] / m[0][0], E = m[1][3] / m[1][1], F = m[2][3] / m[2][2];
            const double r2 = D * D / 4 + E * E / 4 - F;
            if (r2 > 1.0 && std::abs(D) < size && std::abs(E) < size) {
                cx -= D / 2;
                cy -= E / 2;
                a = b = std::sqrt(r2);
            }
        }
    }
    r.kind = circle ? ShapeKind::Circle : ShapeKind::Ellipse;
    // start the outline where the stroke started, going the same way round
    const double u0 = (pts[0].x() - cx) * ct + (pts[0].y() - cy) * st;
    const double v0 = -(pts[0].x() - cx) * st + (pts[0].y() - cy) * ct;
    const double t0 = std::atan2(v0 / b, u0 / a);
    const QPointF p1 = pts[std::min(int(pts.size()) - 1, 4)];
    const double u1 = (p1.x() - cx) * ct + (p1.y() - cy) * st, v1 = -(p1.x() - cx) * st + (p1.y() - cy) * ct;
    const double step = std::remainder(std::atan2(v1 / b, u1 / a) - t0, 2 * kPi) >= 0 ? 1.0 : -1.0;
    const int segments = 96;
    for (int i = 0; i <= segments; ++i) {
        const double t = t0 + step * 2 * kPi * i / segments;
        const double u = a * std::cos(t), v = b * std::sin(t);
        r.outline.push_back(QPointF(cx + u * ct - v * st, cy + u * st + v * ct));
    }
    return r;
}

QVector<QPointF> smoothPath(const QVector<QPointF> &pts, QVector<double> *pressures, int level)
{
    level = std::clamp(level, 1, 3);
    const int n = int(pts.size());
    if (n < 5)
        return pts;
    const int radius = level * 3;
    const double sigma = radius / 2.0;
    QVector<QPointF> out(n);
    QVector<double> pout;
    if (pressures && pressures->size() == n)
        pout.resize(n);
    for (int i = 0; i < n; ++i) {
        // narrower towards the ends, so the stroke still starts and stops where the pen did
        const int r = std::min({ radius, i, n - 1 - i });
        double wsum = 0, x = 0, y = 0, pr = 0;
        for (int k = -r; k <= r; ++k) {
            const double w = std::exp(-(k * k) / (2.0 * sigma * sigma));
            wsum += w;
            x += pts[i + k].x() * w;
            y += pts[i + k].y() * w;
            if (!pout.isEmpty())
                pr += (*pressures)[i + k] * w;
        }
        out[i] = QPointF(x / wsum, y / wsum);
        if (!pout.isEmpty())
            pout[i] = pr / wsum;
    }
    if (!pout.isEmpty())
        *pressures = pout;
    return out;
}

bool snapDirection(const PerspectiveGuides &g, const QPointF &start, const QPointF &current, QPointF *direction)
{
    if (g.mode < 1 || g.mode > 3)
        return false;
    const QPointF m = current - start;
    const double ml = std::hypot(m.x(), m.y());
    if (ml < 1e-6)
        return false;
    QVector<QPointF> candidates;
    for (int i = 0; i < g.mode; ++i) {
        const QPointF d = g.vp[i] - start;
        const double l = std::hypot(d.x(), d.y());
        if (l > 1e-6)
            candidates.push_back(d / l);
    }
    if (g.mode <= 2)
        candidates.push_back(QPointF(0, 1));  // verticals
    if (g.mode == 1)
        candidates.push_back(QPointF(1, 0));  // horizontals
    double best = -1.0;
    QPointF chosen;
    for (const QPointF &d : candidates) {
        const double score = std::abs((m.x() * d.x() + m.y() * d.y()) / ml);
        if (score > best) {
            best = score;
            chosen = d;
        }
    }
    if (best < 0)
        return false;
    if (direction)
        *direction = chosen;
    return true;
}

QPointF projectOnto(const QPointF &p, const QPointF &origin, const QPointF &dir)
{
    const QPointF d = p - origin;
    return origin + dir * (d.x() * dir.x() + d.y() * dir.y());
}

} // namespace draw1
