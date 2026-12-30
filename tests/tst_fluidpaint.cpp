#include "core/FluidPaint.h"
#include "core/FluidSnapshotCodec.h"
#include "core/FluidCheckpoint.h"
#include "core/FluidProfiledSurface.h"
#include "core/FluidProfileCheckpoint.h"
#include "core/FluidClock.h"
#include "core/FluidTimedSurface.h"
#include "core/FluidPreview.h"
#include "core/FluidContactColour.h"
#include "core/FluidWork.h"

#include <QtTest>
#include <QDataStream>
#include <QCryptographicHash>
#include <array>
#include <limits>
#include <memory>

using namespace draw1;

class FluidPaintTest final : public QObject
{
    Q_OBJECT
private slots:
    void failedStagedDryingDoesNotPublishEarlierCells()
    {
        FluidSnapshot input;
        input.width = 2; input.height = 1;
        FluidCell first; first.water = 1; first.pigment = 1;
        FluidCell second; second.water = 1; second.pigment = 1;
        second.depositedPigment = std::numeric_limits<double>::max();
        input.cells = {{0, 0, first}, {1, 0, second}};
        FluidSurface surface(2, 1, 1);
        QVERIFY(surface.restore(input));
        QByteArray before, after;
        QVERIFY(encodeFluidSnapshot(input, 1, before));
        QVERIFY(!surface.advance(1, 0.0, 0.5));
        FluidSnapshot actual;
        QVERIFY(surface.snapshot(actual));
        QVERIFY(encodeFluidSnapshot(actual, 1, after));
        QCOMPARE(after, before);
    }
    void inMemoryFluidWorkIsOwnedDeterministicAndAtomic()
    {
        FluidSettings settings;
        FluidTimedSurface surface(8, 8, 1, FluidMaterial::Watercolour, settings);
        QVERIFY(surface.depositColourDab(3.5, 3.5, 0.5, 1, 1, 1, 2, 1, 0, 0));
        QVERIFY(surface.addElapsedNanoseconds(1000000000));
        FluidMemoryWorkRequest request;
        request.generation = 7; request.sequence = 42; request.maxTiles = 1;
        request.steps = 3; request.previewRegion = QRect(0, 0, 8, 8);
        QVERIFY(surface.snapshot(request.snapshot));
        FluidMemoryWorkResult a, b;
        QCOMPARE(runFluidMemoryWork(request, a), FluidWorkStatus::Succeeded);
        QCOMPARE(runFluidMemoryWork(request, b), FluidWorkStatus::Succeeded);
        QCOMPARE(a.sequence, std::uint64_t(42));
        QCOMPARE(a.snapshot.profile.elapsedTicks, std::uint64_t(3));
        QCOMPARE(request.snapshot.profile.elapsedTicks, std::uint64_t(0));
        QCOMPARE(a.preview, b.preview);
        QByteArray left, right;
        QVERIFY(encodeFluidTimedSnapshot(a.snapshot, 1, left));
        QVERIFY(encodeFluidTimedSnapshot(b.snapshot, 1, right));
        QCOMPARE(left, right);
        a.snapshot.profile.state.cells.clear();
        QVERIFY(!request.snapshot.profile.state.cells.empty());
        QCOMPARE(runFluidMemoryWork(request, b, [] { return true; }), FluidWorkStatus::Cancelled);
        QCOMPARE(b.sequence, std::uint64_t(42));
        request.maxTiles = 9;
        QCOMPARE(runFluidMemoryWork(request, b), FluidWorkStatus::Invalid);
        QCOMPARE(b.sequence, std::uint64_t(42));
    }
    void restoreRejectsDuplicateCoordinatesWithoutChangingExistingState()
    {
        FluidSurface surface(256, 1, 2);
        QVERIFY(surface.depositColour(200, 0, 1, 1, 1, 0, 0, 1));
        FluidSnapshot original;
        QVERIFY(surface.snapshot(original));
        FluidSnapshot duplicate;
        duplicate.width = 256; duplicate.height = 1;
        duplicate.cells.push_back({3, 0, FluidCell{1.0, 0.5}});
        duplicate.cells.push_back({3, 0, FluidCell{2.0, 0.8}});
        QVERIFY(!surface.restore(duplicate));
        FluidSnapshot actual;
        QVERIFY(surface.snapshot(actual));
        QByteArray before, after;
        QVERIFY(encodeFluidSnapshot(original, 2, before));
        QVERIFY(encodeFluidSnapshot(actual, 2, after));
        QCOMPARE(after, before);
    }
    void fluidWorkProducesOwnedDeterministicStateAndPreview()
    {
        FluidSettings settings;
        settings.spread = 0.3;
        FluidTimedSurface surface(8, 8, 1, FluidMaterial::Watercolour, settings);
        QVERIFY(surface.depositColourDab(3.5, 3.5, 0.5, 1, 1, 1, 2, 1, 0, 0));
        QVERIFY(surface.addElapsedNanoseconds(1000000000));
        FluidTimedSnapshot initial;
        QVERIFY(surface.snapshot(initial));
        FluidWorkRequest request;
        request.generation = 7; request.sequence = 42; request.maxTiles = 1;
        request.steps = 3; request.previewRegion = QRect(0, 0, 8, 8);
        QVERIFY(encodeFluidTimedSnapshot(initial, 1, request.snapshot));
        const QByteArray original = request.snapshot;
        FluidWorkResult first, second;
        QCOMPARE(runFluidWork(request, first), FluidWorkStatus::Succeeded);
        QCOMPARE(runFluidWork(request, second), FluidWorkStatus::Succeeded);
        QCOMPARE(first.generation, std::uint64_t(7));
        QCOMPARE(first.sequence, std::uint64_t(42));
        QCOMPARE(first.snapshot, second.snapshot);
        QCOMPARE(first.preview, second.preview);
        QCOMPARE(request.snapshot, original);
        FluidTimedSnapshot actual;
        QVERIFY(decodeFluidTimedSnapshot(first.snapshot, 1, actual));
        QCOMPARE(actual.profile.elapsedTicks, std::uint64_t(3));
        QVERIFY(first.preview.pixelColor(3, 3).alpha() > 0);
    }

    void fluidWorkCancellationAndInvalidRequestsAreAtomic()
    {
        FluidSettings settings;
        FluidTimedSurface surface(8, 8, 1, FluidMaterial::Liquid, settings);
        QVERIFY(surface.addElapsedNanoseconds(1000000000));
        FluidTimedSnapshot initial;
        QVERIFY(surface.snapshot(initial));
        FluidWorkRequest request;
        request.generation = 1; request.sequence = 1; request.maxTiles = 1;
        request.steps = 3; request.previewRegion = QRect(0, 0, 8, 8);
        QVERIFY(encodeFluidTimedSnapshot(initial, 1, request.snapshot));
        FluidWorkResult result;
        result.sequence = 99;
        QCOMPARE(runFluidWork(request, result, [] { return true; }), FluidWorkStatus::Cancelled);
        QCOMPARE(result.sequence, std::uint64_t(99));
        int checks = 0;
        QCOMPARE(runFluidWork(request, result, [&checks] { return ++checks >= 4; }), FluidWorkStatus::Cancelled);
        QCOMPARE(result.sequence, std::uint64_t(99));
        FluidTimedSnapshot unchanged;
        QVERIFY(decodeFluidTimedSnapshot(request.snapshot, 1, unchanged));
        QCOMPARE(unchanged.profile.elapsedTicks, std::uint64_t(0));
        request.steps = 121;
        QCOMPARE(runFluidWork(request, result), FluidWorkStatus::Invalid);
        QCOMPARE(result.sequence, std::uint64_t(99));
        request.steps = 1;
        request.maxTiles = 9;
        QCOMPARE(runFluidWork(request, result), FluidWorkStatus::Invalid);
        QCOMPARE(result.sequence, std::uint64_t(99));
    }
    void contactColourCombinesProfilesWithoutChangingInputs()
    {
        FluidSurface red(8, 4, 1), blue(8, 4, 1);
        QVERIFY(red.depositColour(2, 1, 1, 1, 1, 1, 0, 0));
        QVERIFY(blue.depositColour(2, 1, 1, 1, 1, 0, 0, 1));
        QVERIFY(blue.depositColour(4, 1, 1, 0.5, 1, 0, 0, 1));
        FluidSnapshot a, b, mixed;
        QVERIFY(red.snapshot(a));
        QVERIFY(blue.snapshot(b));
        QVERIFY(combineFluidForPreview({&a, &b}, 1, 8, mixed));
        QCOMPARE(mixed.cells.size(), std::size_t(2));
        QImage preview;
        QVERIFY(renderFluidPreview(mixed, 1, QRect(0, 0, 8, 4), preview));
        const QColor overlap = preview.pixelColor(2, 1);
        QVERIFY(qAbs(overlap.red() - overlap.blue()) <= 1);
        QVERIFY(overlap.red() > 180);
        QByteArray first, second;
        QVERIFY(encodeFluidSnapshot(mixed, 1, first));
        FluidSnapshot repeated;
        QVERIFY(combineFluidForPreview({&a, &b}, 1, 8, repeated));
        QVERIFY(encodeFluidSnapshot(repeated, 1, second));
        QCOMPARE(first, second);
        QVERIFY(!combineFluidForPreview({&a, &b}, 1, 1, mixed));
        QVERIFY(encodeFluidSnapshot(mixed, 1, second));
        QCOMPARE(first, second);
        QCOMPARE(a.cells.size(), std::size_t(1));
        QCOMPARE(b.cells.size(), std::size_t(2));
    }

