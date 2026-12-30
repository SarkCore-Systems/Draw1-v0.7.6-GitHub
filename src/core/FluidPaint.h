// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <new>
#include <utility>
#include <vector>

namespace draw1 {

// Experimental fluid data; not yet connected to the application.
struct FluidCell {
    double water = 0.0;
    double pigment = 0.0;
    double depositedPigment = 0.0;
    double red = 0.0, green = 0.0, blue = 0.0;
    double depositedRed = 0.0, depositedGreen = 0.0, depositedBlue = 0.0;
};

class FluidTile final {
public:
    static constexpr int side = 128;
    using Cells = std::array<FluidCell, side * side>;
    FluidTile() : cells_(std::make_unique<Cells>()) {}
    FluidTile(const FluidTile &other)
        : cells_(std::make_unique<Cells>(*other.cells_)), minWetX_(other.minWetX_), minWetY_(other.minWetY_),
          maxWetX_(other.maxWetX_), maxWetY_(other.maxWetY_) {}
    FluidTile &operator=(const FluidTile &) = delete;

    bool deposit(int x, int y, double water, double pigment) noexcept
    {
        return depositColour(x, y, water, pigment, 0.0, 0.0, 0.0);
    }

    bool depositColour(int x, int y, double water, double pigment, double red, double green, double blue) noexcept
    {
        const FluidCell addition{water, pigment, 0.0, red, green, blue};
        if (!inside(x, y) || !validCell(addition))
            return false;
        FluidCell &cell = (*cells_)[index(x, y)];
        FluidCell next = cell;
        next.water += water;
        next.pigment += pigment;
        next.red += red;
        next.green += green;
        next.blue += blue;
        if (!validCell(next) || (water > 0.0 && next.water == cell.water)
            || (pigment > 0.0 && next.pigment == cell.pigment)
            || (red > 0.0 && next.red == cell.red) || (green > 0.0 && next.green == cell.green)
            || (blue > 0.0 && next.blue == cell.blue))
            return false;
        cell = next;
        if (next.water > 0.0 || next.pigment > 0.0)
            includeWet(x, y);
        return true;
    }

    bool set(int x, int y, const FluidCell &cell) noexcept
    {
        if (!inside(x, y) || !validCell(cell))
            return false;
        (*cells_)[index(x, y)] = cell;
        if (cell.water > 0.0 || cell.pigment > 0.0)
            includeWet(x, y);
        return true;
    }

    bool dryNow() noexcept
    {
        for (const FluidCell &cell : *cells_) {
            const double sum = cell.depositedPigment + cell.pigment;
            if (!std::isfinite(sum) || (cell.pigment > 0.0 && sum == cell.depositedPigment)
                || !std::isfinite(cell.depositedRed + cell.red) || !std::isfinite(cell.depositedGreen + cell.green)
                || !std::isfinite(cell.depositedBlue + cell.blue)
                || (cell.red > 0.0 && cell.depositedRed + cell.red == cell.depositedRed)
                || (cell.green > 0.0 && cell.depositedGreen + cell.green == cell.depositedGreen)
                || (cell.blue > 0.0 && cell.depositedBlue + cell.blue == cell.depositedBlue))
                return false;
        }
        for (FluidCell &cell : *cells_) {
            cell.depositedPigment += cell.pigment;
            cell.depositedRed += cell.red;
            cell.depositedGreen += cell.green;
            cell.depositedBlue += cell.blue;
            cell.pigment = 0.0;
            cell.red = cell.green = cell.blue = 0.0;
            cell.water = 0.0;
        }
        clearWetBounds();
        return true;
    }

