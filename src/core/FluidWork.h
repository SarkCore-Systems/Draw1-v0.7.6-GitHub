// Draw1 - SarkCore Systems (c) 2025-2026. Experimental worker request.
#pragma once

#include "FluidTimedSurface.h"
#include <QByteArray>
#include <QImage>
#include <QRect>
#include <functional>

namespace draw1 {
enum class FluidWorkStatus { Succeeded, Cancelled, Invalid, Failed };
struct FluidWorkRequest {
    std::uint64_t generation = 0;
    std::uint64_t sequence = 0;
    std::size_t maxTiles = 0;
    int steps = 0;
    QRect previewRegion;
    QByteArray snapshot;
};
struct FluidWorkResult {
    std::uint64_t generation = 0;
    std::uint64_t sequence = 0;
    QByteArray snapshot;
    QImage preview;
};
struct FluidMemoryWorkRequest {
    std::uint64_t generation = 0;
    std::uint64_t sequence = 0;
    std::size_t maxTiles = 0;
    int steps = 0;
    QRect previewRegion;
    FluidTimedSnapshot snapshot;
};
struct FluidMemoryWorkResult {
    std::uint64_t generation = 0;
    std::uint64_t sequence = 0;
    FluidTimedSnapshot snapshot;
    QImage preview;
};

// Pure request processor; it does not schedule threads or touch a Document.
// The controller must check returned generation/sequence and reserve memory.
FluidWorkStatus runFluidWork(const FluidWorkRequest &request, FluidWorkResult &out,
                             const std::function<bool()> &cancel = {});
FluidWorkStatus runFluidMemoryWork(const FluidMemoryWorkRequest &request, FluidMemoryWorkResult &out,
                                   const std::function<bool()> &cancel = {});
} // namespace draw1