    void contactColourRejectsOverflowAndInvalidInputsAtomically()
    {
        FluidSnapshot huge;
        huge.width = 4; huge.height = 4;
        FluidCell value;
        value.pigment = std::numeric_limits<double>::max();
        huge.cells.push_back({1, 1, value});
        FluidSnapshot out;
        out.width = 7; out.height = 3;
        QVERIFY(!combineFluidForPreview({&huge, &huge}, 1, 4, out));
        QCOMPARE(out.width, 7);
        QCOMPARE(out.height, 3);
        QVERIFY(out.cells.empty());
        QVERIFY(!combineFluidForPreview({nullptr}, 1, 4, out));
        FluidSnapshot duplicate = huge;
        duplicate.cells.push_back(duplicate.cells.front());
        QVERIFY(!combineFluidForPreview({&duplicate}, 1, 4, out));
        QCOMPARE(out.width, 7);
        FluidSnapshot other = huge;
        other.width = 5;
        QVERIFY(!combineFluidForPreview({&huge, &other}, 1, 4, out));
        QCOMPARE(out.width, 7);
    }
    void fluidDabUsesFrozenWetnessPressureAndSelection()
    {
        FluidSettings settings;
        settings.wetness = 0.5;
        const auto boundary = FluidBoundary::masked(8, 1, 2, 0, 1, 1, {255});
        FluidProfiledSurface surface(8, 1, 1, FluidMaterial::Watercolour, settings, boundary);
        settings.wetness = 1.0;
        QVERIFY(surface.depositColourDab(2.5, 0.5, 0.5, 1.0, 1.0, 0.5, 2.0, 1.0, 0.0, 0.0));
        FluidCell cell;
        QVERIFY(surface.read(2, 0, cell));
        QCOMPARE(cell.water, 0.25);
        QCOMPARE(cell.pigment, 0.5);
        QVERIFY(surface.depositColourDab(1.5, 0.5, 0.5, 1.0, 1.0, 1.0, 2.0, 1.0, 0.0, 0.0));
        QVERIFY(surface.read(1, 0, cell));
        QCOMPARE(cell.water, 0.0);
        QCOMPARE(cell.pigment, 0.0);
        QVERIFY(!surface.depositColourDab(2.5, 0.5, 0.5, -1.0, 1.0, 1.0, 2.0, 1.0, 0.0, 0.0));
        QVERIFY(surface.read(2, 0, cell));
        QCOMPARE(cell.water, 0.25);
        QCOMPARE(cell.pigment, 0.5);
    }

    void fluidDabWithZeroWetnessStillDepositsPigment()
    {
        FluidSettings settings;
        settings.wetness = 0.0;
        settings.spread = 0.0;
        FluidProfiledSurface surface(8, 1, 1, FluidMaterial::Liquid, settings);
        QVERIFY(surface.depositColourDab(3.5, 0.5, 0.5, 1.0, 1.0, 1.0, 2.0, 0.0, 0.0, 1.0));
        FluidCell cell;
        QVERIFY(surface.read(3, 0, cell));
        QCOMPARE(cell.water, 0.0);
        QCOMPARE(cell.pigment, 1.0);
        QVERIFY(surface.advance(1));
        QVERIFY(surface.read(3, 0, cell));
        QVERIFY(cell.depositedPigment > 0.0);
    }
    void fluidPreviewShowsPigmentAndRejectsMalformedState()
    {
        FluidSurface surface(8, 8, 1);
        QVERIFY(surface.depositColour(1, 2, 1.0, 0.0, 1.0, 0, 0, 0));
        QVERIFY(surface.depositColour(2, 2, 1.0, 1.0, 1.0, 1, 0, 0));
        QVERIFY(surface.depositColour(3, 2, 1.0, 1.0, 1.0, 1, 0, 0));
        QVERIFY(surface.depositColour(3, 2, 1.0, 1.0, 1.0, 0, 0, 1));
        FluidSnapshot snapshot;
        QVERIFY(surface.snapshot(snapshot));
        QImage image;
        QVERIFY(renderFluidPreview(snapshot, 1, QRect(1, 1, 4, 4), image));
        QCOMPARE(image.pixelColor(0, 1).alpha(), 0);
        const QColor red = image.pixelColor(1, 1);
        QCOMPARE(red.red(), 255);
        QCOMPARE(red.green(), 0);
        QVERIFY(red.alpha() > 150 && red.alpha() < 170);
        const QColor mixed = image.pixelColor(2, 1);
        QVERIFY(qAbs(mixed.red() - mixed.blue()) <= 1);
        QVERIFY(mixed.red() > 180 && mixed.alpha() > red.alpha());
        const QImage before = image;
        QVERIFY(!renderFluidPreview(snapshot, 1, QRect(-1, 0, 4, 4), image));
        QCOMPARE(image, before);
        snapshot.cells.push_back(snapshot.cells.front());
        QVERIFY(!renderFluidPreview(snapshot, 1, QRect(1, 1, 4, 4), image));
        QCOMPARE(image, before);
    }

    void fluidPreviewKeepsColourAfterDryingAndRejectsOverflow()
    {
        FluidSurface surface(4, 4, 1);
        QVERIFY(surface.depositColour(1, 1, 1.0, 1.0, 1.0, 0.2, 0.4, 0.8));
        FluidSnapshot wet, dry;
        QVERIFY(surface.snapshot(wet));
        QVERIFY(surface.dryNow());
        QVERIFY(surface.snapshot(dry));
        QImage before, after;
        QVERIFY(renderFluidPreview(wet, 1, QRect(0, 0, 4, 4), before));
        QVERIFY(renderFluidPreview(dry, 1, QRect(0, 0, 4, 4), after));
        QCOMPARE(after, before);
        FluidSnapshot overflow;
        overflow.width = overflow.height = 4;
        FluidCell huge;
        huge.pigment = huge.depositedPigment = std::numeric_limits<double>::max();
        overflow.cells.push_back({1, 1, huge});
        QVERIFY(!renderFluidPreview(overflow, 1, QRect(0, 0, 4, 4), after));
        QCOMPARE(after, before);
        FluidSnapshot large;
        large.width = large.height = 8192;
        QVERIFY(!renderFluidPreview(large, 1, QRect(0, 0, 4097, 4096), after));
        QCOMPARE(after, before);
    }
    void timedSurfaceCommitsClockOnlyWhenSimulationSucceeds()
    {
        FluidSettings settings;
        settings.spread = 0.8;
        FluidTimedSurface surface(256, 1, 1, FluidMaterial::Watercolour, settings);
        QVERIFY(surface.depositColour(127, 0, 1.0, 0.5, 1.0, 1.0, 0.0, 0.0));
        QVERIFY(surface.addElapsedNanoseconds(1000000000));
        FluidTimedSnapshot before, after;
        QVERIFY(surface.snapshot(before));
        QVERIFY(!surface.advancePending(1)); // would exceed the one-tile budget
        QVERIFY(surface.snapshot(after));
        QCOMPARE(after.clock.pendingScaledUnits, before.clock.pendingScaledUnits);
        QCOMPARE(after.profile.elapsedTicks, before.profile.elapsedTicks);
        QCOMPARE(after.profile.state.cells.size(), before.profile.state.cells.size());
        QCOMPARE(after.profile.state.cells[0].value.water, before.profile.state.cells[0].value.water);
    }