    bool dryFraction(double fraction) noexcept
    {
        if (!std::isfinite(fraction) || fraction < 0.0 || fraction > 1.0)
            return false;
        for (int y = minWetY_; y <= maxWetY_; ++y) {
            for (int x = minWetX_; x <= maxWetX_; ++x) {
                FluidCell result;
                if (!dryCell((*cells_)[index(x, y)], fraction, result))
                    return false;
            }
        }
        for (int y = minWetY_; y <= maxWetY_; ++y) {
            for (int x = minWetX_; x <= maxWetX_; ++x) {
                FluidCell &cell = (*cells_)[index(x, y)];
                FluidCell result;
                dryCell(cell, fraction, result);
                cell = result;
            }
        }
        if (fraction == 1.0)
            clearWetBounds();
        return true;
    }

    bool read(int x, int y, FluidCell &out) const noexcept
    {
        if (!inside(x, y))
            return false;
        out = (*cells_)[index(x, y)];
        return true;
    }

    // Transactional primitive for moving mobile pigment with water across tile edges.
    // The caller must enforce canvas, selection and material boundaries.
    static bool transfer(FluidTile &source, int sx, int sy, FluidTile &destination,
                         int dx, int dy, double requestedWater) noexcept
    {
        if (!inside(sx, sy) || !inside(dx, dy) || !std::isfinite(requestedWater)
            || requestedWater < 0.0)
            return false;
        FluidCell &from = (*source.cells_)[index(sx, sy)];
        FluidCell &to = (*destination.cells_)[index(dx, dy)];
        if (&from == &to || requestedWater == 0.0 || from.water == 0.0)
            return true;
        const double movedWater = std::min(requestedWater, from.water);
        const double fraction = movedWater / from.water;
        return transferExact(source, sx, sy, destination, dx, dy, movedWater, from.pigment * fraction,
                             from.red * fraction, from.green * fraction, from.blue * fraction);
    }

