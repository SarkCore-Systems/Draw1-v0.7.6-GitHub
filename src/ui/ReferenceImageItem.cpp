// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//

#include "ReferenceImageItem.h"
#include <QCursor>
#include <QPainter>
#include <QPixmap>

#include <QColorSpace>
#include <QImageReader>
#include <QQuickWindow>
#include <QSGSimpleTextureNode>
#include <QSGTexture>

#include <algorithm>
#include <cmath>

namespace {
constexpr int MaxPreviewSide = 2560;

draw1::TaskResult loadPreview(const QString &file, const draw1::CancellationToken &cancel)
{
    draw1::TaskResult result;
    if (cancel.isCancellationRequested())
        return result;

    QImageReader reader(file);
    reader.setAutoTransform(true);
    const QSize original = reader.size();
    if (original.isEmpty())
        return result;
    if (std::max(original.width(), original.height()) > MaxPreviewSide) {
        const auto bounded = original.scaled(MaxPreviewSide, MaxPreviewSide, Qt::KeepAspectRatio);
        reader.setScaledSize(bounded.expandedTo(QSize(1, 1)));
    }

    QImage image = reader.read();
    if (image.isNull() || cancel.isCancellationRequested())
        return result;
    if (std::max(image.width(), image.height()) > MaxPreviewSide)
        image = image.scaled(MaxPreviewSide, MaxPreviewSide, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    if (image.colorSpace().isValid() && image.colorSpace() != QColorSpace(QColorSpace::SRgb))
        image.convertToColorSpace(QColorSpace::SRgb, QImage::Format_ARGB32);

    result.succeeded = !image.isNull();
    result.payload = std::move(image);
    return result;
}

struct ReferenceTextureNode : QSGSimpleTextureNode {
    qint64 imageKey = 0;
};
}

ReferenceImageItem::ReferenceImageItem(QQuickItem *parent) : QQuickItem(parent)
{
    setFlag(ItemHasContents);
}

void ReferenceImageItem::setSource(const QUrl &source)
{
    if (source == m_source)
        return;
    m_loadTasks.setCurrentGeneration(++m_generation);
    m_source = source;
    setStatus(source.isEmpty() ? Null : Loading);
    m_image = {};
    setImplicitSize(0, 0);
    update();
    emit sourceChanged();
    if (source.isEmpty())
        return;

    QString path = source.toLocalFile();
#ifdef Q_OS_ANDROID
    if (source.scheme() == QStringLiteral("content"))
        path = source.toString(QUrl::FullyEncoded);
#endif
    if (path.isEmpty()) {
        setStatus(Error);
        return;
    }

    draw1::TaskSpec task;
    task.generation = m_generation;
    task.run = [path](const draw1::TaskContext &context, const draw1::ProgressCallback &) {
        return loadPreview(path, context.cancel);
    };
    task.completed = [this](draw1::TaskResult result) {
        const auto *loaded = std::any_cast<QImage>(&result.payload);
        if (!result.succeeded || !loaded || loaded->isNull()) {
            setStatus(Error);
            return;
        }
        m_image = *loaded;
        setImplicitSize(m_image.width(), m_image.height());
        setStatus(Ready);
        update();
    };
    if (!m_loadTasks.submit(std::move(task)))
        setStatus(Error);
}

void ReferenceImageItem::setStatus(Status status)
{
    if (m_status != status) {
        m_status = status;
        emit statusChanged();
    }
}

QString ReferenceImageItem::colourAt(qreal x, qreal y) const
{
    if (m_image.isNull() || !std::isfinite(x) || !std::isfinite(y)
        || x < 0 || y < 0 || x >= width() || y >= height())
        return {};
    const int column = std::min(int(x / width() * m_image.width()), m_image.width() - 1);
    const int row = std::min(int(y / height() * m_image.height()), m_image.height() - 1);
    const QColor colour = m_image.pixelColor(column, row);
    return colour.alpha() == 0 ? QString{} : colour.name();
}

void ReferenceImageItem::geometryChange(const QRectF &geometry, const QRectF &previous)
{
    QQuickItem::geometryChange(geometry, previous);
    if (geometry.size() != previous.size())
        update();
}

QSGNode *ReferenceImageItem::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    if (m_image.isNull() || !window()) {
        delete oldNode;
        return nullptr;
    }
    auto *node = static_cast<ReferenceTextureNode *>(oldNode);
    if (!node || node->imageKey != m_image.cacheKey()) {
        delete node;
        auto *texture = window()->createTextureFromImage(m_image);
        if (!texture)
            return nullptr;
        node = new ReferenceTextureNode;
        node->setOwnsTexture(true);
        node->setTexture(texture);
        node->setFiltering(QSGTexture::Linear);
        node->imageKey = m_image.cacheKey();
    }
    node->setRect(boundingRect());
    return node;
}

void ReferenceImageItem::setSamplingCursor(QQuickItem *target, bool ready)
{
    if (!target) return;
    if (!ready) {
        target->unsetCursor();
        return;
    }
    QPixmap image(64, 64);
    image.setDevicePixelRatio(2);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    const QPointF centre(12, 23);
    for (int pass = 0; pass < 2; ++pass) {
        painter.setPen(QPen(pass ? Qt::black : Qt::white, pass ? 1 : 3));
        for (const QPointF axis : {QPointF(1,0), QPointF(-1,0), QPointF(0,1), QPointF(0,-1)})
            painter.drawLine(centre + axis*2, centre + axis*7);
    }
    painter.setPen(QPen(Qt::white, 1.3));
    painter.setBrush(Qt::black);
    painter.drawPolygon(QPolygonF{QPointF(13,19), QPointF(14,5), QPointF(17,9),
                                  QPointF(21,3), QPointF(24,5), QPointF(20,11), QPointF(25,12)});
    painter.end();
    target->setCursor(QCursor(image, 12, 23));
}
