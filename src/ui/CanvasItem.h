// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#pragma once

#include "core/BrushEngine.h"

#include <QBitArray>
#include <QElapsedTimer>
#include <QPointer>
#include <QQuickItem>
#include <QTimer>
#include <QTransform>

#include "Session.h"

// The drawing surface. Shows the picture as a grid of GPU textures (only the
// tiles that changed are re-uploaded), and turns mouse / stylus / touch input
// into brush strokes and view navigation.
class CanvasItem : public QQuickItem
{
    Q_OBJECT
    Q_PROPERTY(Session *session READ session WRITE setSession NOTIFY sessionChanged)
    Q_PROPERTY(qreal zoom READ zoom NOTIFY viewChanged)
    // zoom in real screen pixels: 1.0 = one picture pixel on one screen pixel (what "100%" means)
    Q_PROPERTY(qreal pixelZoom READ pixelZoom NOTIFY viewChanged)
    // off (default): the picture is always shown smoothly. on: square pixels from 400% up, for pixel-exact work
    Q_PROPERTY(bool sharpPixels READ sharpPixels WRITE setSharpPixels NOTIFY sharpPixelsChanged)
    Q_PROPERTY(qreal viewRotation READ viewRotation NOTIFY viewChanged)
    Q_PROPERTY(QPointF viewOffset READ viewOffset NOTIFY viewChanged)
    Q_PROPERTY(int viewRevision READ viewRevision NOTIFY viewChanged)  // changes on every pan / zoom / rotate
    Q_PROPERTY(QPointF cursorPos READ cursorPos NOTIFY cursorChanged)
    Q_PROPERTY(bool cursorVisible READ cursorVisible NOTIFY cursorChanged)
    Q_PROPERTY(bool stylusSeen READ stylusSeen NOTIFY stylusSeenChanged)
    Q_PROPERTY(qreal lastPressure READ lastPressure NOTIFY pressureChanged)
    // true while the picture is being painted, panned, zoomed or moved, and for a quarter of a
    // second after: glass panels keep their blurred backdrop still meanwhile (much less work)
    Q_PROPERTY(bool interacting READ interacting NOTIFY interactingChanged)
    Q_PROPERTY(bool straightRulerEnabled MEMBER m_straightRulerEnabled NOTIFY straightRulerChanged)
    Q_PROPERTY(QPointF straightRulerA MEMBER m_straightRulerA NOTIFY straightRulerChanged)
    Q_PROPERTY(QPointF straightRulerB MEMBER m_straightRulerB NOTIFY straightRulerChanged)

public:
    explicit CanvasItem(QQuickItem *parent = nullptr);
    ~CanvasItem() override;

    Session *session() const { return m_session; }
    void setSession(Session *session);
    qreal zoom() const { return m_zoom; }
    qreal pixelZoom() const;
    bool sharpPixels() const { return m_sharpPixels; }
    void setSharpPixels(bool on);
    qreal viewRotation() const { return m_rotation; }
    QPointF viewOffset() const { return m_center; }
    int viewRevision() const { return m_viewRevision; }
    QPointF cursorPos() const { return m_cursorPos; }
    bool cursorVisible() const { return m_cursorVisible; }
    bool stylusSeen() const { return m_stylusSeen; }
    qreal lastPressure() const { return m_lastPressure; }
    bool interacting() const { return m_interacting; }