    // Fixed-step transfer uses amounts computed from the step's original state.
    static bool transferExact(FluidTile &source, int sx, int sy, FluidTile &destination,
                              int dx, int dy, double water, double pigment,
                              double red = 0.0, double green = 0.0, double blue = 0.0) noexcept
    {
        const FluidCell amount{water, pigment, 0.0, red, green, blue};
        if (!inside(sx, sy) || !inside(dx, dy) || !validCell(amount))
            return false;
        FluidCell &from = (*source.cells_)[index(sx, sy)];
        FluidCell &to = (*destination.cells_)[index(dx, dy)];
        if (&from == &to || (water == 0.0 && pigment == 0.0))
            return true;
        if (water > from.water || pigment > from.pigment || red > from.red || green > from.green || blue > from.blue)
            return false;
        FluidCell nextFrom = from, nextTo = to;
        nextFrom.water -= water; nextTo.water += water;
        nextFrom.pigment -= pigment; nextTo.pigment += pigment;
        nextFrom.red -= red; nextTo.red += red;
        nextFrom.green -= green; nextTo.green += green;
        nextFrom.blue -= blue; nextTo.blue += blue;
        if (!validCell(nextFrom) || !validCell(nextTo)
            || (water > 0.0 && (nextFrom.water == from.water || nextTo.water == to.water))
            || (pigment > 0.0 && (nextFrom.pigment == from.pigment || nextTo.pigment == to.pigment))
            || (red > 0.0 && (nextFrom.red == from.red || nextTo.red == to.red))
            || (green > 0.0 && (nextFrom.green == from.green || nextTo.green == to.green))
            || (blue > 0.0 && (nextFrom.blue == from.blue || nextTo.blue == to.blue)))
            return false;
        from = nextFrom;
        to = nextTo;
        if (to.water > 0.0 || to.pigment > 0.0)
            destination.includeWet(dx, dy);
        return true;
    }

private:
    friend class FluidSurface;
    // Only for a disposable next-step tile: on failure the caller discards it.
    bool dryFractionStaged(double fraction) noexcept
    {
        for (int y = minWetY_; y <= maxWetY_; ++y) {
            for (int x = minWetX_; x <= maxWetX_; ++x) {
                FluidCell &cell = (*cells_)[index(x, y)];
                FluidCell result;
                if (!dryCell(cell, fraction, result)) return false;
                cell = result;
            }
        }
        if (fraction == 1.0) clearWetBounds();
        return true;
    }
    // Used only on a disposable next-step buffer. Failure discards that buffer.
    static bool moveStepComponent(double &from, double &to, double amount) noexcept
    {
        if (amount == 0.0)
            return true;
        if (!std::isfinite(amount) || amount < 0.0 || amount > from)
            return false;
        const double nextFrom = from - amount, nextTo = to + amount;
        if (!std::isfinite(nextTo) || nextFrom == from || nextTo == to)
            return false;
        from = nextFrom;
        to = nextTo;
        return true;
    }
    static bool transferStep(FluidTile &source, int sx, int sy, FluidTile &destination,
                             int dx, int dy, double water, double pigment,
                             double red, double green, double blue) noexcept
    {
        FluidCell &from = (*source.cells_)[index(sx, sy)];
        FluidCell &to = (*destination.cells_)[index(dx, dy)];
        if (!moveStepComponent(from.water, to.water, water)
            || !moveStepComponent(from.pigment, to.pigment, pigment)
            || !moveStepComponent(from.red, to.red, red)
            || !moveStepComponent(from.green, to.green, green)
            || !moveStepComponent(from.blue, to.blue, blue))
            return false;
        if (to.water > 0.0 || to.pigment > 0.0)
            destination.includeWet(dx, dy);
        return true;
    }
    bool validWetCells() const noexcept
    {
        for (int y = minWetY_; y <= maxWetY_; ++y) {
            for (int x = minWetX_; x <= maxWetX_; ++x) {
                if (!validCell((*cells_)[index(x, y)]))
                    return false;
            }
        }
        return true;
    }
    void includeWet(int x, int y) noexcept
    {
        minWetX_ = std::min(minWetX_, x); minWetY_ = std::min(minWetY_, y);
        maxWetX_ = std::max(maxWetX_, x); maxWetY_ = std::max(maxWetY_, y);
    }
    void clearWetBounds() noexcept { minWetX_ = minWetY_ = side; maxWetX_ = maxWetY_ = -1; }
    static bool dryCell(const FluidCell &cell, double fraction, FluidCell &out) noexcept
    {
        out = cell;
        const double water = cell.water * fraction, pigment = cell.pigment * fraction;
        const double red = cell.red * fraction, green = cell.green * fraction, blue = cell.blue * fraction;
        out.water -= water;
        out.pigment -= pigment; out.depositedPigment += pigment;
        out.red -= red; out.depositedRed += red;
        out.green -= green; out.depositedGreen += green;
        out.blue -= blue; out.depositedBlue += blue;
        return validCell(out)
            && !(water > 0.0 && out.water == cell.water)
            && !(pigment > 0.0 && (out.pigment == cell.pigment || out.depositedPigment == cell.depositedPigment))
            && !(red > 0.0 && (out.red == cell.red || out.depositedRed == cell.depositedRed))
            && !(green > 0.0 && (out.green == cell.green || out.depositedGreen == cell.depositedGreen))
            && !(blue > 0.0 && (out.blue == cell.blue || out.depositedBlue == cell.depositedBlue));
    }
    static bool validCell(const FluidCell &cell) noexcept
    {
        const double values[] = {cell.water, cell.pigment, cell.depositedPigment, cell.red, cell.green,
                                 cell.blue, cell.depositedRed, cell.depositedGreen, cell.depositedBlue};
        for (double value : values) {
            if (!std::isfinite(value) || value < 0.0)
                return false;
        }
        return cell.red <= cell.pigment && cell.green <= cell.pigment && cell.blue <= cell.pigment
            && cell.depositedRed <= cell.depositedPigment && cell.depositedGreen <= cell.depositedPigment
            && cell.depositedBlue <= cell.depositedPigment;
    }
    static bool inside(int x, int y) noexcept { return x >= 0 && y >= 0 && x < side && y < side; }
    static std::size_t index(int x, int y) noexcept { return std::size_t(y) * side + std::size_t(x); }
    std::unique_ptr<Cells> cells_;
    int minWetX_ = side, minWetY_ = side, maxWetX_ = -1, maxWetY_ = -1;
};

struct FluidSnapshotCell {
    int x = 0;
    int y = 0;
    FluidCell value;
};

struct FluidSnapshot {
    int width = 0;
    int height = 0;
    std::vector<FluidSnapshotCell> cells;
};

// A copied selection mask. Coverage is applied once at deposition; nonzero
// cells form a barrier for later transport and drying.
class FluidBoundary final {
public:
    bool operator==(const FluidBoundary &) const = default;
    int canvasWidth() const noexcept { return canvasWidth_; }
    int canvasHeight() const noexcept { return canvasHeight_; }
    int x() const noexcept { return x_; }
    int y() const noexcept { return y_; }
    int width() const noexcept { return maskWidth_; }
    int height() const noexcept { return maskHeight_; }
    const std::vector<std::uint8_t> &coverage() const noexcept { return coverage_; }
    static FluidBoundary masked(int canvasWidth, int canvasHeight, int x, int y,
                                int width, int height, std::vector<std::uint8_t> coverage)
    {
        return FluidBoundary(canvasWidth, canvasHeight, x, y, width, height, std::move(coverage));
    }
    bool isValidFor(int width, int height) const noexcept
    {
        return canvasWidth_ == width && canvasHeight_ == height && width > 0 && height > 0
            && width <= 32768 && height <= 32768 && x_ >= 0 && y_ >= 0
            && maskWidth_ > 0 && maskHeight_ > 0 && x_ <= width && y_ <= height
            && maskWidth_ <= width - x_ && maskHeight_ <= height - y_
            && std::uint64_t(maskWidth_) * std::uint64_t(maskHeight_) <= 16u * 1024u * 1024u
            && coverage_.size() == std::uint64_t(maskWidth_) * std::uint64_t(maskHeight_);
    }
    std::uint8_t coverageAt(int x, int y) const noexcept
    {
        if (x < x_ || y < y_ || x - x_ >= maskWidth_ || y - y_ >= maskHeight_)
            return 0;
        const std::size_t index = std::size_t(y - y_) * std::size_t(maskWidth_) + std::size_t(x - x_);
        return index < coverage_.size() ? coverage_[index] : 0;
    }
private:
    FluidBoundary(int cw, int ch, int x, int y, int w, int h, std::vector<std::uint8_t> data)
        : canvasWidth_(cw), canvasHeight_(ch), x_(x), y_(y), maskWidth_(w), maskHeight_(h), coverage_(std::move(data)) {}
    int canvasWidth_, canvasHeight_, x_, y_, maskWidth_, maskHeight_;
    std::vector<std::uint8_t> coverage_;
};

// Experimental scalar field. Each advance uses a fixed step and publishes only
// on success. Application integration and cross-material interaction remain pending.
class FluidSurface final {
public:
    FluidSurface(int width, int height, std::size_t maxTiles) noexcept
        : width_(width), height_(height), maxTiles_(maxTiles) {}

