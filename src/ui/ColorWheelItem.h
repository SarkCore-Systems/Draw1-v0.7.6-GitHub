// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#pragma once

#include <QQuickPaintedItem>

// Hue ring with a saturation / brightness square inside it.
class ColorWheelItem : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(qreal hue READ hue WRITE setHue NOTIFY changed)
    Q_PROPERTY(qreal saturation READ saturation WRITE setSaturation NOTIFY changed)
    Q_PROPERTY(qreal value READ value WRITE setValue NOTIFY changed)

public:
    explicit ColorWheelItem(QQuickItem *parent = nullptr);

    qreal hue() const { return m_h; }
    void setHue(qreal h);
    qreal saturation() const { return m_s; }
    void setSaturation(qreal s);
    qreal value() const { return m_v; }
    void setValue(qreal v);

    void paint(QPainter *painter) override;

signals:
    void changed();
    void edited(qreal hue, qreal saturation, qreal value); // the user dragged a handle
    void editFinished();

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    enum class Grab { None, Ring, Square };
    void handle(const QPointF &pos);
    QRectF squareRect() const;
    qreal outerRadius() const;
    qreal ringWidth() const;

    qreal m_h = 0.0, m_s = 0.0, m_v = 0.0;
    Grab m_grab = Grab::None;
};
