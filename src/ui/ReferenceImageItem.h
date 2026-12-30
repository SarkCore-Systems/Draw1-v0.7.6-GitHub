// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//

#pragma once

#include "app/InAppTaskCoordinator.h"

#include <QImage>
#include <QQuickItem>
#include <QUrl>

// The scene graph and colour picker use the same decoded reference preview.
class ReferenceImageItem : public QQuickItem
{
    Q_OBJECT
    Q_PROPERTY(QUrl source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(Status status READ status NOTIFY statusChanged)

public:
    enum Status { Null, Loading, Ready, Error };
    Q_ENUM(Status)

    explicit ReferenceImageItem(QQuickItem *parent = nullptr);
    QUrl source() const { return m_source; }
    void setSource(const QUrl &source);
    Status status() const { return m_status; }
    Q_INVOKABLE void setSamplingCursor(QQuickItem *target, bool ready);
    Q_INVOKABLE QString colourAt(qreal x, qreal y) const;

signals:
    void sourceChanged();
    void statusChanged();

protected:
    void geometryChange(const QRectF &geometry, const QRectF &previous) override;
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *) override;

private:
    void setStatus(Status status);

    QUrl m_source;
    QImage m_image;
    Status m_status = Null;
    quint64 m_generation = 0;
    draw1::InAppTaskCoordinator m_loadTasks{1, 2};
};
