// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#include "ScreenPicker.h"

#include <QGuiApplication>
#include <QPixmap>
#include <QScreen>

#include <algorithm>
#include <cmath>

ScreenPicker::ScreenPicker(QObject *parent) : QObject(parent) {}

bool ScreenPicker::capture()
{
    m_shots.clear();
    for (QScreen *screen : QGuiApplication::screens()) {
        const QPixmap pm = screen->grabWindow(0);
        if (pm.isNull())
            continue;
        m_shots.push_back({ screen->geometry(), pm.toImage().convertToFormat(QImage::Format_RGB32) });
    }
    m_active = !m_shots.isEmpty();
    ++m_revision;
    emit activeChanged();
    return m_active;
}

QColor ScreenPicker::colorAt(qreal gx, qreal gy) const
{
    for (const Shot &s : m_shots) {
        if (!QRectF(s.geometry).contains(QPointF(gx, gy)))
            continue;
        const double fx = double(s.image.width()) / std::max(1, s.geometry.width());
        const double fy = double(s.image.height()) / std::max(1, s.geometry.height());
        const int x = std::clamp(int(std::floor((gx - s.geometry.x()) * fx)), 0, s.image.width() - 1);
        const int y = std::clamp(int(std::floor((gy - s.geometry.y()) * fy)), 0, s.image.height() - 1);
        return s.image.pixelColor(x, y);
    }
    return QColor();
}

QRect ScreenPicker::screenRect(int index) const
{
    return index >= 0 && index < m_shots.size() ? m_shots[index].geometry : QRect();
}

void ScreenPicker::finish()
{
    if (!m_active && m_shots.isEmpty())
        return;
    m_shots.clear();
    m_active = false;
    emit activeChanged();
}

QImage ScreenPicker::shot(int index) const
{
    return index >= 0 && index < m_shots.size() ? m_shots[index].image : QImage();
}

QImage ScreenPicker::loupe(qreal gx, qreal gy, int radius, int zoom) const
{
    const int n = radius * 2 + 1;
    QImage out(n * zoom, n * zoom, QImage::Format_RGB32);
    out.fill(Qt::black);
    for (const Shot &s : m_shots) {
        if (!QRectF(s.geometry).contains(QPointF(gx, gy)))
            continue;
        const double fx = double(s.image.width()) / std::max(1, s.geometry.width());
        const double fy = double(s.image.height()) / std::max(1, s.geometry.height());
        const int cx = int(std::floor((gx - s.geometry.x()) * fx)), cy = int(std::floor((gy - s.geometry.y()) * fy));
        for (int j = 0; j < n; ++j) {
            for (int i = 0; i < n; ++i) {
                const int x = cx - radius + i, y = cy - radius + j;
                if (x < 0 || y < 0 || x >= s.image.width() || y >= s.image.height())
                    continue;
                const QRgb c = s.image.pixel(x, y);
                for (int yy = 0; yy < zoom; ++yy) {
                    QRgb *row = reinterpret_cast<QRgb *>(out.scanLine(j * zoom + yy)) + i * zoom;
                    std::fill(row, row + zoom, c);
                }
            }
        }
        break;
    }
    return out;
}

ScreenGrabProvider::ScreenGrabProvider(ScreenPicker *picker)
    : QQuickImageProvider(QQuickImageProvider::Image), m_picker(picker)
{
}

QImage ScreenGrabProvider::requestImage(const QString &id, QSize *size, const QSize &)
{
    QImage img;
    if (m_picker && id.startsWith(QLatin1String("loupe/")))
        img = m_picker->loupe(id.section(QLatin1Char('/'), 1, 1).toDouble(), id.section(QLatin1Char('/'), 2, 2).toDouble(), 8, 8);
    else if (m_picker)
        img = m_picker->shot(id.section(QLatin1Char('/'), 0, 0).toInt());
    if (size)
        *size = img.size();
    return img;
}