    void timedSurfaceRestoresClockAndSelection()
    {
        FluidSettings settings;
        settings.spread = 0.3;
        const auto boundary = FluidBoundary::masked(8, 1, 2, 0, 3, 1, {255, 255, 255});
        FluidTimedSurface source(8, 1, 1, FluidMaterial::Liquid, settings, boundary);
        QVERIFY(source.depositColour(3, 0, 1.0, 0.5, 1.0, 0.0, 0.0, 1.0));
        QVERIFY(source.addElapsedNanoseconds(1000000000));
        QVERIFY(source.advancePending(10));
        source.setPaused(true);
        FluidTimedSnapshot saved;
        QVERIFY(source.snapshot(saved));
        QCOMPARE(saved.profile.elapsedTicks, std::uint64_t(10));
        QVERIFY(saved.clock.paused);
        QByteArray encoded;
        QVERIFY(encodeFluidTimedSnapshot(saved, 1, encoded));
        FluidTimedSnapshot decoded;
        QVERIFY(decodeFluidTimedSnapshot(encoded, 1, decoded));
        QCOMPARE(decoded.clock.pendingScaledUnits, saved.clock.pendingScaledUnits);
        QVERIFY(decoded.clock.paused);
        QByteArray corrupt = encoded;
        corrupt[10] = char(corrupt[10] ^ 1);
        QVERIFY(!decodeFluidTimedSnapshot(corrupt, 1, decoded));
        QCOMPARE(decoded.clock.pendingScaledUnits, saved.clock.pendingScaledUnits);
        FluidTimedSurface restored(8, 1, 1, FluidMaterial::Liquid, settings, boundary);
        QVERIFY(restored.restore(decoded));
        FluidTimedSnapshot actual;
        QVERIFY(restored.snapshot(actual));
        QCOMPARE(actual.clock.pendingScaledUnits, saved.clock.pendingScaledUnits);
        QCOMPARE(actual.profile.elapsedTicks, saved.profile.elapsedTicks);
        QVERIFY(actual.clock.paused);
        auto invalid = saved;
        invalid.clock.pendingScaledUnits = FluidClock::maxPendingUnits + 1;
        QVERIFY(!restored.restore(invalid));
        QVERIFY(restored.snapshot(actual));
        QCOMPARE(actual.clock.pendingScaledUnits, saved.clock.pendingScaledUnits);
        QCOMPARE(actual.profile.elapsedTicks, saved.profile.elapsedTicks);
    }
    void clockKeepsExactTicksAndPreservesFailedWork()
    {
        FluidClock whole, chunks;
        QVERIFY(whole.addElapsedNanoseconds(1000000000));
        for (int i = 0; i < 100; ++i) QVERIFY(chunks.addElapsedNanoseconds(10000000));
        QCOMPARE(whole.pendingScaledUnits(), chunks.pendingScaledUnits());
        QCOMPARE(whole.availableTicks(), 120);
        QVERIFY(!whole.commitTicks(121));
        QCOMPARE(whole.availableTicks(), 120);
        QVERIFY(whole.commitTicks(120));
        QCOMPARE(whole.availableTicks(), 0);
        QVERIFY(whole.addElapsedNanoseconds(1));
        QCOMPARE(whole.availableTicks(), 0);
    }

    void clockFreezeBackpressureAndRestoreAreSafe()
    {
        FluidClock clock;
        clock.setPaused(true);
        QVERIFY(clock.addElapsedNanoseconds(2000000000));
        QCOMPARE(clock.availableTicks(), 0);
        clock.setPaused(false);
        QVERIFY(clock.addElapsedNanoseconds(10000000000LL));
        QCOMPARE(clock.availableTicks(), 120);
        clock.setPaused(true);
        QCOMPARE(clock.availableTicks(), 0);
        QVERIFY(!clock.commitTicks(1));
        clock.setPaused(false);
        const auto saved = clock.snapshot();
        QVERIFY(!clock.addElapsedNanoseconds(1));
        QVERIFY(!clock.addElapsedNanoseconds(-1));
        QCOMPARE(clock.pendingScaledUnits(), saved.pendingScaledUnits);
        QVERIFY(clock.commitTicks(120));
        FluidClock other;
        QVERIFY(other.restore(saved));
        QCOMPARE(other.pendingScaledUnits(), saved.pendingScaledUnits);
        auto bad = saved;
        ++bad.pendingScaledUnits;
        QVERIFY(!other.restore(bad));
        QCOMPARE(other.pendingScaledUnits(), saved.pendingScaledUnits);
    }
    void profileKeepsFrozenSelectionThroughSnapshotAndCheckpoint()
    {
        FluidSettings settings;
        settings.spread = 0.8;
        const FluidBoundary boundary = FluidBoundary::masked(8, 1, 2, 0, 2, 1, {128, 255});
        FluidProfiledSurface surface(8, 1, 1, FluidMaterial::Watercolour, settings, boundary);
        QVERIFY(surface.isValid());
        QVERIFY(surface.depositColour(2, 0, 1.0, 1.0, 1.0, 1.0, 0.0, 0.0));
        QVERIFY(surface.depositColour(1, 0, 1.0, 1.0, 1.0, 1.0, 0.0, 0.0));
        FluidCell cell;
        QVERIFY(surface.read(2, 0, cell));
        QVERIFY(qAbs(cell.water - 128.0 / 255.0) < 1e-12);
        QVERIFY(surface.read(1, 0, cell));
        QCOMPARE(cell.water, 0.0);
        FluidProfileSnapshot before, after, decoded;
        QVERIFY(surface.snapshot(before));
        QVERIFY(surface.advance(10));
        QVERIFY(surface.snapshot(after));
        QVERIFY(surface.read(4, 0, cell));
        QCOMPARE(cell.water, 0.0);
        QByteArray bytes;
        QVERIFY(encodeFluidProfileSnapshot(after, 1, bytes));
        QVERIFY(decodeFluidProfileSnapshot(bytes, 1, decoded));
        FluidProfiledSurface restored(8, 1, 1, decoded.profile.material, decoded.profile.settings, decoded.boundary);
        QVERIFY(restored.restore(decoded));
        QVERIFY(restored.advance(5));
        QVERIFY(restored.read(4, 0, cell));
        QCOMPARE(cell.water, 0.0);
        FluidProfileCheckpoint history;
        QVERIFY(history.reset(before, after, 1));
        QVERIFY(history.undo(surface));
        QVERIFY(history.redo(surface));
        FluidProfiledSurface unrestricted(8, 1, 1, FluidMaterial::Watercolour, settings);
        QVERIFY(!unrestricted.restore(decoded));
    }

