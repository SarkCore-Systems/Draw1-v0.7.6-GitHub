// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#pragma once

#include <QObject>
#include <QPointF>

// Watches every mouse / pen event the application receives and remembers where on the
// desktop the pointer was. A panel being dragged in its own window uses this instead of
// positions inside that window: those shift while the window moves, which made a fast
// pen pull the panel back and forth.
//
// On Windows it also switches off the pen's press-and-hold, tap ripples and flicks for
// Draw1's windows: those animations make pen drags lag and can turn a held pen into a
// right-click.
class PointerTracker : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool pressed READ pressed NOTIFY pressedChanged) // left button (or pen) down
public:
    explicit PointerTracker(QObject *parent = nullptr);

    Q_INVOKABLE QPointF globalPos() const { return m_global; }
    Q_INVOKABLE qreal globalX() const { return m_global.x(); }
    Q_INVOKABLE qreal globalY() const { return m_global.y(); }
    bool pressed() const { return m_pressed; }

signals:
    void moved();          // the pointer moved, anywhere over Draw1's windows
    void pressedChanged();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void note(const QPointF &global, bool down);
    QPointF m_global;
    bool m_pressed = false;
};