    // RGB inputs are linear intensities in 0..1; channels are stored as pigment-weighted mass.
    bool depositColour(int x, int y, double water, double pigment, double pressure,
                       double red, double green, double blue)
    {
        if (!valid() || !insideCanvas(x, y) || !std::isfinite(water) || water < 0.0
            || !std::isfinite(pigment) || pigment < 0.0 || !std::isfinite(pressure) || pressure < 0.0 || pressure > 1.0
            || !std::isfinite(red) || red < 0.0 || red > 1.0 || !std::isfinite(green) || green < 0.0 || green > 1.0
            || !std::isfinite(blue) || blue < 0.0 || blue > 1.0)
            return false;
        water *= pressure;
        pigment *= pressure;
        if (water == 0.0 && pigment == 0.0)
            return true;
        try {
            const Key key{x / FluidTile::side, y / FluidTile::side};
            auto it = tiles_.find(key);
            if (it != tiles_.end())
                return it->second->depositColour(x % FluidTile::side, y % FluidTile::side, water, pigment,
                                                 pigment * red, pigment * green, pigment * blue);
            if (tiles_.size() >= maxTiles_)
                return false;
            auto tile = std::make_unique<FluidTile>();
            if (!tile->depositColour(x % FluidTile::side, y % FluidTile::side, water, pigment,
                                     pigment * red, pigment * green, pigment * blue))
                return false;
            tiles_.emplace(key, std::move(tile));
            return true;
        } catch (const std::bad_alloc &) {
            return false;
        }
    }

