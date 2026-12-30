// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#include "GuideOverlay.h"

#include "CanvasItem.h"
#include "Session.h"

#include <QPainter>
#include <QSGGeometryNode>
#include <QSGVertexColorMaterial>

#include <algorithm>
#include <cmath>

namespace {
const double kPi = 3.14159265358979323846;
}

GuideOverlay::GuideOverlay(QQuickItem *parent) : QQuickItem(parent)
{
    setFlag(ItemHasContents, true);
    setAcceptedMouseButtons(Qt::NoButton);
}

void GuideOverlay::setCanvas(CanvasItem *canvas)
{
    if (canvas == m_canvas)
        return;
    if (m_canvas)
        disconnect(m_canvas, nullptr, this, nullptr);
    m_canvas = canvas;
    if (m_canvas)
        connect(m_canvas, &CanvasItem::viewChanged, this, [this] { update(); });
    emit canvasChanged();
    update();
}

void GuideOverlay::setSession(Session *session)
{
    if (session == m_session)
        return;
    if (m_session)
        disconnect(m_session, nullptr, this, nullptr);
    m_session = session;
    if (m_session) {
        connect(m_session, &Session::guidesChanged, this, [this] { update(); });
        connect(m_session, &Session::optionsChanged, this, [this] { update(); });
        connect(m_session, &Session::canvasSizeChanged, this, [this] { update(); });
    }
    emit sessionChanged();
    update();
}

QVector<GuideOverlay::Line> GuideOverlay::lines() const
{
    return computeLines(m_canvas, m_session, width(), height());
}

QVector<GuideOverlay::Line> GuideOverlay::computeLines(const CanvasItem *m_canvas, const Session *m_session,
                                                       qreal width, qreal height)
{
    QVector<Line> out;
    if (!m_canvas || !m_session)
        return out;
    // radial symmetry: visible blue spokes from the centre pin, one for each copy
    if (m_session->radial() >= 2) {
        const int n = m_session->radial();
        const QPointF c = m_canvas->canvasToItem(m_session->radialCenter());
        const QPointF r = m_canvas->canvasToItem(m_session->radialCenter() + QPointF(100, 0)) - c;
        const double base = std::atan2(r.y(), r.x()) - kPi / 2.0; // the first copy points up
        const double reach = std::hypot(width, height) * 2.0;
        for (int k = 0; k < n; ++k) {
            const double a = base + 2.0 * kPi * k / n;
            out.push_back({ c, c + QPointF(std::cos(a), std::sin(a)) * reach, QColor(22, 119, 255, 210), 1.5 });
        }
    }
    if (m_session->guideMode() == 0)
        return out;
    const auto &g = m_session->guides();
    const int mode = g.mode;
    const QRectF view(0, 0, width, height);
    const double reach = std::hypot(width, height) * 4.0;
    static const QColor colours[3] = { QColor(40, 170, 255), QColor(240, 80, 200), QColor(70, 200, 110) };

    QPointF vp[3];
    for (int i = 0; i < 3; ++i)
        vp[i] = m_canvas->canvasToItem(g.vp[i]);

    // horizon
    QLineF h;
    if (mode == 1) {
        const QPointF right = m_canvas->canvasToItem(g.vp[0] + QPointF(100, 0)) - vp[0];
        const double l = std::hypot(right.x(), right.y());
        const QPointF d = l > 1e-6 ? right / l : QPointF(1, 0);
        h = QLineF(vp[0] - d * reach, vp[0] + d * reach);
    } else {
        QPointF d = vp[1] - vp[0];
        const double l = std::hypot(d.x(), d.y());
        d = l > 1e-6 ? d / l : QPointF(1, 0);
        h = QLineF(vp[0] - d * reach, vp[1] + d * reach);
    }
    out.push_back({ h.p1(), h.p2(), QColor(0, 0, 0, 90), 3.2 });
    out.push_back({ h.p1(), h.p2(), QColor(255, 255, 255, 170), 1.6 });

    // a fan of lines from each vanishing point, spread over what is on screen
    for (int i = 0; i < mode; ++i) {
        QColor c = colours[i];
        c.setAlpha(110);
        const QPointF o = vp[i];
        double lo, hi;
        if (view.contains(o)) {
            lo = 0.0;
            hi = 2.0 * kPi;
        } else { // only the angles that reach the screen
            const QPointF corners[4] = { view.topLeft(), view.topRight(), view.bottomLeft(), view.bottomRight() };
            const double base = std::atan2(view.center().y() - o.y(), view.center().x() - o.x());
            lo = 1e9;
            hi = -1e9;
            for (const QPointF &k : corners) {
                double a = std::atan2(k.y() - o.y(), k.x() - o.x()) - base;
                a = std::remainder(a, 2.0 * kPi);
                lo = std::min(lo, a + base);
                hi = std::max(hi, a + base);
            }
        }
        const int rays = 28;
        for (int r = 0; r <= rays; ++r) {
            const double a = lo + (hi - lo) * r / rays;
            out.push_back({ o, o + QPointF(std::cos(a), std::sin(a)) * reach, c, 1.0 });
        }
    }
    // verticals for 1 and 2-point perspective, so upright edges have guides too
    if (mode <= 2) {
        const QColor c(255, 255, 255, 60);
        const QPointF up = m_canvas->canvasToItem(g.vp[0] + QPointF(0, 100)) - vp[0];
        const double l = std::hypot(up.x(), up.y());
        const QPointF d = l > 1e-6 ? up / l : QPointF(0, 1);
        const QPointF across(-d.y(), d.x());
        const double step = std::max(40.0, width / 14.0);
        for (double t = -reach / 4; t <= reach / 4; t += step) {
            const QPointF base = view.center() + across * t;
            out.push_back({ base - d * reach, base + d * reach, c, 1.0 });
        }
    }
    return out;
}

