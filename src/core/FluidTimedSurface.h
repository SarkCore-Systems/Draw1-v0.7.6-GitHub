// Draw1 - SarkCore Systems (c) 2025-2026. Experimental timed fluid surface.
#pragma once

#include "FluidClock.h"
#include "FluidProfiledSurface.h"

namespace draw1 {

struct FluidTimedSnapshot {
    FluidProfileSnapshot profile;
    FluidClockState clock;
};

// Single-profile prototype. The clock's pending time is consumed only after
// every requested simulation step has succeeded and been published.
class FluidTimedSurface final {
public:
    FluidTimedSurface(int width, int height, std::size_t maxTiles, FluidMaterial material,
                      const FluidSettings &settings, std::optional<FluidBoundary> boundary = std::nullopt)
        : surface_(width, height, maxTiles, material, settings, std::move(boundary)) {}

    bool depositColour(int x, int y, double water, double pigment, double pressure,
                       double red, double green, double blue)
    {
        return surface_.depositColour(x, y, water, pigment, pressure, red, green, blue);
    }
    bool depositColourDab(double cx, double cy, double radius, double water, double pigment,
                          double pressure, double maxWater, double red, double green, double blue)
    {
        return surface_.depositColourDab(cx, cy, radius, water, pigment, pressure, maxWater, red, green, blue);
    }
    bool addElapsedNanoseconds(std::int64_t nanoseconds) noexcept { return clock_.addElapsedNanoseconds(nanoseconds); }
    int availableTicks() const noexcept { return clock_.availableTicks(); }
    void setPaused(bool paused) noexcept { clock_.setPaused(paused); }
    bool advancePending(int maximumTicks)
    {
        if (maximumTicks < 1 || maximumTicks > FluidClock::maxBatchTicks) return false;
        const int ticks = std::min(maximumTicks, clock_.availableTicks());
        if (ticks == 0) return surface_.isValid();
        if (!surface_.advance(ticks)) return false;
        return clock_.commitTicks(ticks);
    }
    bool snapshot(FluidTimedSnapshot &out) const
    {
        FluidTimedSnapshot result;
        if (!surface_.snapshot(result.profile)) return false;
        result.clock = clock_.snapshot();
        out = std::move(result);
        return true;
    }
    bool restore(const FluidTimedSnapshot &input)
    {
        FluidClock staged;
        if (!staged.restore(input.clock) || !surface_.restore(input.profile)) return false;
        clock_ = staged;
        return true;
    }
private:
    FluidProfiledSurface surface_;
    FluidClock clock_;
};
} // namespace draw1
