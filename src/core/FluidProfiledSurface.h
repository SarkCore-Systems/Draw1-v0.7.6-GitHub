// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#pragma once

#include "FluidPaint.h"
#include <cstdint>
#include <limits>
#include <optional>

namespace draw1 {

enum class FluidMaterial { Watercolour, Liquid };

struct FluidProfile {
    FluidMaterial material = FluidMaterial::Watercolour;
    FluidSettings settings;
    bool isValid() const noexcept
    {
        return (material == FluidMaterial::Watercolour || material == FluidMaterial::Liquid) && settings.isValid();
    }
};

struct FluidProfileSnapshot {
    FluidProfile profile;
    std::uint64_t elapsedTicks = 0;
    FluidSnapshot state;
    std::optional<FluidBoundary> boundary;
};

// Experimental one-profile simulation. Cross-profile mixing and persistence are pending.
// The copied profile is immutable for the lifetime of this surface.
class FluidProfiledSurface final {
public:
    FluidProfiledSurface(int width, int height, std::size_t maxTiles, FluidMaterial material, const FluidSettings &settings,
                         std::optional<FluidBoundary> boundary = std::nullopt)
        : width_(width), height_(height), maxTiles_(maxTiles), profile_{material, settings},
          boundary_(std::move(boundary)), surface_(width, height, maxTiles) {}

    bool isValid() const noexcept
    {
        return profile_.isValid() && width_ > 0 && height_ > 0 && width_ <= 32768 && height_ <= 32768
            && maxTiles_ > 0 && maxTiles_ <= 64 && (!boundary_ || boundary_->isValidFor(width_, height_));
    }
    const FluidProfile &profile() const noexcept { return profile_; }
    bool depositColour(int x, int y, double water, double pigment, double pressure, double red, double green, double blue)
    {
        if (!isValid() || !std::isfinite(pressure) || pressure < 0.0 || pressure > 1.0)
            return false;
        const double coverage = boundary_ ? double(boundary_->coverageAt(x, y)) / 255.0 : 1.0;
        return surface_.depositColour(x, y, water, pigment, pressure * coverage, red, green, blue);
    }
    bool depositColourDab(double cx, double cy, double radius, double water, double pigment,
                          double pressure, double maxWater, double red, double green, double blue)
    {
        if (!isValid() || !std::isfinite(water) || water < 0.0) return false;
        return surface_.depositColourDab(cx, cy, radius, water * profile_.settings.wetness, pigment,
                                         pressure, maxWater, red, green, blue, boundary_ ? &*boundary_ : nullptr);
    }
    bool read(int x, int y, FluidCell &out) const noexcept { return isValid() && surface_.read(x, y, out); }
    bool dryNow() { return isValid() && surface_.dryNow(); }
    bool snapshot(FluidProfileSnapshot &out) const
    {
        if (!isValid())
            return false;
        try {
        FluidProfileSnapshot result;
        result.profile = profile_;
        result.elapsedTicks = elapsedTicks_;
        result.boundary = boundary_;
        if (!surface_.snapshot(result.state))
            return false;
        out = std::move(result);
        return true;
        } catch (const std::bad_alloc &) { return false; }
    }
    bool restore(const FluidProfileSnapshot &input)
    {
        if (!isValid() || !input.profile.isValid() || input.profile.material != profile_.material
            || input.profile.settings.wetness != profile_.settings.wetness
            || input.profile.settings.spread != profile_.settings.spread
            || input.profile.settings.dryingSeconds != profile_.settings.dryingSeconds
            || input.boundary != boundary_)
            return false;
        if (boundary_) for (const auto &cell : input.state.cells)
            if (boundary_->coverageAt(cell.x, cell.y) == 0) return false;
        if (!surface_.restore(input.state))
            return false;
        elapsedTicks_ = input.elapsedTicks;
        return true;
    }

    // Each tick represents 1/120 second. The provisional rate leaves 1% of
    // mobile paint after the specified drying time; artistic tuning is pending.
    bool advance(int fixedSteps)
    {
        if (!isValid() || fixedSteps < 0 || fixedSteps > 120
            || std::uint64_t(fixedSteps) > std::numeric_limits<std::uint64_t>::max() - elapsedTicks_)
            return false;
        if (fixedSteps == 0)
            return true;
        const double fraction = -std::expm1(std::log(0.01) / (120.0 * profile_.settings.dryingSeconds));
        if (!surface_.advance(fixedSteps, profile_.settings.spread, fraction, boundary_ ? &*boundary_ : nullptr))
            return false;
        elapsedTicks_ += std::uint64_t(fixedSteps);
        return true;
    }

private:
    int width_;
    int height_;
    std::size_t maxTiles_;
    const FluidProfile profile_;
    const std::optional<FluidBoundary> boundary_;
    FluidSurface surface_;
    std::uint64_t elapsedTicks_ = 0;
};
} // namespace draw1
