// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#pragma once

#include "FluidPaint.h"

namespace draw1 {

// Experimental reversible payload. It does not own the document undo stack.
class FluidCheckpoint final {
public:
    bool reset(const FluidSnapshot &before, const FluidSnapshot &after, std::size_t maxTiles)
    {
        if (before.width != after.width || before.height != after.height)
            return false;
        FluidSurface verifier(before.width, before.height, maxTiles);
        if (!verifier.restore(before) || !verifier.restore(after))
            return false;
        try {
            FluidSnapshot nextBefore = before;
            FluidSnapshot nextAfter = after;
            before_ = std::move(nextBefore);
            after_ = std::move(nextAfter);
            valid_ = true;
            return true;
        } catch (const std::bad_alloc &) {
            return false;
        }
    }

    bool undo(FluidSurface &target) const { return valid_ && target.restore(before_); }
    bool redo(FluidSurface &target) const { return valid_ && target.restore(after_); }

private:
    FluidSnapshot before_;
    FluidSnapshot after_;
    bool valid_ = false;
};
} // namespace draw1
