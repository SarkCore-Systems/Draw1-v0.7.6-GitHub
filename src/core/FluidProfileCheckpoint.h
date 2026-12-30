// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#pragma once

#include "FluidProfiledSurface.h"

namespace draw1 {

// A reversible payload only; the Document undo stack is not wired up yet.
class FluidProfileCheckpoint final {
public:
    bool reset(const FluidProfileSnapshot &before, const FluidProfileSnapshot &after, std::size_t maxTiles)
    {
        if (!before.profile.isValid() || before.elapsedTicks > after.elapsedTicks
            || before.state.width != after.state.width || before.state.height != after.state.height)
            return false;
        try {
        FluidProfiledSurface verifier(before.state.width, before.state.height, maxTiles,
                                      before.profile.material, before.profile.settings, before.boundary);
        if (!verifier.restore(before) || !verifier.restore(after))
            return false;
            FluidProfileSnapshot nextBefore = before;
            FluidProfileSnapshot nextAfter = after;
            before_ = std::move(nextBefore);
            after_ = std::move(nextAfter);
            valid_ = true;
            return true;
        } catch (const std::bad_alloc &) {
            return false;
        }
    }
    bool undo(FluidProfiledSurface &target) const { return valid_ && target.restore(before_); }
    bool redo(FluidProfiledSurface &target) const { return valid_ && target.restore(after_); }

private:
    FluidProfileSnapshot before_;
    FluidProfileSnapshot after_;
    bool valid_ = false;
};
} // namespace draw1
