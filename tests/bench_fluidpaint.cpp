// Internal fluid-core microbenchmark; does not measure the Draw1 GUI.
#include "core/FluidPaint.h"
#include "core/FluidProfiledSurface.h"

#include <algorithm>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <vector>

static bool measure(int canvasSize, int count)
{
    draw1::FluidSurface surface(canvasSize, canvasSize, 64);
    for (int i = 0; i < count; ++i) {
        const int x = 64 + (i % 8) * 128;
        const int y = 64 + (i / 8) * 128;
        if (!surface.depositColour(x, y, 1.0, 0.5, 1.0, 0.8, 0.1, 0.2))
            return false;
    }
    std::vector<double> milliseconds;
    for (int i = 0; i < 120; ++i) {
        const auto start = std::chrono::steady_clock::now();
        if (!surface.advance(1, 0.35))
            return false;
        const auto end = std::chrono::steady_clock::now();
        milliseconds.push_back(std::chrono::duration<double, std::milli>(end - start).count());
    }
    std::sort(milliseconds.begin(), milliseconds.end());
    std::cout << "canvas=" << canvasSize << "x" << canvasSize << " initial_tiles=" << count
              << " final_tiles=" << surface.tileCount() << " tile_cell_bytes=" << sizeof(draw1::FluidTile::Cells)
              << std::fixed << std::setprecision(3) << " p50_ms=" << milliseconds[59]
              << " p95_ms=" << milliseconds[113] << " p99_ms=" << milliseconds[118] << '\n';
    return true;
}

static bool measureProfiled(int count)
{
    draw1::FluidSettings settings;
    draw1::FluidProfiledSurface surface(2048, 2048, 64, draw1::FluidMaterial::Watercolour, settings);
    for (int i = 0; i < count; ++i) {
        if (!surface.depositColour(64 + (i % 8) * 128, 64 + (i / 8) * 128, 1.0, 0.5, 1.0, 0.8, 0.1, 0.2))
            return false;
    }
    std::vector<double> milliseconds;
    for (int i = 0; i < 120; ++i) {
        const auto start = std::chrono::steady_clock::now();
        if (!surface.advance(1))
            return false;
        const auto end = std::chrono::steady_clock::now();
        milliseconds.push_back(std::chrono::duration<double, std::milli>(end - start).count());
    }
    std::sort(milliseconds.begin(), milliseconds.end());
    std::cout << "profiled_canvas=2048x2048 initial_tiles=" << count << std::fixed << std::setprecision(3)
              << " p50_ms=" << milliseconds[59] << " p95_ms=" << milliseconds[113] << " p99_ms=" << milliseconds[118] << '\n';
    return true;
}

int main()
{
    for (const auto &scenario : {std::pair{2048, 1}, std::pair{2048, 8}, std::pair{2048, 32}, std::pair{4096, 8}}) {
        if (!measure(scenario.first, scenario.second)) {
            std::cerr << "Scenario failed: " << scenario.first << " " << scenario.second << '\n';
            return 1;
        }
    }
    for (int count : {1, 8, 32}) {
        if (!measureProfiled(count)) {
            std::cerr << "Profiled scenario failed: " << count << '\n';
            return 1;
        }
    }
    return 0;
}
