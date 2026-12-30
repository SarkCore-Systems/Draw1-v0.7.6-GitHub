#include "app/FluidWorkController.h"
#include <QCoreApplication>
#include <QtTest>

using namespace draw1;

class FluidControllerTest final : public QObject {
    Q_OBJECT
    static FluidMemoryWorkRequest request(std::uint64_t generation, std::uint64_t sequence)
    {
        FluidSettings settings;
        FluidTimedSurface surface(16, 16, 1, FluidMaterial::Watercolour, settings);
        surface.depositColour(4, 4, 1, 1, 1, 1, 0, 0);
        surface.addElapsedNanoseconds(1000000000);
        FluidMemoryWorkRequest value;
        value.generation = generation; value.sequence = sequence; value.maxTiles = 1;
        value.steps = 2; value.previewRegion = QRect(0, 0, 16, 16);
        surface.snapshot(value.snapshot);
        return value;
    }
private slots:
    void publishesOwnedResultAndReleasesBudget()
    {
        InAppResourceCoordinator resources;
        FluidWorkController controller(&resources);
        controller.setGeneration(7);
        bool called = false;
        FluidWorkStatus status = FluidWorkStatus::Failed;
        FluidWorkDelivery output;
        QVERIFY(controller.submit(request(7, 1), 0, [&](FluidWorkStatus s, FluidWorkDelivery r) {
            called = true; status = s; output = std::move(r);
        }));
        QVERIFY(controller.busy());
        QVERIFY(!controller.submit(request(7, 2), 0, {}));
        QTRY_VERIFY_WITH_TIMEOUT(called, 10000);
        QCOMPARE(status, FluidWorkStatus::Succeeded);
        QCOMPARE(output.result.generation, std::uint64_t(7));
        QCOMPARE(output.result.sequence, std::uint64_t(1));
        QCOMPARE(output.result.snapshot.profile.elapsedTicks, std::uint64_t(2));
        QVERIFY(!controller.busy());
        QVERIFY(resources.usedBytes() > 0);
        output = {};
        QTRY_COMPARE_WITH_TIMEOUT(resources.usedBytes(), quint64(0), 10000);
        QVERIFY(!controller.submit(request(7, 1), 0, {})); // duplicate sequence
    }
    void rejectsOverBudgetAndSuppressesOldGeneration()
    {
        InAppResourceCoordinator resources;
        FluidWorkController controller(&resources);
        controller.setGeneration(1);
        QVERIFY(!controller.submit(request(1, 1), resources.documentLimitBytes(), {}));
        QCOMPARE(resources.usedBytes(), quint64(0));
        BudgetTicket other;
        QCOMPARE(resources.tryReserve(9, 400ULL * 1024 * 1024, &other), BudgetStatus::Granted);
        QVERIFY(!controller.submit(request(1, 1), 100ULL * 1024 * 1024, {}));
        other.release();
        bool staleCalled = false, currentCalled = false;
        QVERIFY(controller.submit(request(1, 1), 0, [&](FluidWorkStatus, FluidWorkDelivery) { staleCalled = true; }));
        controller.setGeneration(2);
        controller.setGeneration(1); // old generations may never be reused
        QVERIFY(!controller.submit(request(1, 2), 0, {}));
        QVERIFY(controller.submit(request(2, 1), 0, [&](FluidWorkStatus s, FluidWorkDelivery r) {
            currentCalled = s == FluidWorkStatus::Succeeded && r.result.generation == 2;
        }));
        QTRY_VERIFY_WITH_TIMEOUT(currentCalled, 10000);
        QVERIFY(!staleCalled);
        QTRY_COMPARE_WITH_TIMEOUT(resources.usedBytes(), quint64(0), 10000);
    }
    void cancellationBeforeDeliverySuppressesFinishedResult()
    {
        InAppResourceCoordinator resources;
        FluidWorkController controller(&resources);
        controller.setGeneration(5);
        bool called = false;
        FluidWorkStatus status = FluidWorkStatus::Failed;
        QVERIFY(controller.submit(request(5, 1), 0, [&](FluidWorkStatus s, FluidWorkDelivery) { called = true; status = s; }));
        QTest::qSleep(100); // let worker finish without delivering its queued callback
        QVERIFY(controller.cancel());
        QTRY_VERIFY_WITH_TIMEOUT(called, 10000);
        QCOMPARE(status, FluidWorkStatus::Cancelled);
        QVERIFY(!controller.busy());
        QTRY_COMPARE_WITH_TIMEOUT(resources.usedBytes(), quint64(0), 10000);
    }
    void destructionCancelsAndReleasesWithoutCallingBack()
    {
        InAppResourceCoordinator resources;
        bool called = false;
        {
            FluidWorkController controller(&resources);
            controller.setGeneration(1);
            QVERIFY(controller.submit(request(1, 1), 0, [&](FluidWorkStatus, FluidWorkDelivery) { called = true; }));
        }
        QCoreApplication::processEvents();
        QVERIFY(!called);
        QCOMPARE(resources.usedBytes(), quint64(0));
    }
};
QTEST_GUILESS_MAIN(FluidControllerTest)
#include "tst_fluidcontroller.moc"