    // Experimental circular deposit. Saturation is a per-cell water cap.
    // A supplied selection mask is a snapshot owned by the caller.
    bool depositDab(double cx, double cy, double radius, double water, double pigment,
                    double pressure, double maxWater)
    {
        return depositColourDab(cx, cy, radius, water, pigment, pressure, maxWater, 0.0, 0.0, 0.0);
    }

    bool depositColourDab(double cx, double cy, double radius, double water, double pigment,
                          double pressure, double maxWater, double red, double green, double blue,
                          const FluidBoundary *boundary = nullptr)
    {
        if (!valid() || !std::isfinite(cx) || !std::isfinite(cy) || cx < 0.0 || cy < 0.0
            || cx >= width_ || cy >= height_ || !std::isfinite(radius) || radius < 0.5 || radius > 256.0
            || !std::isfinite(water) || water < 0.0 || !std::isfinite(pigment) || pigment < 0.0
            || !std::isfinite(pressure) || pressure < 0.0 || pressure > 1.0
            || !std::isfinite(maxWater) || maxWater <= 0.0
            || !std::isfinite(red) || red < 0.0 || red > 1.0 || !std::isfinite(green) || green < 0.0 || green > 1.0
            || !std::isfinite(blue) || blue < 0.0 || blue > 1.0
            || (boundary && !boundary->isValidFor(width_, height_)))
            return false;
        if (pressure == 0.0 || (water == 0.0 && pigment == 0.0))
            return true;
        try {
            FluidSurface staged(width_, height_, maxTiles_);
            staged.tiles_ = clone(tiles_);
            const int minX = std::max(0, int(std::floor(cx - radius)));
            const int minY = std::max(0, int(std::floor(cy - radius)));
            const int maxX = std::min(width_ - 1, int(std::ceil(cx + radius)));
            const int maxY = std::min(height_ - 1, int(std::ceil(cy + radius)));
            for (int y = minY; y <= maxY; ++y) {
                for (int x = minX; x <= maxX; ++x) {
                    const double coverage = boundary ? double(boundary->coverageAt(x, y)) / 255.0 : 1.0;
                    const double weight = coverage * std::max(0.0, 1.0 - std::hypot(x + 0.5 - cx, y + 0.5 - cy) / radius);
                    if (weight <= 0.0) continue;
                    const double requested = water * pressure * weight;
                    if (water > 0.0 && requested <= 0.0)
                        continue;
                    FluidCell existing;
                    if (!staged.read(x, y, existing))
                        return false;
                    const double accepted = water == 0.0 ? 0.0 : std::min(requested, std::max(0.0, maxWater - existing.water));
                    if (water > 0.0 && accepted == 0.0)
                        continue;
                    const double pigmentAmount = pigment * pressure * weight * (water == 0.0 ? 1.0 : accepted / requested);
                    if (!staged.depositColour(x, y, accepted, pigmentAmount, 1.0, red, green, blue))
                        return false;
                }
            }
            tiles_.swap(staged.tiles_);
            return true;
        } catch (const std::bad_alloc &) {
            return false;
        }
    }

