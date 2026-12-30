// Draw1 - SarkCore Systems (c) 2025-2026. Experimental contact-colour preview.
#pragma once

#include "FluidPaint.h"
#include <map>
#include <set>
#include <vector>

namespace draw1 {

// Display-only combination. Individual fields remain independent: this does
// not exchange pigment or model rewetting. Caller supplies a stable order.
inline bool combineFluidForPreview(const std::vector<const FluidSnapshot *> &inputs,
                                   std::size_t maxTiles, std::size_t maxCells, FluidSnapshot &out)
{
    if (inputs.empty() || inputs.size() > 8 || !inputs.front() || maxTiles == 0 || maxTiles > 64
        || maxCells == 0 || maxCells > 262144) return false;
    const int width = inputs.front()->width, height = inputs.front()->height;
    try {
        using Key = std::pair<int, int>;
        std::map<Key, FluidCell> cells;
        std::set<Key> tiles;
        auto add = [](double &target, double amount) {
            const double sum = target + amount;
            if (!std::isfinite(sum) || (amount > 0.0 && sum == target)) return false;
            target = sum;
            return true;
        };
        for (const FluidSnapshot *input : inputs) {
            if (!input || input->width != width || input->height != height || input->cells.size() > maxCells) return false;
            {
                FluidSurface verifier(width, height, maxTiles);
                if (!verifier.restore(*input)) return false;
            }
            for (const FluidSnapshotCell &record : input->cells) {
                const Key tile{record.x / FluidTile::side, record.y / FluidTile::side};
                tiles.insert(tile);
                if (tiles.size() > maxTiles) return false;
                const Key key{record.x, record.y};
                auto it = cells.find(key);
                if (it == cells.end()) {
                    if (cells.size() >= maxCells) return false;
                    it = cells.emplace(key, FluidCell{}).first;
                }
                FluidCell &to = it->second;
                const FluidCell &from = record.value;
                if (!add(to.water, from.water) || !add(to.pigment, from.pigment)
                    || !add(to.depositedPigment, from.depositedPigment)
                    || !add(to.red, from.red) || !add(to.green, from.green) || !add(to.blue, from.blue)
                    || !add(to.depositedRed, from.depositedRed) || !add(to.depositedGreen, from.depositedGreen)
                    || !add(to.depositedBlue, from.depositedBlue)) return false;
            }
        }
        FluidSnapshot result;
        result.width = width; result.height = height;
        result.cells.reserve(cells.size());
        for (const auto &entry : cells)
            result.cells.push_back({entry.first.first, entry.first.second, entry.second});
        FluidSurface verifier(width, height, maxTiles);
        if (!verifier.restore(result)) return false;
        out = std::move(result);
        return true;
    } catch (const std::bad_alloc &) { return false; }
}
} // namespace draw1
