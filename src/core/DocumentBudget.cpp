// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#include "DocumentBudget.h"

#include <limits>

namespace draw1 {

bool DocumentBudget::estimate(const MemoryFootprint &footprint, quint64 *total) noexcept
{
    if (!total)
        return false;
    quint64 sum = 0;
    const quint64 values[] = {footprint.layerBytes, footprint.maskBytes, footprint.compositeBytes,
                              footprint.undoBytes, footprint.selectionBytes, footprint.placementBytes,
                              footprint.stagingBytes};
    for (quint64 value : values) {
        if (value > std::numeric_limits<quint64>::max() - sum) {
            *total = std::numeric_limits<quint64>::max();
            return false;
        }
        sum += value;
    }
    *total = sum;
    return true;
}

bool DocumentBudget::fitsWithStaging(const MemoryFootprint &footprint, quint64 stagingBytes, quint64 limitBytes) noexcept
{
    if (stagingBytes > std::numeric_limits<quint64>::max() - footprint.stagingBytes)
        return false;
    MemoryFootprint anticipated = footprint;
    anticipated.stagingBytes += stagingBytes;
    quint64 total = 0;
    return estimate(anticipated, &total) && total <= limitBytes;
}

bool DocumentBudget::planeBytes(const QSize &size, quint32 bytesPerPixel, quint64 *bytes) noexcept
{
    if (!bytes)
        return false;
    *bytes = 0;
    if (size.width() <= 0 || size.height() <= 0 || bytesPerPixel == 0)
        return false;
    const quint64 width = static_cast<quint64>(size.width());
    const quint64 height = static_cast<quint64>(size.height());
    const quint64 maximum = std::numeric_limits<quint64>::max();
    if (width > maximum / height)
        return false;
    const quint64 pixels = width * height;
    if (pixels > maximum / bytesPerPixel)
        return false;
    *bytes = pixels * bytesPerPixel;
    return true;
}

bool DocumentBudget::estimateDocument(const QSize &size, int layers, bool masks, MemoryFootprint *out) noexcept
{
    if (!out || layers < 0 || layers > 64 || size.width() > 8192 || size.height() > 8192)
        return false;
    quint64 rgba = 0;
    quint64 gray = 0;
    if (!planeBytes(size, 4, &rgba) || !planeBytes(size, 1, &gray))
        return false;
    if (rgba && static_cast<quint64>(layers) > std::numeric_limits<quint64>::max() / rgba)
        return false;
    if (masks && gray && static_cast<quint64>(layers) > std::numeric_limits<quint64>::max() / gray)
        return false;
    MemoryFootprint estimate;
    estimate.layerBytes = rgba * static_cast<quint64>(layers);
    estimate.maskBytes = masks ? gray * static_cast<quint64>(layers) : 0;
    estimate.compositeBytes = rgba;
    estimate.selectionBytes = gray;
    quint64 total = 0;
    if (!DocumentBudget::estimate(estimate, &total))
        return false;
    *out = estimate;
    return true;
}

} // namespace draw1