    bool deposit(int x, int y, double water, double pigment, double pressure)
    {
        if (!valid() || !insideCanvas(x, y) || !std::isfinite(water) || !std::isfinite(pigment)
            || !std::isfinite(pressure) || water < 0.0 || pigment < 0.0 || pressure < 0.0 || pressure > 1.0)
            return false;
        water *= pressure;
        pigment *= pressure;
        if (water == 0.0 && pigment == 0.0)
            return true;
        try {
            const Key key{x / FluidTile::side, y / FluidTile::side};
            auto it = tiles_.find(key);
            if (it != tiles_.end())
                return it->second->deposit(x % FluidTile::side, y % FluidTile::side, water, pigment);
            if (tiles_.size() >= maxTiles_)
                return false;
            auto tile = std::make_unique<FluidTile>();
            if (!tile->deposit(x % FluidTile::side, y % FluidTile::side, water, pigment))
                return false;
            tiles_.emplace(key, std::move(tile));
            return true;
        } catch (const std::bad_alloc &) {
            return false;
        }
    }

    bool read(int x, int y, FluidCell &out) const noexcept
    {
        if (!valid() || !insideCanvas(x, y))
            return false;
        const auto it = tiles_.find({x / FluidTile::side, y / FluidTile::side});
        if (it == tiles_.end()) {
            out = {};
            return true;
        }
        return it->second->read(x % FluidTile::side, y % FluidTile::side, out);
    }

    bool advance(int fixedSteps, double spread, double dryingFraction = 0.0, const FluidBoundary *boundary = nullptr)
    {
        if (!valid() || fixedSteps < 0 || fixedSteps > 120 || !std::isfinite(spread) || spread < 0.0 || spread > 1.0
            || !std::isfinite(dryingFraction) || dryingFraction < 0.0 || dryingFraction > 1.0
            || (boundary && !boundary->isValidFor(width_, height_)))
            return false;
        if (fixedSteps == 0 || (spread == 0.0 && dryingFraction == 0.0) || tiles_.empty())
            return true;
        try {
            // The original remains untouched until every requested step succeeds.
            // For the first step it is also the read-only input, avoiding a full extra copy.
            Tiles working;
            const Tiles *current = &tiles_;
            for (int step = 0; step < fixedSteps; ++step) {
                Tiles next = clone(*current);
                for (const auto &entry : *current) {
                    const int baseX = entry.first.first * FluidTile::side;
                    const int baseY = entry.first.second * FluidTile::side;
                    FluidTile *sourceTile = next.at(entry.first).get();
                    std::array<FluidTile *, 4> adjacent{};
                    for (int y = entry.second->minWetY_; y <= entry.second->maxWetY_ && baseY + y < height_; ++y) {
                        for (int x = entry.second->minWetX_; x <= entry.second->maxWetX_ && baseX + x < width_; ++x) {
                            if (boundary && boundary->coverageAt(baseX + x, baseY + y) == 0)
                                continue;
                            FluidCell original;
                            entry.second->read(x, y, original);
                            const double amount = original.water * (spread / 4.0);
                            if (amount == 0.0)
                                continue;
                            constexpr int dx[4] = {-1, 1, 0, 0};
                            constexpr int dy[4] = {0, 0, -1, 1};
                            for (int direction = 0; direction < 4; ++direction) {
                                const int nx = baseX + x + dx[direction];
                                const int ny = baseY + y + dy[direction];
                                if (!insideCanvas(nx, ny) || (boundary && boundary->coverageAt(nx, ny) == 0))
                                    continue;
                                const Key target{nx / FluidTile::side, ny / FluidTile::side};
                                FluidTile *destination = sourceTile;
                                if (target != entry.first) {
                                    destination = adjacent[std::size_t(direction)];
                                    if (!destination) {
                                        auto it = next.find(target);
                                        if (it == next.end()) {
                                            if (next.size() >= maxTiles_)
                                                return false;
                                            it = next.emplace(target, std::make_unique<FluidTile>()).first;
                                        }
                                        destination = it->second.get();
                                        adjacent[std::size_t(direction)] = destination;
                                    }
                                }
                                const double pigment = original.pigment * (amount / original.water);
                                const double fraction = amount / original.water;
                                if (!FluidTile::transferStep(*sourceTile, x, y, *destination,
                                                             nx % FluidTile::side, ny % FluidTile::side, amount, pigment,
                                                             original.red * fraction, original.green * fraction, original.blue * fraction))
                                    return false;
                            }
                        }
                    }
                }
                if (dryingFraction > 0.0) {
                    for (auto &entry : next) {
                        if (!boundary) {
                            if (!entry.second->dryFractionStaged(dryingFraction))
                                return false;
                        } else {
                            FluidTile &tile = *entry.second;
                            const int baseX = entry.first.first * FluidTile::side;
                            const int baseY = entry.first.second * FluidTile::side;
                            for (int y = tile.minWetY_; y <= tile.maxWetY_; ++y) {
                                for (int x = tile.minWetX_; x <= tile.maxWetX_; ++x) {
                                    if (!boundary->coverageAt(baseX + x, baseY + y))
                                        continue;
                                    FluidCell &cell = (*tile.cells_)[FluidTile::index(x, y)];
                                    FluidCell dried;
                                    if (!FluidTile::dryCell(cell, dryingFraction, dried))
                                        return false;
                                    cell = dried;
                                }
                            }
                        }
                    }
                }
                // Staged drying already validates every affected cell. Cells
                // outside a frozen boundary cannot be changed by transport.
                // When no drying is requested, retain the full validation pass.
                if (dryingFraction == 0.0) {
                    for (const auto &entry : next) {
                        if (!entry.second->validWetCells())
                            return false;
                    }
                }
                working.swap(next);
                current = &working;
            }
            tiles_.swap(working);
            return true;
        } catch (const std::bad_alloc &) {
            return false;
        }
    }