    Q_INVOKABLE void fitToView();
    Q_INVOKABLE void actualSize();
    Q_INVOKABLE void zoomBy(qreal factor);
    Q_INVOKABLE void rotateBy(qreal degrees);
    Q_INVOKABLE void resetRotation();
    Q_INVOKABLE QString graphicsApiName() const;
    Q_INVOKABLE QPointF canvasToItem(const QPointF &p) const { return m_c2i.map(p); }
    Q_INVOKABLE QPointF itemToCanvas(const QPointF &p) const { return m_i2c.map(p); }
    // a movement on screen, expressed as a movement on the picture
    Q_INVOKABLE QPointF itemDeltaToCanvas(const QPointF &delta) const { return m_i2c.map(delta) - m_i2c.map(QPointF(0, 0)); }

signals:
    void sessionChanged();
    void viewChanged();
    void sharpPixelsChanged();
    void cursorChanged();
    void stylusSeenChanged();
    void pressureChanged();
    void interactingChanged();
    void straightRulerChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;
    void updatePolish() override; // once per frame: the picture catches up with the pen
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;
    void itemChange(ItemChange change, const ItemChangeData &value) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseUngrabEvent() override;
    void wheelEvent(QWheelEvent *event) override;
    void touchEvent(QTouchEvent *event) override;
    void touchUngrabEvent() override;
    void hoverMoveEvent(QHoverEvent *event) override;
    void hoverLeaveEvent(QHoverEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void keyReleaseEvent(QKeyEvent *event) override;

private:
    bool m_pickedColour = false;
    enum class Action { None, Stroke, Shape, Pan, Move, Pick, Selection };

    void onDocDirty(const QRect &area);
    void onDocReplaced();
    void updateTransform();
    void zoomAt(const QPointF &itemPos, qreal factor);
    void rotateAt(const QPointF &itemPos, qreal degrees);
    void setCursorState(const QPointF &pos, bool visible);
    void refreshCursorShape();
    void noteActivity();

    void pointerPress(const QPointF &pos, double pressure, Qt::MouseButton button, Qt::KeyboardModifiers mods,
                      bool eraserEnd);
    void pointerMove(const QPointF &pos, double pressure, Qt::KeyboardModifiers mods);
    void pointerRelease(const QPointF &pos, Qt::KeyboardModifiers mods);
    void pointerCancel();
    QVector<QPointF> shapePoints(const QPointF &a, const QPointF &b, Qt::KeyboardModifiers mods) const;
    void pickAt(const QPointF &itemPos);
    double currentPressure() const;
    bool tabletActive() const;

    QPointer<Session> m_session;
    QPointer<QQuickWindow> m_filteredWindow;

    // view
    qreal m_zoom = 1.0;
    qreal m_rotation = 0.0;
    QPointF m_center;      // item position of the canvas centre
    QTransform m_c2i;      // canvas -> item
    QTransform m_i2c;      // item -> canvas
    bool m_fitted = false;
    bool m_sharpPixels = false;
    int m_viewRevision = 0;
    bool m_interacting = false;
    QTimer *m_quiet = nullptr;

    // rendering
    // Each tile is a 256 px texture but tiles are placed 255 px apart, so
    // neighbours overlap by one identical pixel and no seam can ever show.
    static constexpr int kTile = 256;
    static constexpr int kStep = kTile - 1;
    int m_generation = 0;
    int m_tilesX = 0;
    int m_tilesY = 0;
    QBitArray m_dirtyTiles;

    // input
    draw1::BrushEngine m_engine;
    Action m_action = Action::None;
    QVector<QPointF> m_selectionPreview;
    bool m_selectionPreviewRect = false;
    bool m_preserveSelectionPreview = false;
    QPointF m_pressItem;
    QPointF m_pressCanvas;
    bool m_straightRulerEnabled = false;
    QPointF m_straightRulerA, m_straightRulerB;
    QPointF m_lastItem;
    bool m_spaceDown = false;

    // stylus (recorded from tablet events; the stroke itself arrives as mouse events)
    bool m_tabletDown = false;
    bool m_tabletEraser = false;
    double m_tabletPressure = 1.0;
    QElapsedTimer m_tabletClock;
    bool m_stylusSeen = false;
    qreal m_lastPressure = 1.0;

    // touch
    enum class TouchMode { None, Draw, OneFingerPan, Gesture, Finished };
    TouchMode m_touchMode = TouchMode::None;
    QElapsedTimer m_touchClock;
    int m_touchMaxFingers = 0;
    int m_touchFingers = 0;
    qreal m_touchTravel = 0.0;
    QPointF m_touchCentroid;
    qreal m_touchDistance = 0.0;
    qreal m_touchAngle = 0.0;
    qreal m_touchRotationPending = 0.0;
    bool m_touchRotating = false;
    QPointF m_touchStart;

    QPointF m_cursorPos;
    bool m_cursorVisible = false;

    // Predictive Stroke and perspective snapping
    void feedStroke(const QPointF &canvasPos, double pressure);
    void finishStroke();
    enum class Snap { Off, Waiting, Locked };
    Snap m_snap = Snap::Off;
    QPointF m_snapDir;
    QVector<QPointF> m_waitPts;        // points held back until the guide line is chosen
    QVector<double> m_waitPressures;
    QVector<QPointF> m_strokePts;      // the stroke as drawn (picture coordinates)
    QVector<double> m_strokePressures;
};