    void profileCodecRejectsMalformedMaskAndReadsEarlierPayload()
    {
        FluidSettings settings;
        const auto mask = FluidBoundary::masked(8, 1, 2, 0, 2, 1, {255, 128});
        FluidProfiledSurface masked(8, 1, 1, FluidMaterial::Watercolour, settings, mask);
        QVERIFY(masked.depositColour(2, 0, 1, 1, 1, 1, 0, 0));
        FluidProfileSnapshot snapshot;
        QVERIFY(masked.snapshot(snapshot));
        QByteArray bytes;
        QVERIFY(encodeFluidProfileSnapshot(snapshot, 1, bytes));
        QByteArray corrupt = bytes.left(bytes.size() - 32);
        const qsizetype maskStart = corrupt.size() - 22; // flag, rectangle and two coverage bytes
        corrupt[maskStart + 4] = char(-1); // negative x, with a valid checksum
        corrupt.append(QCryptographicHash::hash(corrupt, QCryptographicHash::Sha256));
        FluidProfileSnapshot out;
        out.elapsedTicks = 77;
        QVERIFY(!decodeFluidProfileSnapshot(corrupt, 1, out));
        QCOMPARE(out.elapsedTicks, std::uint64_t(77));
        FluidProfileSnapshot leaking = snapshot;
        leaking.state.cells.push_back({7, 0, FluidCell{1.0, 1.0}});
        QByteArray untouched("keep");
        QVERIFY(!encodeFluidProfileSnapshot(leaking, 1, untouched));
        QCOMPARE(untouched, QByteArray("keep"));

        FluidProfiledSurface oldSource(8, 1, 1, FluidMaterial::Watercolour, settings);
        QVERIFY(oldSource.depositColour(3, 0, 1, 1, 1, 0, 0, 1));
        QVERIFY(oldSource.snapshot(snapshot));
        QVERIFY(encodeFluidProfileSnapshot(snapshot, 1, bytes));
        QByteArray old = bytes.left(bytes.size() - 32 - 4); // v3's unrestricted-boundary flag
        old[7] = char(2); // big-endian profile version 2
        old.append(QCryptographicHash::hash(old, QCryptographicHash::Sha256));
        QVERIFY(decodeFluidProfileSnapshot(old, 1, out));
        QVERIFY(!out.boundary.has_value());
        QCOMPARE(out.state.cells.size(), std::size_t(1));
    }
    void frozenBoundaryContainsDepositsAndSpreading()
    {
        const FluidBoundary boundary = FluidBoundary::masked(8, 1, 2, 0, 2, 1, {255, 255});
        QVERIFY(boundary.isValidFor(8, 1));
        FluidSurface surface(8, 1, 1);
        QVERIFY(surface.depositColourDab(2.5, 0.5, 1.5, 1.0, 0.5, 1.0, 2.0, 1.0, 0.0, 0.0, &boundary));
        const double water = surface.totalWater();
        QVERIFY(water > 0.0);
        QVERIFY(surface.advance(10, 0.8, 0.0, &boundary));
        FluidCell left, right;
        QVERIFY(surface.read(1, 0, left));
        QVERIFY(surface.read(4, 0, right));
        QCOMPARE(left.water, 0.0);
        QCOMPARE(right.water, 0.0);
        QVERIFY(qAbs(surface.totalWater() - water) < 1e-12);
    }

    void malformedBoundaryDoesNotMutateSurface()
    {
        const FluidBoundary bad = FluidBoundary::masked(8, 1, 2, 0, 2, 1, {255});
        FluidSurface surface(8, 1, 1);
        QVERIFY(!bad.isValidFor(8, 1));
        QVERIFY(!surface.depositColourDab(2.5, 0.5, 1.5, 1.0, 0.5, 1.0, 2.0, 1.0, 0.0, 0.0, &bad));
        QCOMPARE(surface.tileCount(), std::size_t(0));
        QVERIFY(!surface.advance(1, 0.8, 0.0, &bad));
    }

    void boundaryCoverageAndDryingAreLimitedToSelection()
    {
        const FluidBoundary boundary = FluidBoundary::masked(4, 1, 1, 0, 2, 1, {128, 255});
        FluidSurface surface(4, 1, 1);
        QVERIFY(surface.depositColourDab(1.5, 0.5, 0.5, 1.0, 1.0, 1.0, 2.0, 1.0, 0.0, 0.0, &boundary));
        FluidCell partial;
        QVERIFY(surface.read(1, 0, partial));
        QVERIFY(qAbs(partial.water - 128.0 / 255.0) < 1e-12);
        QVERIFY(surface.deposit(0, 0, 1.0, 1.0, 1.0));
        QVERIFY(surface.advance(1, 0.0, 0.5, &boundary));
        FluidCell inside, outside;
        QVERIFY(surface.read(1, 0, inside));
        QVERIFY(surface.read(0, 0, outside));
        QVERIFY(qAbs(inside.water - partial.water * 0.5) < 1e-12);
        QCOMPARE(outside.water, 1.0);
        QCOMPARE(outside.pigment, 1.0);
        QCOMPARE(outside.depositedPigment, 0.0);
    }

    void dryingAlsoDepositsPigmentWithNoWater()
    {
        FluidSurface surface(8, 8, 1);
        QVERIFY(surface.depositColour(2, 3, 0.0, 1.0, 1.0, 1.0, 0.0, 0.0));
        QVERIFY(surface.dryFraction(0.5));
        FluidCell cell;
        QVERIFY(surface.read(2, 3, cell));
        QCOMPARE(cell.pigment, 0.5);
        QCOMPARE(cell.depositedPigment, 0.5);
        QCOMPARE(cell.red, 0.5);
        QCOMPARE(cell.depositedRed, 0.5);
    }

    void profiledStepsMatchAcrossChunksAndFailureIsAtomic()
    {
        FluidSettings settings;
        settings.spread = 0.5;
        FluidProfiledSurface whole(16, 1, 1, FluidMaterial::Watercolour, settings);
        FluidProfiledSurface pieces(16, 1, 1, FluidMaterial::Watercolour, settings);
        QVERIFY(whole.depositColour(4, 0, 1.0, 0.5, 1.0, 0.2, 0.4, 0.6));
        QVERIFY(pieces.depositColour(4, 0, 1.0, 0.5, 1.0, 0.2, 0.4, 0.6));
        QVERIFY(whole.advance(4));
        QVERIFY(pieces.advance(2));
        QVERIFY(pieces.advance(2));
        FluidProfileSnapshot a, b;
        QVERIFY(whole.snapshot(a));
        QVERIFY(pieces.snapshot(b));
        QByteArray left, right;
        QVERIFY(encodeFluidProfileSnapshot(a, 1, left));
        QVERIFY(encodeFluidProfileSnapshot(b, 1, right));
        QCOMPARE(left, right);

        FluidProfiledSurface limited(256, 1, 1, FluidMaterial::Watercolour, settings);
        QVERIFY(limited.depositColour(127, 0, 1.0, 0.5, 1.0, 0.2, 0.4, 0.6));
        QVERIFY(limited.snapshot(a));
        QVERIFY(!limited.advance(1));
        QVERIFY(limited.snapshot(b));
        QVERIFY(encodeFluidProfileSnapshot(a, 1, left));
        QVERIFY(encodeFluidProfileSnapshot(b, 1, right));
        QCOMPARE(left, right);
    }