    std::size_t tileCount() const noexcept { return tiles_.size(); }
    double totalWater() const noexcept { return total(true); }
    double totalPigment() const noexcept { return total(false); }

    bool dryNow()
    {
        if (!valid())
            return false;
        try {
            Tiles dried = clone(tiles_);
            for (auto &entry : dried) {
                if (!entry.second->dryNow())
                    return false;
            }
            tiles_.swap(dried);
            return true;
        } catch (const std::bad_alloc &) {
            return false;
        }
    }

    bool dryFraction(double fraction)
    {
        if (!valid() || !std::isfinite(fraction) || fraction < 0.0 || fraction > 1.0)
            return false;
        if (fraction == 0.0)
            return true;
        try {
            Tiles dried = clone(tiles_);
            for (auto &entry : dried) {
                if (!entry.second->dryFraction(fraction))
                    return false;
            }
            tiles_.swap(dried);
            return true;
        } catch (const std::bad_alloc &) {
            return false;
        }
    }

    bool snapshot(FluidSnapshot &out) const
    {
        if (!valid())
            return false;
        try {
            FluidSnapshot result;
            result.width = width_;
            result.height = height_;
            for (const auto &entry : tiles_) {
                const int baseX = entry.first.first * FluidTile::side;
                const int baseY = entry.first.second * FluidTile::side;
                for (int y = 0; y < FluidTile::side && baseY + y < height_; ++y) {
                    for (int x = 0; x < FluidTile::side && baseX + x < width_; ++x) {
                        FluidCell cell;
                        entry.second->read(x, y, cell);
                        if (cell.water != 0.0 || cell.pigment != 0.0 || cell.depositedPigment != 0.0)
                            result.cells.push_back({baseX + x, baseY + y, cell});
                    }
                }
            }
            out = std::move(result);
            return true;
        } catch (const std::bad_alloc &) {
            return false;
        }
    }

