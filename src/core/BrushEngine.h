// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#pragma once

#include "BrushPreset.h"
#include "Document.h"

#include <QPointF>
#include <QRect>
#include <QVector>

namespace draw1 {

class Document;

struct StrokeOptions {
    bool symmetryX = false;    // mirror left/right about the vertical centre line
    bool symmetryY = false;    // mirror top/bottom about the horizontal centre line
    double steadyRadius = 0.0; // "pulled string" length in canvas pixels, 0 = off
    int radial = 0;            // radial symmetry: this many copies around the centre (2..16); 0 or 1 = off
    bool radialMirror = false; // radial copies are also mirrored (a kaleidoscope)
    QPointF center;            // centre of radial symmetry; (0,0) = the middle of the picture
};

// Turns a stream of input points (position + pressure) into evenly spaced
// dabs on the Document. Handles smoothing, spacing and symmetry.
class BrushEngine
{
public:
    bool begin(Document *doc, const BrushPreset &brush, const QColor &color, const StrokeOptions &options);
    bool beginClone(Document *doc, const BrushPreset &brush, const StrokeOptions &options);
    void addPoint(const QPointF &pos, double pressure);
    void end(bool commit = true);
    bool active() const { return m_doc != nullptr; }

    // Replaces the in-progress stroke with a polyline drawn at constant
    // pressure. Used for the line / rectangle / oval tools.
    void setShape(const QVector<QPointF> &points, double pressure);
    // Replaces the in-progress stroke with this freehand path (Predictive Stroke's smoothing).
    void replay(const QVector<QPointF> &points, const QVector<double> &pressures);

private:
    void lineTo(const QPointF &to, double pressure);
    void quadTo(const QPointF &control, const QPointF &to, double pressure);
    void stamp(const QPointF &pos, double pressure);
    double diameterFor(double pressure) const;
    double stepFor(double pressure) const;
    double random();   // 0..1, the same sequence for every stroke
    void restart();    // back to the state at begin(), keeping the document and brush
    void flush();

    Document *m_doc = nullptr;
    BrushPreset m_brush;
    StrokeOptions m_opt;

    int m_count = 0;
    QPointF m_prevRaw;      // previous filtered input point
    double m_prevPressure = 1.0;
    QPointF m_pen;          // where the dab trail currently ends
    double m_penPressure = 1.0;
    double m_carry = 0.0;   // distance travelled since the last dab
    QPointF m_steady;       // pulled-string anchor
    double m_smoothPressure = 1.0;
    DirtyRects m_dirty;

    // liveliness
    bool m_shape = false;         // line / rectangle / oval: no taper, no speed thinning
    double m_distance = 0.0;      // length of the stroke so far, canvas pixels
    double m_speed = 0.0;         // 0 = slow, 1 = fast (smoothed)
    QPointF m_dir = QPointF(1, 0);// direction of travel, unit length
    bool m_haveDir = false;
    quint32 m_rng = 1;
    QVector<float> m_bristles;    // strength of each bristle for this stroke
    QVector<float> m_bristlesNow; // the same after the paint has thinned
    bool m_deferred = false;      // first dab of a turning picture tip waits for the direction
    QPointF m_deferredPos;
    double m_deferredPressure = 1.0;

    // pointed finish: the last stretch of the stroke (as long as the taper) is held back,
    // because only when the pen lifts is it known where the stroke ends. Those dabs are
    // then laid narrowing to a point. Nothing is drawn twice.
    struct Pending {
        QPointF pos;
        double pressure, distance, speed;
        QPointF dir;
        bool haveDir;
    };
    QVector<Pending> m_queue;
    bool holdsTail() const;
    void releaseQueue(bool all);
    void stampNow(const QPointF &pos, double pressure, double taperLeft);
};

} // namespace draw1
