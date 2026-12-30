// Draw1 - SarkCore Systems (c) 2025-2026. Experimental simulation clock.
#pragma once

#include <algorithm>
#include <cstdint>

namespace draw1 {

struct FluidClockState {
    std::uint64_t pendingScaledUnits = 0;
    bool paused = false;
};

// One scaled unit is 1/120 nanosecond of active simulation time. A complete
// tick costs one billion units. The caller commits ticks only after success.
class FluidClock final {
public:
    static constexpr std::uint64_t unitsPerTick = 1000000000ULL;
    static constexpr std::uint64_t maxPendingUnits = 1200ULL * unitsPerTick;
    static constexpr int maxBatchTicks = 120;

    bool addElapsedNanoseconds(std::int64_t nanoseconds) noexcept
    {
        if (nanoseconds < 0) return false;
        if (paused_) return true;
        const auto elapsed = std::uint64_t(nanoseconds);
        if (elapsed > maxPendingUnits / 120) return false;
        const std::uint64_t units = elapsed * 120;
        if (units > maxPendingUnits - pending_) return false;
        pending_ += units;
        return true;
    }
    int availableTicks() const noexcept
    {
        return paused_ ? 0 : int(std::min<std::uint64_t>(pending_ / unitsPerTick, maxBatchTicks));
    }
    bool commitTicks(int ticks) noexcept
    {
        if (ticks < 0 || ticks > availableTicks()) return false;
        pending_ -= std::uint64_t(ticks) * unitsPerTick;
        return true;
    }
    void setPaused(bool paused) noexcept { paused_ = paused; }
    bool paused() const noexcept { return paused_; }
    std::uint64_t pendingScaledUnits() const noexcept { return pending_; }
    FluidClockState snapshot() const noexcept { return {pending_, paused_}; }
    bool restore(const FluidClockState &state) noexcept
    {
        if (state.pendingScaledUnits > maxPendingUnits) return false;
        pending_ = state.pendingScaledUnits;
        paused_ = state.paused;
        return true;
    }
private:
    std::uint64_t pending_ = 0;
    bool paused_ = false;
};
} // namespace draw1
