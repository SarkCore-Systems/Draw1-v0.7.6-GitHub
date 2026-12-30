// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#pragma once

#include <QPointer>
#include <QColor>
#include <QQuickItem>
#include <QQuickPaintedItem>
#include <QVector>

class CanvasItem;
class Session;

// Draws the perspective guides over the canvas: the horizon and a fan of lines from
// each vanishing point. It takes no input; the vanishing-point handles are in QML.
// The lines are GPU geometry (thin quads), so panning and zooming with the guides on
// costs next to nothing - there is no full-window picture to repaint.
class GuideOverlay : public QQuickItem
{
    Q_OBJECT
    Q_PROPERTY(CanvasItem *canvas READ canvas WRITE setCanvas NOTIFY canvasChanged)
    Q_PROPERTY(Session *session READ session WRITE setSession NOTIFY sessionChanged)
public:
    explicit GuideOverlay(QQuickItem *parent = nullptr);

    CanvasItem *canvas() const { return m_canvas; }
    void setCanvas(CanvasItem *canvas);
    Session *session() const { return m_session; }
    void setSession(Session *session);

    struct Line {
        QPointF a, b;
        QColor colour;
        qreal width;
    };
    QVector<Line> lines() const; // what is drawn, in item coordinates (also used by the tests)
    static QVector<Line> computeLines(const CanvasItem *canvas, const Session *session, qreal width, qreal height);

signals:
    void canvasChanged();
    void sessionChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;

private:
    QPointer<CanvasItem> m_canvas;
    QPointer<Session> m_session;
};

// The same guides painted with QPainter, for the software renderer (no GPU).
class GuideOverlayPainted : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(CanvasItem *canvas READ canvas WRITE setCanvas NOTIFY canvasChanged)
    Q_PROPERTY(Session *session READ session WRITE setSession NOTIFY sessionChanged)
public:
    explicit GuideOverlayPainted(QQuickItem *parent = nullptr);
    CanvasItem *canvas() const { return m_canvas; }
    void setCanvas(CanvasItem *canvas);
    Session *session() const { return m_session; }
    void setSession(Session *session);
    void paint(QPainter *painter) override;

signals:
    void canvasChanged();
    void sessionChanged();

private:
    QPointer<CanvasItem> m_canvas;
    QPointer<Session> m_session;
};