    void profiledCheckpointRestoresDryingAndClock()
    {
        FluidSettings settings;
        settings.spread = 0.0;
        FluidProfiledSurface surface(8, 8, 1, FluidMaterial::Watercolour, settings);
        QVERIFY(surface.depositColour(2, 2, 1.0, 1.0, 1.0, 1.0, 0.0, 0.0));
        QVERIFY(surface.advance(2));
        FluidProfileSnapshot before, after, actual;
        QVERIFY(surface.snapshot(before));
        QVERIFY(surface.dryNow());
        QVERIFY(surface.snapshot(after));
        FluidProfileCheckpoint checkpoint;
        QVERIFY(checkpoint.reset(before, after, 1));
        QVERIFY(checkpoint.undo(surface));
        QVERIFY(surface.snapshot(actual));
        QByteArray expectedBytes, actualBytes;
        QVERIFY(encodeFluidProfileSnapshot(before, 1, expectedBytes));
        QVERIFY(encodeFluidProfileSnapshot(actual, 1, actualBytes));
        QCOMPARE(actualBytes, expectedBytes);
        QCOMPARE(actual.elapsedTicks, std::uint64_t(2));
        QVERIFY(checkpoint.redo(surface));
        QVERIFY(surface.snapshot(actual));
        QVERIFY(encodeFluidProfileSnapshot(after, 1, expectedBytes));
        QVERIFY(encodeFluidProfileSnapshot(actual, 1, actualBytes));
        QCOMPARE(actualBytes, expectedBytes);
    }

    void profileSnapshotRestoresSettingsAndWetState()
    {
        FluidSettings settings;
        settings.spread = 0.25;
        settings.dryingSeconds = 3.0;
        FluidProfiledSurface source(8, 8, 1, FluidMaterial::Liquid, settings);
        QVERIFY(source.depositColour(2, 2, 1.0, 0.5, 1.0, 0.0, 0.0, 1.0));
        QVERIFY(source.advance(2));
        FluidProfileSnapshot saved;
        QVERIFY(source.snapshot(saved));
        QCOMPARE(saved.elapsedTicks, std::uint64_t(2));
        QByteArray bytes;
        QVERIFY(encodeFluidProfileSnapshot(saved, 1, bytes));
        FluidProfileSnapshot decoded;
        QVERIFY(decodeFluidProfileSnapshot(bytes, 1, decoded));
        QCOMPARE(decoded.profile.material, FluidMaterial::Liquid);
        QCOMPARE(decoded.profile.settings.spread, 0.25);
        QCOMPARE(decoded.profile.settings.dryingSeconds, 3.0);
        QCOMPARE(decoded.elapsedTicks, std::uint64_t(2));
        FluidProfiledSurface restored(8, 8, 1, decoded.profile.material, decoded.profile.settings);
        QVERIFY(restored.restore(decoded));
        FluidCell a, b;
        QVERIFY(source.read(2, 2, a));
        QVERIFY(restored.read(2, 2, b));
        QCOMPARE(a.water, b.water);
        QCOMPARE(a.blue, b.blue);
        QVERIFY(restored.advance(1));
        FluidProfileSnapshot advanced;
        QVERIFY(restored.snapshot(advanced));
        QCOMPARE(advanced.elapsedTicks, std::uint64_t(3));
        QVERIFY(restored.restore(saved));
        decoded.profile.settings.spread = 0.75;
        QVERIFY(!restored.restore(decoded));
        QVERIFY(restored.read(2, 2, b));
        QCOMPARE(a.water, b.water);
    }

    void profileKeepsOldSettingsAndDriesOnFixedSteps()
    {
        FluidSettings settings;
        settings.spread = 0.0;
        settings.dryingSeconds = 0.5;
        FluidProfiledSurface surface(8, 8, 1, FluidMaterial::Watercolour, settings);
        QVERIFY(surface.isValid());
        settings.dryingSeconds = 60.0; // Changing the caller's current brush must not change old wet paint.
        QVERIFY(surface.depositColour(2, 2, 1.0, 1.0, 1.0, 1.0, 0.0, 0.0));
        QVERIFY(surface.advance(60));
        FluidCell cell;
        QVERIFY(surface.read(2, 2, cell));
        QVERIFY(qAbs(cell.water - 0.01) < 1e-10);
        QVERIFY(qAbs(cell.pigment - 0.01) < 1e-10);
        QVERIFY(qAbs(cell.depositedPigment - 0.99) < 1e-10);
        QCOMPARE(surface.profile().settings.dryingSeconds, 0.5);
    }

    void invalidProfileCannotMutateSurface()
    {
        FluidSettings settings;
        settings.dryingSeconds = std::numeric_limits<double>::quiet_NaN();
        FluidProfiledSurface surface(8, 8, 1, FluidMaterial::Liquid, settings);
        QVERIFY(!surface.isValid());
        QVERIFY(!surface.depositColour(2, 2, 1.0, 1.0, 1.0, 1.0, 0.0, 0.0));
        QVERIFY(!surface.advance(1));
    }

    void failedStepDoesNotPublishPartialColourTransfer()
    {
        FluidSurface surface(2, 1, 1);
        QVERIFY(surface.depositColour(0, 0, 1.0, 10.0, 1.0, 0.1, 0.0, 0.0));
        QVERIFY(surface.depositColour(1, 0, 1.0, 1e16, 1.0, 1.0, 0.0, 0.0));
        FluidSnapshot before, after;
        QVERIFY(surface.snapshot(before));
        QVERIFY(!surface.advance(1, 1.0));
        QVERIFY(surface.snapshot(after));
        QByteArray a, b;
        QVERIFY(encodeFluidSnapshot(before, 1, a));
        QVERIFY(encodeFluidSnapshot(after, 1, b));
        QCOMPARE(a, b);
    }

    void fractionalDryingConservesPigmentAndRejectsInvalidRate()
    {
        FluidSurface surface(8, 8, 1);
        QVERIFY(surface.depositColour(2, 3, 1.0, 1.0, 1.0, 1.0, 0.5, 0.0));
        QVERIFY(surface.dryFraction(0.25));
        FluidCell cell;
        QVERIFY(surface.read(2, 3, cell));
        QCOMPARE(cell.water, 0.75);
        QCOMPARE(cell.pigment, 0.75);
        QCOMPARE(cell.depositedPigment, 0.25);
        QCOMPARE(cell.red, 0.75);
        QCOMPARE(cell.depositedRed, 0.25);
        QCOMPARE(cell.green, 0.375);
        QCOMPARE(cell.depositedGreen, 0.125);
        QCOMPARE(surface.totalPigment(), 1.0);
        QVERIFY(!surface.dryFraction(1.01));
        QVERIFY(!surface.dryFraction(std::numeric_limits<double>::quiet_NaN()));
        QVERIFY(surface.read(2, 3, cell));
        QCOMPARE(cell.water, 0.75);
        QCOMPARE(surface.totalPigment(), 1.0);
    }

    void colourDepositRejectsUnrepresentableChangeAtomically()
    {
        auto tile = std::make_unique<FluidTile>();
        FluidCell initial;
        initial.pigment = 1e16;
        initial.red = 1e16;
        QVERIFY(tile->set(0, 0, initial));
        QVERIFY(!tile->depositColour(0, 0, 1.0, 10.0, 1.0, 0.0, 0.0));
        FluidCell actual;
        QVERIFY(tile->read(0, 0, actual));
        QCOMPARE(actual.water, 0.0);
        QCOMPARE(actual.pigment, initial.pigment);
        QCOMPARE(actual.red, initial.red);
    }

    void colourTransferRejectsUnrepresentableChangeAtomically()
    {
        auto source = std::make_unique<FluidTile>();
        auto target = std::make_unique<FluidTile>();
        QVERIFY(source->depositColour(0, 0, 1.0, 10.0, 1.0, 0.0, 0.0));
        FluidCell initial;
        initial.pigment = 1e16;
        initial.red = 1e16;
        QVERIFY(target->set(0, 0, initial));
        QVERIFY(!FluidTile::transferExact(*source, 0, 0, *target, 0, 0, 1.0, 10.0, 1.0, 0.0, 0.0));
        FluidCell actual;
        QVERIFY(source->read(0, 0, actual));
        QCOMPARE(actual.water, 1.0);
        QCOMPARE(actual.pigment, 10.0);
        QCOMPARE(actual.red, 1.0);
    }

