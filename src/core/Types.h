// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#pragma once

#include <QColor>
#include <QImage>
#include <QPainter>
#include <QPointF>
#include <QString>
#include <QVector>

#include <cmath>

namespace draw1 {

enum class BlendMode {
    Normal = 0,
    Multiply,
    Screen,
    Overlay,
    Darken,
    Lighten,
    ColorDodge,
    ColorBurn,
    HardLight,
    SoftLight,
    Add,
    Difference,
    Count
};

QString blendModeName(BlendMode mode);
QPainter::CompositionMode toComposition(BlendMode mode);

struct VectorPath {
    QVector<QPointF> points;
    QColor color = Qt::black;
    double width = 1.0;
};

struct Layer {
    int id = 0;
    QString name;
    QImage image;            // Format_ARGB32_Premultiplied, canvas sized
    bool vector = false;
    QVector<VectorPath> paths;
    double opacity = 1.0;    // 0..1
    bool visible = true;
    bool lockAlpha = false;  // "lock transparency"
    BlendMode blend = BlendMode::Normal;
    int revision = 0;        // bumped whenever pixels change (thumbnail cache key)
    bool clipped = false;    // clipping mask: only shows where the layer below has paint
    QImage mask;             // layer mask, Format_Grayscale8, 255 = shown, 0 = hidden; null = none
};

enum class CloneEdgeMode { Transparent, Clamp };

struct CloneSettings {
    bool sampleAllLayers = false;
    bool aligned = false;
    double scale = 1.0;
    double rotationDegrees = 0.0;
    CloneEdgeMode edgeMode = CloneEdgeMode::Transparent;
    bool showSourceMarker = true;

    bool isValid() const noexcept
    {
        return std::isfinite(scale) && scale >= 0.10 && scale <= 4.0
               && std::isfinite(rotationDegrees) && rotationDegrees >= -180.0 && rotationDegrees <= 180.0
               && (edgeMode == CloneEdgeMode::Transparent || edgeMode == CloneEdgeMode::Clamp);
    }
};

enum class StrokeKind { Paint, Erase, Smudge, Clone };

} // namespace draw1
