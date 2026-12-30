// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#pragma once

#include <QImage>
#include <QPoint>
#include <QSize>
#include <QString>
#include <QVector>

namespace draw1 {

enum class SelectionMode { None, Rectangle, Lasso };

struct SelectionResult {
    bool accepted = false;
    QString error;
    QImage beforeMask;
    QImage afterMask;
    bool beforeActive = false;
    bool afterActive = false;
};

// Owns a transient grayscale selection mask. An inactive mask allows all edits;
// an active all-zero mask allows none.
class SelectionModel final
{
public:
    explicit SelectionModel(QSize canvas = {});

    bool resize(QSize canvas);
    QSize size() const noexcept { return m_canvas; }
    SelectionMode mode() const noexcept { return m_mode; }
    bool active() const noexcept { return m_active; }

    void beginRect(QPoint start);
    void updateRect(QPoint current);
    void beginLasso(QPoint start);
    void appendLasso(QPoint point);
    SelectionResult finish();
    void cancel();

    SelectionResult selectAll();
    SelectionResult invert();
    SelectionResult clear();
    SelectionResult deselect();
    bool restoreState(const QImage &mask, bool active);

    bool contains(QPoint point) const noexcept;
    QImage maskSnapshot() const { return m_active ? m_mask : QImage(); }

private:
    SelectionResult replaceMask(QImage mask, bool active);
    QImage rasteriseGesture() const;

    QSize m_canvas;
    QImage m_mask;
    bool m_active = false;
    SelectionMode m_mode = SelectionMode::None;
    QPoint m_start;
    QPoint m_current;
    QVector<QPoint> m_lasso;
};

} // namespace draw1
