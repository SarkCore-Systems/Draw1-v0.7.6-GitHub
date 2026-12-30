// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#pragma once

#include "Types.h"

#include <QSize>

#include <array>
#include <cstdint>
#include <vector>

namespace draw1 {

struct LayerSnapshot {
    int id = 0;
    QString name;
    QImage image;
    QImage mask;
    double opacity = 1.0;
    bool visible = true;
    bool lockAlpha = false;
    BlendMode blend = BlendMode::Normal;
    bool clipped = false;
};

struct DocumentSnapshot {
    QSize size;
    QColor background = Qt::white;
    bool backgroundVisible = true;
    int activeLayer = 0;
    quint64 generation = 0;
    std::vector<LayerSnapshot> layers;
};

struct MemoryFootprint {
    quint64 layerBytes = 0;
    quint64 maskBytes = 0;
    quint64 compositeBytes = 0;
    quint64 undoBytes = 0;
    quint64 selectionBytes = 0;
    quint64 placementBytes = 0;
    quint64 stagingBytes = 0;
};

class DocumentBudget final
{
public:
    static bool estimate(const MemoryFootprint &footprint, quint64 *total) noexcept;
    static bool fitsWithStaging(const MemoryFootprint &footprint, quint64 stagingBytes, quint64 limitBytes) noexcept;
    static bool planeBytes(const QSize &size, quint32 bytesPerPixel, quint64 *bytes) noexcept;
    static bool estimateDocument(const QSize &size, int layers, bool masks, MemoryFootprint *out) noexcept;
};

} // namespace draw1