QSGNode *GuideOverlay::updatePaintNode(QSGNode *old, UpdatePaintNodeData *)
{
    const QVector<Line> ls = lines();
    if (ls.isEmpty()) {
        delete old;
        return nullptr;
    }
    auto *node = static_cast<QSGGeometryNode *>(old);
    if (!node) {
        node = new QSGGeometryNode;
        auto *geometry = new QSGGeometry(QSGGeometry::defaultAttributes_ColoredPoint2D(), 0);
        geometry->setDrawingMode(QSGGeometry::DrawTriangles);
        node->setGeometry(geometry);
        node->setFlag(QSGNode::OwnsGeometry);
        node->setMaterial(new QSGVertexColorMaterial);
        node->setFlag(QSGNode::OwnsMaterial);
    }
    QSGGeometry *g = node->geometry();
    g->allocate(int(ls.size()) * 6);
    QSGGeometry::ColoredPoint2D *v = g->vertexDataAsColoredPoint2D();
    for (const Line &l : ls) {
        // each line is a thin quad (two triangles), so it can have a width on every GPU
        const QPointF delta = l.b - l.a;
        const double n = std::hypot(delta.x(), delta.y());
        const QPointF side = n > 1e-9 ? QPointF(-delta.y() / n, delta.x() / n) * (l.width / 2.0) : QPointF();
        const QPointF q[4] = { l.a - side, l.a + side, l.b + side, l.b - side };
        const float a = float(l.colour.alphaF());
        const uchar r = uchar(std::lround(l.colour.red() * a)), gr = uchar(std::lround(l.colour.green() * a)),
                    b = uchar(std::lround(l.colour.blue() * a)), al = uchar(l.colour.alpha()); // premultiplied
        const int order[6] = { 0, 1, 2, 0, 2, 3 };
        for (int k : order)
            (v++)->set(float(q[k].x()), float(q[k].y()), r, gr, b, al);
    }
    node->markDirty(QSGNode::DirtyGeometry);
    return node;
}

// --- the same lines for the software renderer, which cannot draw custom geometry ---------

GuideOverlayPainted::GuideOverlayPainted(QQuickItem *parent) : QQuickPaintedItem(parent)
{
    setAntialiasing(true);
    setAcceptedMouseButtons(Qt::NoButton);
}

void GuideOverlayPainted::setCanvas(CanvasItem *canvas)
{
    if (canvas == m_canvas)
        return;
    if (m_canvas)
        disconnect(m_canvas, nullptr, this, nullptr);
    m_canvas = canvas;
    if (m_canvas)
        connect(m_canvas, &CanvasItem::viewChanged, this, [this] { update(); });
    emit canvasChanged();
    update();
}

void GuideOverlayPainted::setSession(Session *session)
{
    if (session == m_session)
        return;
    if (m_session)
        disconnect(m_session, nullptr, this, nullptr);
    m_session = session;
    if (m_session) {
        connect(m_session, &Session::guidesChanged, this, [this] { update(); });
        connect(m_session, &Session::optionsChanged, this, [this] { update(); });
        connect(m_session, &Session::canvasSizeChanged, this, [this] { update(); });
    }
    emit sessionChanged();
    update();
}

void GuideOverlayPainted::paint(QPainter *p)
{
    p->setRenderHint(QPainter::Antialiasing, true);
    for (const GuideOverlay::Line &l : GuideOverlay::computeLines(m_canvas, m_session, width(), height())) {
        p->setPen(QPen(l.colour, l.width));
        p->drawLine(QLineF(l.a, l.b));
    }
}
