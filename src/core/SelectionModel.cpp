// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#include "SelectionModel.h"

#include <QPainter>
#include <QPainterPath>
#include <QPointF>
#include <QRectF>

#include <algorithm>

namespace draw1 {

SelectionModel::SelectionModel(QSize canvas)
{
    resize(canvas);
}

bool SelectionModel::resize(QSize canvas)
{
    if (canvas.width() < 1 || canvas.height() < 1 || canvas.width() > 8192 || canvas.height() > 8192)
        return false;
    m_canvas = canvas;
    m_mask = QImage();
    m_active = false;
    cancel();
    return true;
}

void SelectionModel::beginRect(QPoint start)
{
    m_mode = SelectionMode::Rectangle;
    m_start = start;
    m_current = start;
    m_lasso.clear();
}

void SelectionModel::updateRect(QPoint current)
{
    if (m_mode == SelectionMode::Rectangle)
        m_current = current;
}

void SelectionModel::beginLasso(QPoint start)
{
    m_mode = SelectionMode::Lasso;
    m_start = start;
    m_current = start;
    m_lasso = {start};
}

void SelectionModel::appendLasso(QPoint point)
{
    if (m_mode != SelectionMode::Lasso)
        return;
    if (m_lasso.isEmpty() || m_lasso.back() != point)
        m_lasso.push_back(point);
    m_current = point;
}

SelectionResult SelectionModel::finish()
{
    if (m_mode == SelectionMode::None)
        return {false, QStringLiteral("No selection gesture is active."), {}, {}, m_active, m_active};
    const QImage mask = rasteriseGesture();
    m_mode = SelectionMode::None;
    m_lasso.clear();
    if (mask.isNull())
        return {false, QStringLiteral("The selection area is empty or could not be created."), {}, {}, m_active, m_active};
    return replaceMask(mask, true);
}

void SelectionModel::cancel()
{
    m_mode = SelectionMode::None;
    m_lasso.clear();
}

SelectionResult SelectionModel::selectAll()
{
    QImage mask(m_canvas, QImage::Format_Grayscale8);
    if (mask.isNull())
        return {false, QStringLiteral("There is not enough memory for a selection mask."), {}, {}, m_active, m_active};
    mask.fill(255);
    return replaceMask(std::move(mask), true);
}

SelectionResult SelectionModel::invert()
{
    if (!m_active)
        return selectAll();
    QImage mask = m_mask.copy();
    if (mask.isNull())
        return {false, QStringLiteral("There is not enough memory to invert the selection."), {}, {}, m_active, m_active};
    mask.invertPixels();
    return replaceMask(std::move(mask), true);
}

SelectionResult SelectionModel::clear()
{
    QImage mask(m_canvas, QImage::Format_Grayscale8);
    if (mask.isNull())
        return {false, QStringLiteral("There is not enough memory for a selection mask."), {}, {}, m_active, m_active};
    mask.fill(0);
    return replaceMask(std::move(mask), true);
}

SelectionResult SelectionModel::deselect()
{
    return replaceMask(QImage(), false);
}

bool SelectionModel::restoreState(const QImage &mask, bool active)
{
    if (active && (mask.size() != m_canvas || mask.format() != QImage::Format_Grayscale8 || mask.isNull()))
        return false;
    QImage restored = active ? mask.copy() : QImage();
    if (active && restored.isNull())
        return false;
    m_mask = std::move(restored);
    m_active = active;
    cancel();
    return true;
}

bool SelectionModel::contains(QPoint point) const noexcept
{
    if (!m_active)
        return true;
    if (point.x() < 0 || point.y() < 0 || point.x() >= m_canvas.width() || point.y() >= m_canvas.height())
        return false;
    const uchar *line = m_mask.constScanLine(point.y());
    return line && line[point.x()] != 0;
}

SelectionResult SelectionModel::replaceMask(QImage mask, bool active)
{
    SelectionResult result;
    result.beforeActive = m_active;
    result.beforeMask = m_active ? m_mask.copy() : QImage();
    if (m_active && result.beforeMask.isNull())
        return {false, QStringLiteral("There is not enough memory to record the selection change."), {}, {}, m_active, m_active};
    m_mask = std::move(mask);
    m_active = active;
    result.accepted = true;
    result.afterActive = m_active;
    result.afterMask = m_active ? m_mask.copy() : QImage();
    if (m_active && result.afterMask.isNull()) {
        m_mask = std::move(result.beforeMask);
        m_active = result.beforeActive;
        return {false, QStringLiteral("There is not enough memory to record the selection change."), {}, {}, m_active, m_active};
    }
    return result;
}

QImage SelectionModel::rasteriseGesture() const
{
    if (m_canvas.isEmpty())
        return {};
    QPainterPath path;
    path.setFillRule(Qt::OddEvenFill);
    if (m_mode == SelectionMode::Rectangle) {
        const int left = std::min(m_start.x(), m_current.x());
        const int top = std::min(m_start.y(), m_current.y());
        const int right = std::max(m_start.x(), m_current.x());
        const int bottom = std::max(m_start.y(), m_current.y());
        path.addRect(QRectF(left, top, static_cast<qreal>(right) - left + 1.0,
                            static_cast<qreal>(bottom) - top + 1.0));
    } else if (m_mode == SelectionMode::Lasso && m_lasso.size() >= 3) {
        path.moveTo(QPointF(m_lasso.front()));
        for (int i = 1; i < m_lasso.size(); ++i)
            path.lineTo(QPointF(m_lasso[i]));
        path.closeSubpath();
    } else {
        return {};
    }
    QImage mask(m_canvas, QImage::Format_Grayscale8);
    if (mask.isNull())
        return {};
    mask.fill(0);
    QPainter painter(&mask);
    painter.setRenderHint(QPainter::Antialiasing, false);
    painter.fillPath(path, Qt::white);
    painter.end();
    return mask;
}

} // namespace draw1
