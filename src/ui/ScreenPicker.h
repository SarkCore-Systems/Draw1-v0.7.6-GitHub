// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#pragma once

#include <QColor>
#include <QImage>
#include <QObject>
#include <QQuickImageProvider>
#include <QRect>
#include <QVector>

// The colour picker that reaches the whole screen, outside Draw1 too. capture() takes a
// still picture of every screen; the interface shows it full-screen with a magnifier and
// the user clicks the pixel they want (a still picture, because a see-through window
// would let the click fall through to the program underneath).
class ScreenPicker : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool active READ active NOTIFY activeChanged)
    Q_PROPERTY(int revision READ revision NOTIFY activeChanged)
    Q_PROPERTY(int screenCount READ screenCount NOTIFY activeChanged)
public:
    explicit ScreenPicker(QObject *parent = nullptr);

    bool active() const { return m_active; }
    int revision() const { return m_revision; }
    int screenCount() const { return int(m_shots.size()); }

    Q_INVOKABLE bool capture();                       // false when the screen cannot be read
    Q_INVOKABLE QColor colorAt(qreal globalX, qreal globalY) const;
    Q_INVOKABLE QRect screenRect(int index) const;    // where that screen is on the desktop
    Q_INVOKABLE void finish();                        // done or cancelled: drop the pictures

    QImage shot(int index) const;
    // The pixels round a desktop point, each drawn as a square `zoom` pixels across.
    QImage loupe(qreal globalX, qreal globalY, int radius, int zoom) const;

signals:
    void activeChanged();

private:
    struct Shot {
        QRect geometry; // desktop coordinates (logical pixels)
        QImage image;   // device pixels
    };
    QVector<Shot> m_shots;
    bool m_active = false;
    int m_revision = 0;
};

// image://screengrab/<screen>/<revision>, and image://screengrab/loupe/<x>/<y>/<n> for the magnifier
class ScreenGrabProvider : public QQuickImageProvider
{
public:
    explicit ScreenGrabProvider(ScreenPicker *picker);
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;

private:
    ScreenPicker *m_picker;
};
