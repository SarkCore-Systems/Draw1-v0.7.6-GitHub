// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#include "PointerTracker.h"

#include <QCursor>
#include <QGuiApplication>
#include <QMouseEvent>
#include <QPlatformSurfaceEvent>
#include <QTabletEvent>
#include <QWindow>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

PointerTracker::PointerTracker(QObject *parent) : QObject(parent)
{
    m_global = QCursor::pos();
    if (qApp)
        qApp->installEventFilter(this);
#ifdef Q_OS_WIN
    for (QWindow *w : QGuiApplication::allWindows()) // windows that exist already
        if (w->handle())
            SetPropW(reinterpret_cast<HWND>(w->winId()), L"MicrosoftTabletPenServiceProperty",
                     reinterpret_cast<HANDLE>(quintptr(0x00000001 | 0x00000008 | 0x00000010 | 0x00010000)));
#endif
}

void PointerTracker::note(const QPointF &global, bool down)
{
    const bool movedNow = global != m_global;
    m_global = global;
    if (down != m_pressed) {
        m_pressed = down;
        emit pressedChanged();
    }
    if (movedNow)
        emit moved();
}

bool PointerTracker::eventFilter(QObject *watched, QEvent *event)
{
    switch (event->type()) {
    case QEvent::MouseButtonPress:
    case QEvent::MouseMove:
    case QEvent::MouseButtonRelease: {
        // (the same event reaches the filter once per object it passes through: only the
        // window's copy counts)
        if (!qobject_cast<QWindow *>(watched))
            break;
        auto *me = static_cast<QMouseEvent *>(event);
        note(me->globalPosition(), me->buttons().testFlag(Qt::LeftButton));
        break;
    }
    case QEvent::TabletPress:
    case QEvent::TabletMove:
    case QEvent::TabletRelease:
        if (!qobject_cast<QWindow *>(watched))
            break;
        m_global = static_cast<QTabletEvent *>(event)->globalPosition();
        break;
#ifdef Q_OS_WIN
    case QEvent::PlatformSurface:
        // TABLET_DISABLE_PRESSANDHOLD | PENTAPFEEDBACK | PENBARRELFEEDBACK | FLICKS
        if (static_cast<QPlatformSurfaceEvent *>(event)->surfaceEventType() == QPlatformSurfaceEvent::SurfaceCreated) {
            if (auto *w = qobject_cast<QWindow *>(watched))
                SetPropW(reinterpret_cast<HWND>(w->winId()), L"MicrosoftTabletPenServiceProperty",
                         reinterpret_cast<HANDLE>(quintptr(0x00000001 | 0x00000008 | 0x00000010 | 0x00010000)));
        }
        break;
#endif
    default:
        break;
    }
    return QObject::eventFilter(watched, event);
}