    void dryingRejectsUnrepresentableColourWithoutChangingTile()
    {
        auto tile = std::make_unique<FluidTile>();
        FluidCell initial;
        initial.water = 1.0;
        initial.pigment = 10.0;
        initial.depositedPigment = 1e16;
        initial.red = 1.0;
        initial.depositedRed = 1e16;
        QVERIFY(tile->set(0, 0, initial));
        QVERIFY(!tile->dryNow());
        FluidCell actual;
        QVERIFY(tile->read(0, 0, actual));
        QCOMPARE(actual.water, initial.water);
        QCOMPARE(actual.pigment, initial.pigment);
        QCOMPARE(actual.red, initial.red);
        QCOMPARE(actual.depositedRed, initial.depositedRed);
    }

    void colouredPaintSurvivesSustainedSpreading()
    {
        FluidSurface surface(32, 32, 1);
        QVERIFY(surface.depositColourDab(14.5, 16.5, 3.0, 1.0, 0.5, 1.0, 2.0, 1.0, 0.0, 0.0));
        QVERIFY(surface.depositColourDab(18.5, 16.5, 3.0, 1.0, 0.5, 1.0, 2.0, 0.0, 0.0, 1.0));
        const double water = surface.totalWater();
        const double pigment = surface.totalPigment();
        for (int i = 0; i < 10; ++i)
            QVERIFY(surface.advance(120, 0.35));
        QVERIFY(qAbs(surface.totalWater() - water) < 1e-8);
        QVERIFY(qAbs(surface.totalPigment() - pigment) < 1e-8);
    }

    void colouredDabsAccumulatePigmentMass()
    {
        FluidSurface surface(16, 16, 1);
        QVERIFY(surface.depositColourDab(8.5, 8.5, 2.0, 1.0, 1.0, 1.0, 2.0, 1.0, 0.0, 0.0));
        QVERIFY(surface.depositColourDab(8.5, 8.5, 2.0, 1.0, 1.0, 1.0, 2.0, 0.0, 0.0, 1.0));
        FluidCell centre;
        QVERIFY(surface.read(8, 8, centre));
        QCOMPARE(centre.water, 2.0);
        QCOMPARE(centre.pigment, 2.0);
        QCOMPARE(centre.red, 1.0);
        QCOMPARE(centre.blue, 1.0);
        QVERIFY(!surface.depositColourDab(8.5, 8.5, 2.0, 1.0, 1.0, 1.0, 2.0, -0.1, 0.0, 0.0));
        QVERIFY(surface.read(8, 8, centre));
        QCOMPARE(centre.pigment, 2.0);
    }

    void colourTravelsWithPigmentAndSurvivesDryAndSnapshot()
    {
        FluidSurface surface(2, 1, 1);
        QVERIFY(surface.depositColour(0, 0, 1.0, 1.0, 1.0, 1.0, 0.0, 0.0));
        QVERIFY(surface.depositColour(1, 0, 1.0, 1.0, 1.0, 0.0, 0.0, 1.0));
        QVERIFY(surface.advance(1, 1.0));
        FluidCell left, right;
        QVERIFY(surface.read(0, 0, left));
        QVERIFY(surface.read(1, 0, right));
        QCOMPARE(left.red, 0.75);
        QCOMPARE(left.blue, 0.25);
        QCOMPARE(right.red, 0.25);
        QCOMPARE(right.blue, 0.75);
        QVERIFY(surface.dryNow());
        QVERIFY(surface.read(0, 0, left));
        QCOMPARE(left.depositedRed, 0.75);
        QCOMPARE(left.depositedBlue, 0.25);
        FluidSnapshot original, decoded;
        QVERIFY(surface.snapshot(original));
        QByteArray bytes;
        QVERIFY(encodeFluidSnapshot(original, 1, bytes));
        QVERIFY(decodeFluidSnapshot(bytes, 1, decoded));
        FluidSurface restored(2, 1, 1);
        QVERIFY(restored.restore(decoded));
        QVERIFY(restored.read(0, 0, left));
        QCOMPARE(left.depositedRed, 0.75);
        QCOMPARE(left.depositedBlue, 0.25);
    }

    void invalidColourLeavesSurfaceUnchanged()
    {
        FluidSurface surface(2, 1, 1);
        QVERIFY(!surface.depositColour(0, 0, 1.0, 1.0, 1.0, 1.1, 0.0, 0.0));
        QVERIFY(!surface.depositColour(0, 0, 1.0, 1.0, 1.0, 0.0, std::numeric_limits<double>::quiet_NaN(), 0.0));
        QCOMPARE(surface.tileCount(), std::size_t(0));
    }

    void surfaceSustains120FixedSteps()
    {
        FluidSurface surface(32, 32, 1);
        QVERIFY(surface.depositDab(16.5, 16.5, 3.0, 1.0, 0.5, 1.0, 1.0));
        const double water = surface.totalWater();
        const double pigment = surface.totalPigment();
        for (int i = 0; i < 10; ++i)
            QVERIFY(surface.advance(120, 0.35));
        QVERIFY(qAbs(surface.totalWater() - water) < 1e-9);
        QVERIFY(qAbs(surface.totalPigment() - pigment) < 1e-9);
    }

    void dabSaturatesWithoutOverfillingAndHonoursPressure()
    {
        FluidSurface surface(16, 16, 1);
        QVERIFY(surface.depositDab(8.5, 8.5, 2.0, 1.0, 0.5, 0.0, 1.0));
        QCOMPARE(surface.tileCount(), std::size_t(0));
        QVERIFY(surface.depositDab(8.5, 8.5, 2.0, 1.0, 0.5, 1.0, 1.0));
        FluidCell centre;
        QVERIFY(surface.read(8, 8, centre));
        QCOMPARE(centre.water, 1.0);
        QCOMPARE(centre.pigment, 0.5);
        QVERIFY(surface.depositDab(8.5, 8.5, 2.0, 1.0, 0.5, 1.0, 1.0));
        QVERIFY(surface.read(8, 8, centre));
        QCOMPARE(centre.water, 1.0);
        QCOMPARE(centre.pigment, 0.5);
    }

    void dabBudgetFailureIsAtomic()
    {
        FluidSurface surface(256, 4, 1);
        QVERIFY(!surface.depositDab(127.5, 1.5, 2.0, 1.0, 0.5, 1.0, 1.0));
        QCOMPARE(surface.tileCount(), std::size_t(0));
        QCOMPARE(surface.totalWater(), 0.0);
        QVERIFY(!surface.depositDab(1.5, 1.5, std::numeric_limits<double>::infinity(), 1.0, 0.5, 1.0, 1.0));
        QCOMPARE(surface.tileCount(), std::size_t(0));
    }

    void wetCheckpointRestoresExactBeforeAndAfter()
    {
        FluidSurface surface(16, 1, 1);
        QVERIFY(surface.deposit(4, 0, 1.0, 0.5, 1.0));
        QVERIFY(surface.advance(1, 0.5));
        FluidSnapshot before;
        QVERIFY(surface.snapshot(before));
        QVERIFY(surface.deposit(4, 0, 0.5, 0.25, 1.0));
        QVERIFY(surface.advance(1, 0.5));
        FluidSnapshot after;
        QVERIFY(surface.snapshot(after));
        FluidCheckpoint checkpoint;
        QVERIFY(checkpoint.reset(before, after, 1));
        QVERIFY(checkpoint.undo(surface));
        FluidSnapshot actual;
        QVERIFY(surface.snapshot(actual));
        QByteArray a, b;
        QVERIFY(encodeFluidSnapshot(before, 1, a));
        QVERIFY(encodeFluidSnapshot(actual, 1, b));
        QCOMPARE(a, b);
        QVERIFY(checkpoint.redo(surface));
        QVERIFY(surface.snapshot(actual));
        QVERIFY(encodeFluidSnapshot(after, 1, a));
        QVERIFY(encodeFluidSnapshot(actual, 1, b));
        QCOMPARE(a, b);
    }