    bool restore(const FluidSnapshot &input)
    {
        if (!valid() || input.width != width_ || input.height != height_
            || input.cells.size() > maxTiles_ * std::size_t(FluidTile::side * FluidTile::side))
            return false;
        try {
            FluidSurface replacement(width_, height_, maxTiles_);
            for (const auto &record : input.cells) {
                if (!insideCanvas(record.x, record.y)
                    || (record.value.water == 0.0 && record.value.pigment == 0.0 && record.value.depositedPigment == 0.0))
                    return false;
                const Key key{record.x / FluidTile::side, record.y / FluidTile::side};
                auto it = replacement.tiles_.find(key);
                if (it == replacement.tiles_.end()) {
                    if (replacement.tiles_.size() >= maxTiles_)
                        return false;
                    it = replacement.tiles_.emplace(key, std::make_unique<FluidTile>()).first;
                }
                // Every valid record has nonzero mass or water, so the empty
                // replacement tile itself provides exact duplicate detection.
                FluidCell previous;
                if (!it->second->read(record.x % FluidTile::side, record.y % FluidTile::side, previous)
                    || previous.water != 0.0 || previous.pigment != 0.0 || previous.depositedPigment != 0.0)
                    return false;
                if (!it->second->set(record.x % FluidTile::side, record.y % FluidTile::side, record.value))
                    return false;
            }
            tiles_.swap(replacement.tiles_);
            return true;
        } catch (const std::bad_alloc &) {
            return false;
        }
    }

private:
    using Key = std::pair<int, int>;
    using Tiles = std::map<Key, std::unique_ptr<FluidTile>>;
    bool valid() const noexcept { return width_ > 0 && height_ > 0 && width_ <= 32768 && height_ <= 32768 && maxTiles_ > 0 && maxTiles_ <= 64; }
    bool insideCanvas(int x, int y) const noexcept { return x >= 0 && y >= 0 && x < width_ && y < height_; }
    static Tiles clone(const Tiles &input)
    {
        Tiles result;
        for (const auto &entry : input)
            result.emplace(entry.first, std::make_unique<FluidTile>(*entry.second));
        return result;
    }
    double total(bool water) const noexcept
    {
        double sum = 0.0;
        for (const auto &entry : tiles_) {
            for (int y = 0; y < FluidTile::side; ++y) {
                for (int x = 0; x < FluidTile::side; ++x) {
                    FluidCell cell;
                    entry.second->read(x, y, cell);
                    sum += water ? cell.water : cell.pigment + cell.depositedPigment;
                }
            }
        }
        return sum;
    }
    int width_;
    int height_;
    std::size_t maxTiles_;
    Tiles tiles_;
};

// Limit transfers to the mass present in a cell. On invalid input, return no transfers.
inline bool cappedFluidOutflows(double available, const std::array<double, 4> &requested,
                                std::array<double, 4> &output) noexcept
{
    const auto input = requested; // Permit the caller to reuse its input array as output.
    output.fill(0.0);
    if (!std::isfinite(available) || available < 0.0)
        return false;
    double largest = 0.0;
    for (double value : input) {
        if (!std::isfinite(value) || value < 0.0)
            return false;
        largest = std::max(largest, value);
    }
    if (largest == 0.0 || available == 0.0)
        return true;
    double normalisedSum = 0.0;
    for (double value : input)
        normalisedSum += value / largest;
    if (available / largest >= normalisedSum) {
        output = input;
    } else {
        for (std::size_t i = 0; i < input.size(); ++i)
            output[i] = available * ((input[i] / largest) / normalisedSum);
    }
    return true;
}

// Preliminary fluid settings. The solver and document integration are not yet implemented.
struct FluidSettings {
    double wetness = 0.60;
    double spread = 0.35;
    double dryingSeconds = 8.0;

    bool isValid() const noexcept
    {
        return std::isfinite(wetness) && wetness >= 0.0 && wetness <= 1.0
            && std::isfinite(spread) && spread >= 0.0 && spread <= 1.0
            && std::isfinite(dryingSeconds) && dryingSeconds >= 0.5 && dryingSeconds <= 60.0;
    }
};

} // namespace draw1
