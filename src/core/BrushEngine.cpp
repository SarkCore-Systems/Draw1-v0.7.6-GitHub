// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#include "BrushEngine.h"
#include "Surfaces.h"

#include "Document.h"

#include <algorithm>
#include <cmath>

namespace draw1 {

namespace {
const double kPi = 3.14159265358979323846;
}

double BrushEngine::random()
{
    m_rng ^= m_rng << 13;
    m_rng ^= m_rng >> 17;
    m_rng ^= m_rng << 5;
    return double(m_rng & 0xFFFFFF) / double(0xFFFFFF);
}

bool BrushEngine::begin(Document *doc, const BrushPreset &brush, const QColor &color, const StrokeOptions &options)
{
    if (!doc || m_doc)
        return false;
    if (!doc->beginStroke(brush.kind, color, brush.opacity))
        return false;
    m_doc = doc;
    m_brush = brush;
    m_opt = options;
    restart();
    return true;
}

bool BrushEngine::beginClone(Document *doc, const BrushPreset &brush, const StrokeOptions &options)
{
    if (!doc || m_doc || brush.kind != StrokeKind::Clone)
        return false;
    m_doc = doc; // Document::beginCloneStroke has already opened the transactional stroke.
    m_brush = brush;
    m_opt = options;
    restart();
    return true;
}

void BrushEngine::restart()
{
    m_count = 0;
    m_carry = 0.0;
    m_dirty.clear();
    m_shape = false;
    m_distance = 0.0;
    m_speed = 0.0;
    m_dir = QPointF(1, 0);
    m_haveDir = false;
    m_rng = 0x2545F491u;
    m_queue.clear();

    m_deferred = false;
    m_dirty.clear();

    // Bristles: every hair carries a different amount of paint, and a few carry almost none.
    m_bristles.clear();
    if (m_brush.bristles > 0.001 && m_brush.kind != StrokeKind::Smudge) {
        const int count = std::clamp(int(std::lround(m_brush.bristleCount)), 2, 64);
        // with few hairs each one is distinct, with many they lie against their neighbours
        const float blend = count >= 24 ? 0.2f : 0.0f;
        QVector<float> raw(count);
        for (float &v : raw)
            v = random() < 0.14 ? float(0.05 + 0.2 * random()) : float(0.45 + 0.55 * random());
        if (count < 24) { // few hairs: a gap on each side of every hair, so they read as separate strands
            QVector<float> spaced(count * 2 - 1, 0.0f);
            for (int i = 0; i < count; ++i)
                spaced[i * 2] = raw[i];
            raw = spaced;
        }
        const int n = int(raw.size());
        m_bristles.resize(n);
        for (int i = 0; i < n; ++i) {
            const float l = raw[std::max(0, i - 1)], r = raw[std::min(n - 1, i + 1)];
            m_bristles[i] = blend * l + (1.0f - 2.0f * blend) * raw[i] + blend * r;
        }
        m_bristlesNow = m_bristles;
    }
}

double BrushEngine::diameterFor(double pressure) const
{
    const double p = std::pow(std::clamp(pressure, 0.0, 1.0), m_brush.pressureGamma);
    return std::max(0.3, m_brush.size * (m_brush.sizeMinRatio + (1.0 - m_brush.sizeMinRatio) * p));
}

// Distance between dabs. A flat tip needs them closer together so its thin side stays smooth.
double BrushEngine::stepFor(double pressure) const
{
    const double thin = std::clamp(m_brush.roundness, 0.3, 1.0);
    return std::max(0.3, m_brush.spacing * diameterFor(pressure) * thin);
}

bool BrushEngine::holdsTail() const
{
    return !m_shape && m_brush.taperOut > 0.0 && m_brush.kind != StrokeKind::Smudge;
}

void BrushEngine::stamp(const QPointF &pos, double pressure)
{
    if (!holdsTail()) {
        stampNow(pos, pressure, -1.0);
        return;
    }
    m_queue.push_back({ pos, pressure, m_distance, m_speed, m_dir, m_haveDir });
    releaseQueue(false);
}

// Lays the held-back dabs that are now far enough behind the pen (all of them when the pen
// has lifted, the last ones thinner and thinner). Each is laid with the stroke as it was
// when it was due, so it is exactly the dab it would have been.
void BrushEngine::releaseQueue(bool all)
{
    const double hold = m_brush.taperOut * m_brush.size;
    const double total = m_distance;
    const double nowDistance = m_distance, nowSpeed = m_speed;
    const QPointF nowDir = m_dir;
    const bool nowHave = m_haveDir;
    int done = 0;
    while (done < m_queue.size() && (all || m_queue[done].distance < total - hold)) {
        const Pending q = m_queue[done++];
        m_distance = q.distance;
        m_speed = q.speed;
        m_dir = q.dir;
        m_haveDir = all ? (q.haveDir || nowHave) : q.haveDir;
        stampNow(q.pos, q.pressure, all ? std::max(0.0, total - q.distance) : -1.0);
    }
    if (done > 0)
        m_queue.remove(0, done);
    m_distance = nowDistance;
    m_speed = nowSpeed;
    m_dir = nowDir;
    m_haveDir = nowHave;
}

void BrushEngine::stampNow(const QPointF &pos0, double pressure, double taperLeft)
{
    const double p = std::pow(std::clamp(pressure, 0.0, 1.0), m_brush.pressureGamma);
    double diameter = diameterFor(pressure);
    double flow = m_brush.flow * (m_brush.flowMinRatio + (1.0 - m_brush.flowMinRatio) * p);
    const double w = m_doc->size().width();
    const double h = m_doc->size().height();
    const bool lively = !m_shape;

    // the stroke starts with a point and swells
    if (lively && m_brush.taperIn > 0.0) {
        const double t = std::clamp(m_distance / (m_brush.taperIn * m_brush.size), 0.0, 1.0);
        diameter *= 0.3 + 0.7 * t * (2.0 - t);
    }
    // ... and ends with one (the held-back end, laid when the pen lifts)
    if (lively && taperLeft >= 0.0 && m_brush.taperOut > 0.0) {
        const double t = std::clamp(taperLeft / (m_brush.taperOut * m_brush.size), 0.0, 1.0);
        diameter *= 0.12 + 0.88 * t * (2.0 - t);
    }
    // a fast hand leaves a thinner line
    if (lively && m_brush.speedThin > 0.0)
        diameter *= 1.0 - m_brush.speedThin * m_speed;
    if (m_brush.sizeJitter > 0.0)
        diameter *= 1.0 + m_brush.sizeJitter * (random() * 2.0 - 1.0) * 0.6;
    if (m_brush.flowJitter > 0.0)
        flow *= 1.0 - m_brush.flowJitter * random();
    diameter = std::max(0.3, diameter);

    QPointF pos = pos0;
    if (m_brush.scatter > 0.0) {
        const double ang = random() * 2.0 * kPi;
        const double far = random() * m_brush.scatter * diameter;
        pos += QPointF(std::cos(ang) * far, std::sin(ang) * far);
    }

    Dab dab;
    dab.radius = diameter * 0.5;
    dab.hardness = m_brush.hardness;
    dab.alpha = flow;
    dab.ceiling = 1.0 - std::clamp(m_brush.pressureOpacity, 0.0, 1.0) * (1.0 - p);
    dab.roundness = m_brush.roundness;
    // pressing harder pushes colour into the valleys of the paper
    dab.grain = m_brush.grain * (1.0 - std::clamp(m_brush.grainPressure, 0.0, 1.0) * p);
    dab.grainScale = m_brush.grainScale;
    dab.texture = int(std::lround(m_brush.texture));
    dab.tip = int(std::lround(m_brush.tip));

    double angle = m_brush.angle * kPi / 180.0;
    if (m_brush.angleJitter > 0.0)
        angle += (random() * 2.0 - 1.0) * m_brush.angleJitter * kPi / 180.0;
    const bool follow = m_brush.followDirection >= 0.5;
    if (follow) {
        if (m_haveDir) {
            // the long side of the tip lies across the direction of travel
            angle += std::atan2(m_dir.y(), m_dir.x()) + kPi / 2.0;
        } else if (dab.tip != 0) {
            // a picture tip that turns with the stroke: wait until the direction is known
            m_deferred = true;
            m_deferredPos = pos0;
            m_deferredPressure = pressure;
            return;
        } else {
            // direction not known yet (the very first touch): a small round dot
            dab.radius *= dab.roundness;
            dab.roundness = 1.0;
        }
    }

    // Picture tips of natural things vary from dab to dab: another version of the shape,
    // sometimes mirrored, a little bigger or smaller, squashed, turned and paler.
    const double variety = std::clamp(m_brush.tipVariety, 0.0, 1.0);
    if (dab.tip != 0 && variety > 0.0) {
        const int versions = std::clamp(int(std::ceil(kTipVariants * std::min(1.0, variety * 1.6))), 1, kTipVariants);
        dab.variant = std::min(versions - 1, int(random() * versions));
        dab.flip = random() < std::min(0.5, variety);
        dab.radius *= std::max(0.2, 1.0 + variety * 0.5 * (random() * 2.0 - 1.0));
        dab.roundness = std::clamp(dab.roundness * (1.0 - variety * 0.32 * random()), 0.05, 1.0);
        dab.alpha *= 1.0 - variety * 0.35 * random();
        angle += variety * (follow ? 0.4 : kPi) * (random() * 2.0 - 1.0);
    }

    if (!m_bristles.isEmpty() && m_haveDir) {
        // paint runs out along the stroke: the weakest hairs stop marking first
        double dry = 0.0;
        if (lively && m_brush.load > 0.0)
            dry = 0.8 * (1.0 - std::exp(-m_distance / (m_brush.load * m_brush.size)));
        for (int i = 0; i < m_bristles.size(); ++i) {
            const double hair = m_bristles[i];
            const double wet = std::clamp((hair + 0.3 * p - dry * 1.25) / 0.3, 0.0, 1.0);
            // each hair also wavers a little along the stroke, at its own slow rhythm,
            // so the streaks do not look ruled
            const double waver = 0.86 + 0.14 * std::sin(m_distance / (m_brush.size * (1.3 + 2.1 * hair)) + i * 1.7);
            m_bristlesNow[i] = float((0.72 + 0.28 * hair) * waver * wet * wet * (3.0 - 2.0 * wet));
        }
        dab.bristles = m_bristlesNow.constData();
        dab.bristleCount = int(m_bristlesNow.size());
        dab.bristleDepth = m_brush.bristles;
    }

    const double radius = dab.radius;
    // Every copy is the stroke turned (radial) and/or reflected about the centre.
    // A reflected copy also has a reflected tip, so a calligraphy nib mirrors properly.
    struct Copy { double cosA, sinA; bool flipX, flipY; };
    Copy copies[64];
    int n = 0;
    QPointF centre(w / 2.0, h / 2.0);
    const int radial = std::clamp(m_opt.radial, 0, 16);
    if (radial >= 2) {
        if (!m_opt.center.isNull())
            centre = m_opt.center;
        for (int k = 0; k < radial; ++k) {
            const double a = 2.0 * kPi * k / radial;
            copies[n++] = { std::cos(a), std::sin(a), false, false };
            if (m_opt.radialMirror)
                copies[n++] = { std::cos(a), std::sin(a), true, false };
        }
    } else {
        for (int i = 0; i < 4; ++i) {
            const bool mx = i & 1, my = i & 2;
            if ((mx && !m_opt.symmetryX) || (my && !m_opt.symmetryY))
                continue;
            copies[n++] = { 1.0, 0.0, mx, my };
        }
    }
    for (int i = 0; i < n; ++i) {
        const Copy &c = copies[i];
        // reflect first (about the centre), then turn about the centre
        double px = pos.x() - centre.x(), py = pos.y() - centre.y();
        double dx = m_dir.x(), dy = m_dir.y();
        double a = angle;
        if (c.flipX) {
            px = -px;
            dx = -dx;
            a = kPi - a;
        }
        if (c.flipY) {
            py = -py;
            dy = -dy;
            a = -a;
        }
        const double x = centre.x() + px * c.cosA - py * c.sinA;
        const double y = centre.y() + px * c.sinA + py * c.cosA;
        if (m_brush.kind == StrokeKind::Smudge) {
            m_dirty.add(m_doc->smudgeDab(i, x, y, radius, m_brush.hardness, flow, m_brush.smudgeLength));
            continue;
        }
        dab.x = x;
        dab.y = y;
        dab.angle = a + std::atan2(c.sinA, c.cosA);
        dab.dirX = dx * c.cosA - dy * c.sinA;
        dab.dirY = dx * c.sinA + dy * c.cosA;
        m_dirty.add(m_brush.kind == StrokeKind::Clone ? m_doc->stampCloneDab(dab) : m_doc->stampDab(dab));
    }
}

void BrushEngine::lineTo(const QPointF &to, double pressure)
{
    const QPointF from = m_pen;
    const double fromPressure = m_penPressure;
    const double len = std::hypot(to.x() - from.x(), to.y() - from.y());
    if (len > 1e-6) {
        // direction of travel, eased so the tip turns smoothly round corners
        const QPointF seg((to.x() - from.x()) / len, (to.y() - from.y()) / len);
        if (!m_haveDir) {
            m_dir = seg;
            m_haveDir = true;
        } else {
            const double k = std::clamp(len / std::max(1.0, m_brush.size * 0.35), 0.05, 1.0);
            const QPointF mixed(m_dir.x() + (seg.x() - m_dir.x()) * k, m_dir.y() + (seg.y() - m_dir.y()) * k);
            const double n = std::hypot(mixed.x(), mixed.y());
            m_dir = n > 1e-6 ? QPointF(mixed.x() / n, mixed.y() / n) : seg;
        }
        if (m_deferred) {
            m_deferred = false;
            stamp(m_deferredPos, m_deferredPressure);
        }
        double pos = 0.0;
        for (int guard = 0; guard < 200000; ++guard) {
            const double t0 = pos / len;
            const double pr = fromPressure + (pressure - fromPressure) * t0;
            const double step = stepFor(pr);
            const double need = step - m_carry;
            if (pos + need > len) {
                m_carry += len - pos;
                m_distance += len - pos;
                break;
            }
            pos += need;
            m_distance += need;
            m_carry = 0.0;
            const double t = pos / len;
            stamp(from + (to - from) * t, fromPressure + (pressure - fromPressure) * t);
        }
    }
    m_pen = to;
    m_penPressure = pressure;
}

void BrushEngine::quadTo(const QPointF &control, const QPointF &to, double pressure)
{
    const QPointF from = m_pen;
    const double fromPressure = m_penPressure;
    const double approx = std::hypot(control.x() - from.x(), control.y() - from.y())
                          + std::hypot(to.x() - control.x(), to.y() - control.y());
    const int steps = std::clamp(int(approx / 3.0) + 1, 1, 256);
    for (int i = 1; i <= steps; ++i) {
        const double t = double(i) / steps;
        const double u = 1.0 - t;
        const QPointF p = from * (u * u) + control * (2.0 * u * t) + to * (t * t);
        lineTo(p, fromPressure + (pressure - fromPressure) * t);
    }
}

void BrushEngine::addPoint(const QPointF &rawPos, double rawPressure)
{
    if (!m_doc || !std::isfinite(rawPos.x()) || !std::isfinite(rawPos.y()))
        return;

    double pressure = std::clamp(rawPressure, 0.0, 1.0);
    QPointF pos = rawPos;

    if (m_count == 0) {
        m_steady = pos;
        m_smoothPressure = pressure;
    } else {
        // Steady Stroke: the brush is dragged on a string of fixed length
        if (m_opt.steadyRadius > 0.0) {
            const QPointF d = pos - m_steady;
            const double dist = std::hypot(d.x(), d.y());
            if (dist <= m_opt.steadyRadius)
                return;
            m_steady += d * ((dist - m_opt.steadyRadius) / dist);
            pos = m_steady;
        }
        m_smoothPressure += (pressure - m_smoothPressure) * 0.5;
        pressure = m_smoothPressure;
    }

    if (m_count == 0) {
        m_pen = pos;
        m_penPressure = pressure;
        stamp(pos, pressure);
    } else {
        const double moved = std::hypot(pos.x() - m_prevRaw.x(), pos.y() - m_prevRaw.y());
        if (moved < 0.05)
            return; // duplicate sample
        // how fast the hand is moving, judged by the gap between samples
        const double fast = std::clamp(moved / (m_brush.size * 2.0 + 8.0), 0.0, 1.0);
        m_speed += (fast - m_speed) * 0.35;
        const QPointF mid = (m_prevRaw + pos) * 0.5;
        const double midPressure = (m_prevPressure + pressure) * 0.5;
        if (m_count == 1)
            lineTo(mid, midPressure);
        else
            quadTo(m_prevRaw, mid, midPressure);
    }
    m_prevRaw = pos;
    m_prevPressure = pressure;
    ++m_count;
    flush();
}

void BrushEngine::flush()
{
    if (m_doc) {
        for (const QRect &r : m_dirty.rects()) // each place on its own: mirrored copies are far apart
            m_doc->recomposite(r);
    }
    m_dirty.clear();
}

void BrushEngine::end(bool commit)
{
    if (!m_doc)
        return;
    if (commit && m_count > 1)
        lineTo(m_prevRaw, m_prevPressure); // finish the tail
    if (commit && m_deferred) { // a single tap with a turning picture tip: stamp it upright
        m_deferred = false;
        m_haveDir = true;
        m_dir = QPointF(0, -1);
        stamp(m_deferredPos, m_deferredPressure);
    }
    if (commit)
        releaseQueue(true); // the held-back end of the stroke, narrowing to a point
    m_queue.clear();
    if (commit)
        flush();
    Document *doc = m_doc;
    m_doc = nullptr;
    m_dirty.clear();
    doc->endStroke(commit);
}

void BrushEngine::setShape(const QVector<QPointF> &points, double pressure)
{
    if (!m_doc)
        return;
    const QRect old = m_doc->resetStroke();
    restart();
    m_dirty.clear();
    m_dirty.add(old);
    m_shape = true;
    if (points.size() > 1) { // the direction is known from the start, so a flat tip is flat at once
        const QPointF d = points[1] - points[0];
        const double n = std::hypot(d.x(), d.y());
        if (n > 1e-6) {
            m_dir = QPointF(d.x() / n, d.y() / n);
            m_haveDir = true;
        }
    }
    if (!points.isEmpty()) {
        m_pen = points.first();
        m_penPressure = pressure;
        stamp(m_pen, pressure);
        for (int i = 1; i < points.size(); ++i)
            lineTo(points[i], pressure);
    }
    m_count = int(points.size());
    m_prevRaw = m_pen;
    m_prevPressure = pressure;
    flush();
}

void BrushEngine::replay(const QVector<QPointF> &points, const QVector<double> &pressures)
{
    if (!m_doc)
        return;
    const QRect old = m_doc->resetStroke();
    const StrokeOptions keep = m_opt;
    m_opt.steadyRadius = 0.0; // the path is already steady
    restart();
    m_dirty.clear();
    m_dirty.add(old);
    for (int i = 0; i < points.size(); ++i)
        addPoint(points[i], i < pressures.size() ? pressures[i] : 1.0);
    m_opt = keep;
    m_dirty.add(old);
    flush();
}

} // namespace draw1