    void wetCheckpointRejectsInvalidSnapshotWithoutReplacingExistingCheckpoint()
    {
        FluidSurface surface(16, 1, 1);
        QVERIFY(surface.deposit(4, 0, 1.0, 0.5, 1.0));
        FluidSnapshot before;
        QVERIFY(surface.snapshot(before));
        QVERIFY(surface.deposit(5, 0, 1.0, 0.5, 1.0));
        FluidSnapshot after;
        QVERIFY(surface.snapshot(after));
        FluidCheckpoint checkpoint;
        QVERIFY(checkpoint.reset(before, after, 1));
        after.cells.push_back(after.cells.front());
        QVERIFY(!checkpoint.reset(before, after, 1));
        QVERIFY(checkpoint.undo(surface));
        QCOMPARE(surface.totalWater(), 1.0);
        QVERIFY(checkpoint.redo(surface));
        QCOMPARE(surface.totalWater(), 2.0);
    }

    void snapshotCodecRejectsHostileRecordsWithoutChangingOutput()
    {
        auto payload = [](quint32 count, qint32 x, double water, bool duplicate) {
            QByteArray bytes;
            QDataStream stream(&bytes, QIODevice::WriteOnly);
            stream.setVersion(QDataStream::Qt_6_0);
            stream.setByteOrder(QDataStream::BigEndian);
            stream.setFloatingPointPrecision(QDataStream::DoublePrecision);
            stream << quint32(0x46504431) << quint32(3) << qint32(256) << qint32(1) << count;
            if (count <= 2) {
                stream << x << qint32(0) << water << 0.5 << 0.0 << 0.0 << 0.0 << 0.0 << 0.0 << 0.0 << 0.0;
                if (duplicate)
                    stream << x << qint32(0) << water << 0.5 << 0.0 << 0.0 << 0.0 << 0.0 << 0.0 << 0.0 << 0.0;
            }
            bytes.append(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256));
            return bytes;
        };
        FluidSnapshot output;
        output.width = 77;
        QVERIFY(!decodeFluidSnapshot(payload(0xffffffffu, 0, 1.0, false), 2, output));
        QCOMPARE(output.width, 77);
        QVERIFY(!decodeFluidSnapshot(payload(1, -1, 1.0, false), 2, output));
        QVERIFY(!decodeFluidSnapshot(payload(1, 0, std::numeric_limits<double>::quiet_NaN(), false), 2, output));
        QVERIFY(!decodeFluidSnapshot(payload(2, 0, 1.0, true), 2, output));
        QCOMPARE(output.width, 77);
    }

    void snapshotCodecRoundTripAndRejectsDamagedData()
    {
        FluidSurface surface(256, 1, 2);
        QVERIFY(surface.deposit(127, 0, 1.0, 0.5, 1.0));
        QVERIFY(surface.advance(1, 0.8));
        FluidSnapshot source;
        QVERIFY(surface.snapshot(source));
        QByteArray encoded;
        QVERIFY(encodeFluidSnapshot(source, 2, encoded));
        FluidSnapshot decoded;
        QVERIFY(decodeFluidSnapshot(encoded, 2, decoded));
        FluidSurface restored(256, 1, 2);
        QVERIFY(restored.restore(decoded));
        QCOMPARE(restored.totalWater(), surface.totalWater());
        QCOMPARE(restored.totalPigment(), surface.totalPigment());
        const int previousWidth = decoded.width;
        QVERIFY(!decodeFluidSnapshot(encoded.left(encoded.size() - 1), 2, decoded));
        QCOMPARE(decoded.width, previousWidth);
        QVERIFY(!decodeFluidSnapshot(encoded + QByteArray(1, 'x'), 2, decoded));
        QByteArray corrupted = encoded;
        corrupted[35] = char(corrupted.at(35) ^ 1); // A finite but altered water value.
        QVERIFY(!decodeFluidSnapshot(corrupted, 2, decoded));
        QCOMPARE(decoded.width, previousWidth);
        source.cells.push_back(source.cells.front());
        QVERIFY(!encodeFluidSnapshot(source, 2, encoded));
    }

    void dryNowPreservesPigmentAndSnapshot()
    {
        FluidSurface surface(16, 16, 1);
        QVERIFY(surface.deposit(3, 3, 1.0, 0.5, 1.0));
        QVERIFY(surface.dryNow());
        FluidCell dried;
        QVERIFY(surface.read(3, 3, dried));
        QCOMPARE(dried.water, 0.0);
        QCOMPARE(dried.pigment, 0.0);
        QCOMPARE(dried.depositedPigment, 0.5);
        QCOMPARE(surface.totalPigment(), 0.5);
        FluidSnapshot saved;
        QVERIFY(surface.snapshot(saved));
        QVERIFY(surface.deposit(3, 3, 1.0, 1.0, 1.0));
        QVERIFY(surface.restore(saved));
        QVERIFY(surface.advance(4, 0.8));
        FluidCell restored;
        QVERIFY(surface.read(3, 3, restored));
        QCOMPARE(restored.depositedPigment, 0.5);
        QCOMPARE(surface.totalWater(), 0.0);
        QCOMPARE(surface.totalPigment(), 0.5);
    }

    void fixedStepUsesOriginalConcentrations()
    {
        FluidSurface surface(2, 1, 1);
        QVERIFY(surface.deposit(0, 0, 1.0, 1.0, 1.0));
        QVERIFY(surface.deposit(1, 0, 1.0, 0.0, 1.0));
        QVERIFY(surface.advance(1, 1.0));
        FluidCell left, right;
        QVERIFY(surface.read(0, 0, left));
        QVERIFY(surface.read(1, 0, right));
        QCOMPARE(left.water, 1.0);
        QCOMPARE(right.water, 1.0);
        QCOMPARE(left.pigment, 0.75);
        QCOMPARE(right.pigment, 0.25);
    }

    void snapshotRestoreIsExactAndRejectsInvalidState()
    {
        FluidSurface surface(256, 1, 2);
        QVERIFY(surface.deposit(127, 0, 1.0, 0.5, 1.0));
        QVERIFY(surface.advance(1, 0.8));
        FluidSnapshot saved;
        QVERIFY(surface.snapshot(saved));
        const double water = surface.totalWater();
        const double pigment = surface.totalPigment();
        QVERIFY(surface.deposit(5, 0, 2.0, 1.0, 1.0));
        QVERIFY(surface.restore(saved));
        QCOMPARE(surface.totalWater(), water);
        QCOMPARE(surface.totalPigment(), pigment);
        QVERIFY(!saved.cells.empty());
        saved.cells.push_back(saved.cells.front());
        QVERIFY(!surface.restore(saved));
        QCOMPARE(surface.totalWater(), water);
        QCOMPARE(surface.totalPigment(), pigment);
    }

    void surfaceSpreadsAcrossTileSeamWithoutLosingMass()
    {
        FluidSurface surface(256, 1, 2);
        QVERIFY(surface.deposit(127, 0, 1.0, 0.5, 1.0));
        QVERIFY(surface.advance(1, 0.8));
        FluidCell source, neighbour;
        QVERIFY(surface.read(127, 0, source));
        QVERIFY(surface.read(128, 0, neighbour));
        QVERIFY(neighbour.water > 0.0);
        QVERIFY(qAbs(surface.totalWater() - 1.0) < 1e-12);
        QVERIFY(qAbs(surface.totalPigment() - 0.5) < 1e-12);
    }

    void surfaceRefusesTileAllocationWithoutChangingState()
    {
        FluidSurface surface(256, 1, 1);
        QVERIFY(surface.deposit(127, 0, 1.0, 0.5, 1.0));
        QVERIFY(!surface.advance(1, 0.8));
        QCOMPARE(surface.tileCount(), std::size_t(1));
        QCOMPARE(surface.totalWater(), 1.0);
        QCOMPARE(surface.totalPigment(), 0.5);
    }

    void surfaceStepsAreDeterministicAcrossChunks()
    {
        FluidSurface a(256, 1, 2), b(256, 1, 2);
        QVERIFY(a.deposit(127, 0, 1.0, 0.5, 1.0));
        QVERIFY(b.deposit(127, 0, 1.0, 0.5, 1.0));
        QVERIFY(a.advance(4, 0.5));
        QVERIFY(b.advance(2, 0.5));
        QVERIFY(b.advance(2, 0.5));
        for (int x = 120; x <= 135; ++x) {
            FluidCell left, right;
            QVERIFY(a.read(x, 0, left));
            QVERIFY(b.read(x, 0, right));
            QCOMPARE(left.water, right.water);
            QCOMPARE(left.pigment, right.pigment);
        }
    }

    void surfaceRejectsInvalidInputAndZeroPressureDoesNotAllocate()
    {
        FluidSurface surface(256, 1, 2);
        QVERIFY(surface.deposit(1, 0, 1.0, 1.0, 0.0));
        QCOMPARE(surface.tileCount(), std::size_t(0));
        QVERIFY(!surface.deposit(-1, 0, 1.0, 1.0, 1.0));
        QVERIFY(!surface.deposit(0, 0, -1.0, 1.0, 1.0));
        QVERIFY(!surface.advance(1, std::numeric_limits<double>::quiet_NaN()));
        QCOMPARE(surface.tileCount(), std::size_t(0));
    }

    void transferBetweenTilesConservesWaterAndPigment()
    {
        auto left = std::make_unique<FluidTile>();
        auto right = std::make_unique<FluidTile>();
        QVERIFY(left->deposit(127, 10, 2.0, 1.0));
        QVERIFY(FluidTile::transfer(*left, 127, 10, *right, 0, 10, 0.5));
        FluidCell a, b;
        QVERIFY(left->read(127, 10, a));
        QVERIFY(right->read(0, 10, b));
        QCOMPARE(a.water, 1.5);
        QCOMPARE(a.pigment, 0.75);
        QCOMPARE(b.water, 0.5);
        QCOMPARE(b.pigment, 0.25);
        QCOMPARE(a.water + b.water, 2.0);
        QCOMPARE(a.pigment + b.pigment, 1.0);
    }

    void transferFailureLeavesBothTilesUnchanged()
    {
        auto left = std::make_unique<FluidTile>();
        auto right = std::make_unique<FluidTile>();
        QVERIFY(left->deposit(127, 10, 2.0, 1.0));
        QVERIFY(right->deposit(0, 10, std::numeric_limits<double>::max(), 0.0));
        QVERIFY(!FluidTile::transfer(*left, 127, 10, *right, 0, 10, -1.0));
        QVERIFY(!FluidTile::transfer(*left, 127, 10, *right, -1, 10, 1.0));
        QVERIFY(!FluidTile::transfer(*left, 127, 10, *right, 0, 10, std::numeric_limits<double>::infinity()));
        QVERIFY(!FluidTile::transfer(*left, 127, 10, *right, 0, 10, 1.0)); // destination cannot represent addition
        FluidCell a, b;
        QVERIFY(left->read(127, 10, a));
        QVERIFY(right->read(0, 10, b));
        QCOMPARE(a.water, 2.0);
        QCOMPARE(a.pigment, 1.0);
        QCOMPARE(b.water, std::numeric_limits<double>::max());
        QCOMPARE(b.pigment, 0.0);
    }

    void transferCapsToAvailableAndIgnoresSelfTransfer()
    {
        auto tile = std::make_unique<FluidTile>();
        QVERIFY(tile->deposit(0, 0, 2.0, 1.0));
        QVERIFY(FluidTile::transfer(*tile, 0, 0, *tile, 0, 0, 1.0));
        QVERIFY(FluidTile::transfer(*tile, 0, 0, *tile, 1, 0, 100.0));
        FluidCell a, b;
        QVERIFY(tile->read(0, 0, a));
        QVERIFY(tile->read(1, 0, b));
        QCOMPARE(a.water, 0.0);
        QCOMPARE(a.pigment, 0.0);
        QCOMPARE(b.water, 2.0);
        QCOMPARE(b.pigment, 1.0);
    }

    void tileDepositIsBoundedAndAtomic()
    {
        FluidTile tile;
        QVERIFY(tile.deposit(127, 0, 1.0, 0.5));
        FluidCell cell;
        QVERIFY(tile.read(127, 0, cell));
        QCOMPARE(cell.water, 1.0);
        QCOMPARE(cell.pigment, 0.5);
        QVERIFY(!tile.deposit(128, 0, 1.0, 1.0));
        QVERIFY(!tile.deposit(127, 0, -1.0, 1.0));
        QVERIFY(!tile.deposit(127, 0, 1.0, std::numeric_limits<double>::infinity()));
        QVERIFY(tile.read(127, 0, cell));
        QCOMPARE(cell.water, 1.0);
        QCOMPARE(cell.pigment, 0.5);
    }

    void tileDepositRejectsOverflowWithoutMutation()
    {
        FluidTile tile;
        const double max = std::numeric_limits<double>::max();
        QVERIFY(tile.deposit(0, 0, max, 1.0));
        QVERIFY(!tile.deposit(0, 0, max, 2.0));
        FluidCell cell;
        QVERIFY(tile.read(0, 0, cell));
        QCOMPARE(cell.water, max);
        QCOMPARE(cell.pigment, 1.0);
    }

    void transferNeverExceedsAvailableMass()
    {
        std::array<double, 4> output{};
        QVERIFY(cappedFluidOutflows(10.0, {8.0, 8.0, 0.0, 0.0}, output));
        QCOMPARE(output[0], 5.0);
        QCOMPARE(output[1], 5.0);
        QCOMPARE(output[0] + output[1] + output[2] + output[3], 10.0);
        QVERIFY(cappedFluidOutflows(10.0, {2.0, 3.0, 0.0, 0.0}, output));
        QCOMPARE(output[0], 2.0);
        QCOMPARE(output[1], 3.0);
    }

    void transferRejectsInvalidMassAndClearsOutput()
    {
        std::array<double, 4> output{1.0, 1.0, 1.0, 1.0};
        QVERIFY(!cappedFluidOutflows(-1.0, {1.0, 0.0, 0.0, 0.0}, output));
        QCOMPARE(output[0], 0.0);
        QVERIFY(!cappedFluidOutflows(1.0, {std::numeric_limits<double>::infinity(), 0.0, 0.0, 0.0}, output));
        QVERIFY(!cappedFluidOutflows(1.0, {0.0, -1.0, 0.0, 0.0}, output));
    }

    void transferSupportsInPlaceOutput()
    {
        std::array<double, 4> transfers{4.0, 4.0, 0.0, 0.0};
        QVERIFY(cappedFluidOutflows(4.0, transfers, transfers));
        QCOMPARE(transfers[0], 2.0);
        QCOMPARE(transfers[1], 2.0);
    }

    void settingsRejectNonFiniteAndOutOfRangeValues()
    {
        FluidSettings settings;
        QVERIFY(settings.isValid());
        settings.wetness = std::numeric_limits<double>::quiet_NaN();
        QVERIFY(!settings.isValid());
        settings = FluidSettings{};
        settings.spread = std::numeric_limits<double>::infinity();
        QVERIFY(!settings.isValid());
        settings = FluidSettings{};
        settings.wetness = -0.01;
        QVERIFY(!settings.isValid());
        settings = FluidSettings{};
        settings.spread = 1.01;
        QVERIFY(!settings.isValid());
        settings = FluidSettings{};
        settings.dryingSeconds = 0.49;
        QVERIFY(!settings.isValid());
        settings.dryingSeconds = 60.01;
        QVERIFY(!settings.isValid());
        settings.dryingSeconds = 60.0;
        QVERIFY(settings.isValid());
    }
};

QTEST_GUILESS_MAIN(FluidPaintTest)
#include "tst_fluidpaint.moc"
