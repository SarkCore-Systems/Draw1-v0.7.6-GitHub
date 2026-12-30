// Draw1 - SarkCore Systems (c) 2025-2026. Experimental worker request.
#include "FluidWork.h"
#include "FluidPreview.h"
#include "FluidSnapshotCodec.h"

namespace draw1 {
FluidWorkStatus runFluidMemoryWork(const FluidMemoryWorkRequest &request, FluidMemoryWorkResult &out,
                                   const std::function<bool()> &cancel)
{
    const auto &input = request.snapshot;
    const QRect region = request.previewRegion;
    if (!request.generation || !request.sequence || request.maxTiles == 0 || request.maxTiles > 8
        || request.steps < 1 || request.steps > FluidClock::maxBatchTicks
        || input.profile.state.cells.size() > request.maxTiles * std::size_t(FluidTile::side * FluidTile::side)
        || region.x() < 0 || region.y() < 0 || region.width() <= 0 || region.height() <= 0
        || qint64(region.x()) + region.width() > input.profile.state.width
        || qint64(region.y()) + region.height() > input.profile.state.height
        || quint64(region.width()) * quint64(region.height()) > 4ull * 1024 * 1024)
        return FluidWorkStatus::Invalid;
    try {
        if (cancel && cancel()) return FluidWorkStatus::Cancelled;
        FluidTimedSurface working(input.profile.state.width, input.profile.state.height, request.maxTiles,
                                  input.profile.profile.material, input.profile.profile.settings, input.profile.boundary);
        if (!working.restore(input)) return FluidWorkStatus::Invalid;
        for (int step = 0; step < request.steps && working.availableTicks() > 0; ++step) {
            if (cancel && cancel()) return FluidWorkStatus::Cancelled;
            if (!working.advancePending(1)) return FluidWorkStatus::Failed;
        }
        if (cancel && cancel()) return FluidWorkStatus::Cancelled;
        FluidMemoryWorkResult result;
        result.generation = request.generation;
        result.sequence = request.sequence;
        if (!working.snapshot(result.snapshot)
            || !renderFluidPreview(result.snapshot.profile.state, request.maxTiles, region, result.preview))
            return FluidWorkStatus::Failed;
        if (cancel && cancel()) return FluidWorkStatus::Cancelled;
        out = std::move(result);
        return FluidWorkStatus::Succeeded;
    } catch (...) {
        return FluidWorkStatus::Failed;
    }
}

FluidWorkStatus runFluidWork(const FluidWorkRequest &request, FluidWorkResult &out,
                             const std::function<bool()> &cancel)
{
    constexpr qsizetype maxSnapshotBytes = 32 * 1024 * 1024;
    if (!request.generation || !request.sequence || request.maxTiles == 0 || request.maxTiles > 8
        || request.steps < 1 || request.steps > FluidClock::maxBatchTicks
        || request.snapshot.isEmpty() || request.snapshot.size() > maxSnapshotBytes
        || request.previewRegion.width() <= 0 || request.previewRegion.height() <= 0
        || quint64(request.previewRegion.width()) * quint64(request.previewRegion.height()) > 4ull * 1024 * 1024)
        return FluidWorkStatus::Invalid;
    try {
        if (cancel && cancel()) return FluidWorkStatus::Cancelled;
        FluidTimedSnapshot decoded;
        if (!decodeFluidTimedSnapshot(request.snapshot, request.maxTiles, decoded)) return FluidWorkStatus::Invalid;
        FluidTimedSurface working(decoded.profile.state.width, decoded.profile.state.height, request.maxTiles,
                                  decoded.profile.profile.material, decoded.profile.profile.settings,
                                  decoded.profile.boundary);
        if (!working.restore(decoded)) return FluidWorkStatus::Invalid;
        for (int step = 0; step < request.steps && working.availableTicks() > 0; ++step) {
            if (cancel && cancel()) return FluidWorkStatus::Cancelled;
            if (!working.advancePending(1)) return FluidWorkStatus::Failed;
        }
        if (cancel && cancel()) return FluidWorkStatus::Cancelled;
        FluidTimedSnapshot next;
        if (!working.snapshot(next)) return FluidWorkStatus::Failed;
        FluidWorkResult result;
        result.generation = request.generation;
        result.sequence = request.sequence;
        if (!renderFluidPreview(next.profile.state, request.maxTiles, request.previewRegion, result.preview)
            || !encodeFluidTimedSnapshot(next, request.maxTiles, result.snapshot)
            || result.snapshot.size() > maxSnapshotBytes)
            return FluidWorkStatus::Failed;
        if (cancel && cancel()) return FluidWorkStatus::Cancelled;
        out = std::move(result);
        return FluidWorkStatus::Succeeded;
    } catch (...) {
        return FluidWorkStatus::Failed;
    }
}
} // namespace draw1
