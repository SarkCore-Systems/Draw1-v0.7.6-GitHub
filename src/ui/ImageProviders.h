// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#pragma once

#include <QPointer>
#include <QQuickImageProvider>

class Session;

// image://icons/<name>/<rrggbb>  - line icons drawn in code (no image files)
class IconProvider : public QQuickImageProvider
{
public:
    IconProvider();
    QPixmap requestPixmap(const QString &id, QSize *size, const QSize &requestedSize) override;
    static QImage render(const QString &name, const QColor &color, int pixels);
    static QImage appIcon(int pixels);
};

// image://shadow/<corner>/<blur>/<offset>/<rrggbb>  - a blurred rounded rectangle with
// the panel's own area cut out, used as a stretchable drop shadow
class ShadowProvider : public QQuickImageProvider
{
public:
    ShadowProvider();
    QPixmap requestPixmap(const QString &id, QSize *size, const QSize &requestedSize) override;
    static QImage render(int corner, int blur, int offset, const QColor &color, int roundDiameter = 0);
};

// image://brushprev/<id>  - a sample stroke made with the real brush engine
class BrushPreviewProvider : public QQuickImageProvider
{
public:
    explicit BrushPreviewProvider(Session *session);
    QPixmap requestPixmap(const QString &id, QSize *size, const QSize &requestedSize) override;

private:
    QPointer<Session> m_session;
};

// image://layerthumb/<layerId>/<revision>
class LayerThumbProvider : public QQuickImageProvider
{
public:
    explicit LayerThumbProvider(Session *session);
    QPixmap requestPixmap(const QString &id, QSize *size, const QSize &requestedSize) override;

private:
    QPointer<Session> m_session;
};
