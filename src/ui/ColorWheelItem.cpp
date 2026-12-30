// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#include "ColorWheelItem.h"

#include <QConicalGradient>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>

namespace {
const double kPi = 3.14159265358979323846;
}

ColorWheelItem::ColorWheelItem(QQuickItem *parent) : QQuickPaintedItem(parent)
{
    setAcceptedMouseButtons(Qt::LeftButton);
    setKeepMouseGrab(true); // A scrollable parent must not steal an active colour drag.
    setAntialiasing(true);
}

void ColorWheelItem::setHue(qreal h)
{
    h = std::clamp(double(h), 0.0, 1.0);
    if (qFuzzyCompare(h + 1.0, m_h + 1.0))
        return;
    m_h = h;
    update();
    emit changed();
}

void ColorWheelItem::setSaturation(qreal s)
{
    s = std::clamp(double(s), 0.0, 1.0);
    if (qFuzzyCompare(s + 1.0, m_s + 1.0))
        return;
    m_s = s;
    update();
    emit changed();
}

void ColorWheelItem::setValue(qreal v)
{
    v = std::clamp(double(v), 0.0, 1.0);
    if (qFuzzyCompare(v + 1.0, m_v + 1.0))
        return;
    m_v = v;
    update();
    emit changed();
}

qreal ColorWheelItem::outerRadius() const
{
    return std::min(width(), height()) / 2.0 - 1.0;
}

qreal ColorWheelItem::ringWidth() const
{
    return std::max(12.0, outerRadius() * 0.17);
}

QRectF ColorWheelItem::squareRect() const
{
    const qreal inner = outerRadius() - ringWidth() - 6.0;
    const qreal half = inner / std::sqrt(2.0);
    const QPointF c(width() / 2.0, height() / 2.0);
    return QRectF(c.x() - half, c.y() - half, half * 2.0, half * 2.0);
}

void ColorWheelItem::paint(QPainter *p)
{
    p->setRenderHint(QPainter::Antialiasing, true);
    const QPointF c(width() / 2.0, height() / 2.0);
    const qreal R = outerRadius();
    const qreal rw = ringWidth();
    if (R <= rw)
        return;

    // hue ring
    QConicalGradient hues(c, 0.0);
    for (int i = 0; i <= 72; ++i)
        hues.setColorAt(i / 72.0, QColor::fromHsvF(float((i % 72) / 72.0), 1.0f, 1.0f));
    QPainterPath ring;
    ring.addEllipse(c, R, R);
    ring.addEllipse(c, R - rw, R - rw);
    p->fillPath(ring, hues);

    // saturation / brightness square
    const QRectF sq = squareRect();
    const QColor pure = QColor::fromHsvF(float(std::min(double(m_h), 0.9999)), 1.0f, 1.0f);
    QPainterPath clip;
    clip.addRoundedRect(sq, 4, 4);
    p->save();
    p->setClipPath(clip);
    QLinearGradient sat(sq.topLeft(), sq.topRight());
    sat.setColorAt(0.0, Qt::white);
    sat.setColorAt(1.0, pure);
    p->fillRect(sq, sat);
    QLinearGradient val(sq.topLeft(), sq.bottomLeft());
    val.setColorAt(0.0, QColor(0, 0, 0, 0));
    val.setColorAt(1.0, Qt::black);
    p->fillRect(sq, val);
    p->restore();

    // handles
    const qreal ang = m_h * 2.0 * kPi;
    const QPointF hp(c.x() + std::cos(ang) * (R - rw / 2.0), c.y() - std::sin(ang) * (R - rw / 2.0));
    p->setBrush(pure);
    p->setPen(QPen(Qt::white, 2.0));
    p->drawEllipse(hp, rw / 2.0 - 1.0, rw / 2.0 - 1.0);
    p->setPen(QPen(QColor(0, 0, 0, 90), 1.0));
    p->setBrush(Qt::NoBrush);
    p->drawEllipse(hp, rw / 2.0, rw / 2.0);

    const QPointF sp(sq.left() + m_s * sq.width(), sq.top() + (1.0 - m_v) * sq.height());
    p->setBrush(QColor::fromHsvF(float(std::min(double(m_h), 0.9999)), float(m_s), float(m_v)));
    p->setPen(QPen(Qt::white, 2.0));
    p->drawEllipse(sp, 7.0, 7.0);
    p->setPen(QPen(QColor(0, 0, 0, 110), 1.0));
    p->setBrush(Qt::NoBrush);
    p->drawEllipse(sp, 8.0, 8.0);
}

void ColorWheelItem::handle(const QPointF &pos)
{
    const QPointF c(width() / 2.0, height() / 2.0);
    if (m_grab == Grab::Ring) {
        qreal a = std::atan2(-(pos.y() - c.y()), pos.x() - c.x()) / (2.0 * kPi);
        if (a < 0.0)
            a += 1.0;
        m_h = std::clamp(double(a), 0.0, 1.0);
    } else if (m_grab == Grab::Square) {
        const QRectF sq = squareRect();
        m_s = std::clamp((pos.x() - sq.left()) / sq.width(), 0.0, 1.0);
        m_v = std::clamp(1.0 - (pos.y() - sq.top()) / sq.height(), 0.0, 1.0);
    } else {
        return;
    }
    update();
    emit changed();
    emit edited(m_h, m_s, m_v);
}

void ColorWheelItem::mousePressEvent(QMouseEvent *event)
{
    const QPointF c(width() / 2.0, height() / 2.0);
    const QPointF pos = event->position();
    const qreal distance = std::hypot(pos.x() - c.x(), pos.y() - c.y());
    if (squareRect().adjusted(-4, -4, 4, 4).contains(pos))
        m_grab = Grab::Square;
    else if (distance <= outerRadius() + 6.0 && distance >= outerRadius() - ringWidth() - 4.0)
        m_grab = Grab::Ring;
    else
        m_grab = Grab::None;
    if (m_grab == Grab::None) {
        event->ignore();
        return;
    }
    handle(pos);
    event->accept();
}

void ColorWheelItem::mouseMoveEvent(QMouseEvent *event)
{
    handle(event->position());
    event->accept();
}

void ColorWheelItem::mouseReleaseEvent(QMouseEvent *event)
{
    m_grab = Grab::None;
    emit editFinished();
    event->accept();
}
