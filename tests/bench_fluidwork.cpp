// Prototype worker timing only; does not measure GUI or tablet latency.
#include "core/FluidWork.h"
#include "core/FluidSnapshotCodec.h"
#include "core/FluidPreview.h"
#include <algorithm>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <vector>

static bool measure(int initialTiles)
{
    draw1::FluidSettings settings;
    draw1::FluidTimedSurface surface(1024, 128, 8, draw1::FluidMaterial::Watercolour, settings);
    for (int i = 0; i < initialTiles; ++i)
        if (!surface.depositColour(64 + i * 128, 64, 1.0, 0.5, 1.0, 0.8, 0.1, 0.2)) return false;
    if (!surface.addElapsedNanoseconds(1000000000)) return false;
    draw1::FluidTimedSnapshot initial;
    if (!surface.snapshot(initial)) return false;
    draw1::FluidWorkRequest request;
    request.generation = 1; request.sequence = 1; request.maxTiles = 8;
    request.steps = 3; request.previewRegion = QRect(0, 0, 1024, 128);
    if (!draw1::encodeFluidTimedSnapshot(initial, 8, request.snapshot)) return false;
    std::vector<double> times;
    for (int i = 0; i < 20; ++i) {
        draw1::FluidWorkResult result;
        const auto start = std::chrono::steady_clock::now();
        if (draw1::runFluidWork(request, result) != draw1::FluidWorkStatus::Succeeded) return false;
        const auto end = std::chrono::steady_clock::now();
        times.push_back(std::chrono::duration<double, std::milli>(end - start).count());
        request.snapshot = std::move(result.snapshot);
        ++request.sequence;
    }
    std::sort(times.begin(), times.end());
    std::cout << "canvas=1024x128 initial_tiles=" << initialTiles << " steps_per_job=3 samples=20"
              << std::fixed << std::setprecision(3) << " p50_ms=" << times[9] << " p95_ms=" << times[18]
              << " max_ms=" << times[19] << '\n';
    return true;
}

static bool measureStages()
{
    draw1::FluidSettings settings;
    draw1::FluidTimedSurface initialSurface(1024, 128, 8, draw1::FluidMaterial::Watercolour, settings);
    for (int i = 0; i < 8; ++i)
        if (!initialSurface.depositColour(64 + i * 128, 64, 1, .5, 1, .8, .1, .2)) return false;
    if (!initialSurface.addElapsedNanoseconds(1000000000)) return false;
    draw1::FluidTimedSnapshot initial;
    QByteArray bytes;
    if (!initialSurface.snapshot(initial) || !draw1::encodeFluidTimedSnapshot(initial, 8, bytes)) return false;
    std::vector<double> decode, restore, step, snapshot, render, encode;
    auto time = [](auto &&fn, std::vector<double> &values) {
        const auto start = std::chrono::steady_clock::now();
        const bool ok = fn();
        values.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
        return ok;
    };
    for (int i = 0; i < 20; ++i) {
        draw1::FluidTimedSnapshot decoded, next;
        if (!time([&] { return draw1::decodeFluidTimedSnapshot(bytes, 8, decoded); }, decode)) return false;
        draw1::FluidTimedSurface working(1024, 128, 8, decoded.profile.profile.material,
                                        decoded.profile.profile.settings, decoded.profile.boundary);
        if (!time([&] { return working.restore(decoded); }, restore)) return false;
        if (!time([&] { for (int n = 0; n < 3; ++n) if (!working.advancePending(1)) return false; return true; }, step)) return false;
        if (!time([&] { return working.snapshot(next); }, snapshot)) return false;
        QImage image;
        if (!time([&] { return draw1::renderFluidPreview(next.profile.state, 8, QRect(0, 0, 1024, 128), image); }, render)) return false;
        if (!time([&] { return draw1::encodeFluidTimedSnapshot(next, 8, bytes); }, encode)) return false;
    }
    auto p95 = [](std::vector<double> &samples) { std::sort(samples.begin(), samples.end()); return samples[18]; };
    std::cout << std::fixed << std::setprecision(3) << "stages_8_tiles_p95_ms decode=" << p95(decode)
              << " restore=" << p95(restore) << " step=" << p95(step) << " snapshot=" << p95(snapshot)
              << " render=" << p95(render) << " encode=" << p95(encode) << '\n';
    return true;
}

static bool measureMemory(int initialTiles)
{
    draw1::FluidSettings settings;
    draw1::FluidTimedSurface surface(1024, 128, 8, draw1::FluidMaterial::Watercolour, settings);
    for (int i = 0; i < initialTiles; ++i)
        if (!surface.depositColour(64 + i * 128, 64, 1, .5, 1, .8, .1, .2)) return false;
    if (!surface.addElapsedNanoseconds(1000000000)) return false;
    draw1::FluidMemoryWorkRequest request;
    request.generation = 1; request.sequence = 1; request.maxTiles = 8;
    request.steps = 3; request.previewRegion = QRect(0, 0, 1024, 128);
    if (!surface.snapshot(request.snapshot)) return false;
    std::vector<double> times;
    for (int i = 0; i < 20; ++i) {
        draw1::FluidMemoryWorkResult result;
        const auto start = std::chrono::steady_clock::now();
        if (draw1::runFluidMemoryWork(request, result) != draw1::FluidWorkStatus::Succeeded) return false;
        times.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
        request.snapshot = std::move(result.snapshot);
        ++request.sequence;
    }
    std::sort(times.begin(), times.end());
    std::cout << "memory_canvas=1024x128 initial_tiles=" << initialTiles << " steps_per_job=3 samples=20"
              << std::fixed << std::setprecision(3) << " p50_ms=" << times[9] << " p95_ms=" << times[18]
              << " max_ms=" << times[19] << '\n';
    return true;
}

int main()
{
    for (int count : {1, 8}) if (!measure(count)) return 1;
    if (!measureStages()) return 1;
    for (int count : {1, 8}) if (!measureMemory(count)) return 1;
    return 0;
}
