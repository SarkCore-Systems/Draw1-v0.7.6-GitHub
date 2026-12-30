#include "app/InAppResourceCoordinator.h"
#include "core/DocumentBudget.h"

#include <QtTest>

#include <atomic>
#include <limits>
#include <mutex>
#include <thread>
#include <vector>

using namespace draw1;

class ResourcesTest final : public QObject
{
    Q_OBJECT
private slots:
    void documentAndConcurrentReservationsShareTheSameLimit()
    {
        ResourceLimits limits;
        limits.documentTargetBytes = 1000;
        limits.availableMemoryBytes = 2000;
        limits.headroomBytes = 256;
        InAppResourceCoordinator resources(limits);
        std::mutex mutex;
        std::vector<std::unique_ptr<BudgetTicket>> held;
        std::vector<std::thread> threads;
        for (int i = 0; i < 12; ++i) {
            threads.emplace_back([&resources, &held, &mutex, i] {
                auto ticket = std::make_unique<BudgetTicket>();
                if (resources.tryReserveWithDocument(TaskId(i), 100, 400, ticket.get()) == BudgetStatus::Granted) {
                    std::lock_guard<std::mutex> lock(mutex);
                    held.push_back(std::move(ticket));
                }
            });
        }
        for (auto &thread : threads) thread.join();
        QCOMPARE(held.size(), std::size_t(6));
        QCOMPARE(resources.usedBytes(), quint64(600));
        held.clear();
        QCOMPARE(resources.usedBytes(), quint64(0));
    }
    void appliesDocumentLimitAndHeadroom()
    {
        ResourceLimits limits;
        limits.documentTargetBytes = 1024;
        limits.fallbackBytes = 512;
        limits.headroomBytes = 256;
        limits.availableMemoryBytes = 1024;
        InAppResourceCoordinator resources(limits);
        QCOMPARE(resources.documentLimitBytes(), quint64(768));
        BudgetTicket ticket;
        QCOMPARE(resources.tryReserve(1, 768, &ticket), BudgetStatus::Granted);
        BudgetTicket refused;
        QCOMPARE(resources.tryReserve(2, 1, &refused), BudgetStatus::OverBudget);
        QCOMPARE(resources.usedBytes(), quint64(768));
        ticket.release();
        QCOMPARE(resources.usedBytes(), quint64(0));
    }

    void unknownMemoryUsesConservativeFallback()
    {
        ResourceLimits limits;
        limits.documentTargetBytes = 1024;
        limits.fallbackBytes = 512;
        limits.headroomBytes = 256;
        limits.availableMemoryBytes = 0;
        InAppResourceCoordinator resources(limits);
        QCOMPARE(resources.documentLimitBytes(), quint64(512));
    }

    void ticketsReleaseOnceAndMoveSafely()
    {
        ResourceLimits limits;
        limits.documentTargetBytes = 1024;
        limits.availableMemoryBytes = 4096;
        limits.headroomBytes = 256;
        InAppResourceCoordinator resources(limits);
        {
            BudgetTicket first;
            QCOMPARE(resources.tryReserve(4, 100, &first), BudgetStatus::Granted);
            BudgetTicket moved(std::move(first));
            QCOMPARE(resources.usedBytes(), quint64(100));
            moved.release();
            moved.release();
            QCOMPARE(resources.usedBytes(), quint64(0));
        }
        QCOMPARE(resources.usedBytes(), quint64(0));
    }

    void concurrentReservationsNeverExceedLimit()
    {
        ResourceLimits limits;
        limits.documentTargetBytes = 1000;
        limits.availableMemoryBytes = 2000;
        limits.headroomBytes = 256;
        InAppResourceCoordinator resources(limits);
        std::atomic_int granted{0};
        std::mutex heldMutex;
        std::vector<std::unique_ptr<BudgetTicket>> held;
        std::vector<std::thread> threads;
        for (int i = 0; i < 16; ++i) {
            threads.emplace_back([&resources, &granted, &heldMutex, &held, i] {
                auto ticket = std::make_unique<BudgetTicket>();
                if (resources.tryReserve(static_cast<TaskId>(i), 100, ticket.get()) == BudgetStatus::Granted) {
                    ++granted;
                    std::lock_guard<std::mutex> lock(heldMutex);
                    held.push_back(std::move(ticket));
                }
            });
        }
        for (auto &thread : threads) thread.join();
        QVERIFY(granted.load() <= 10);
        QCOMPARE(resources.usedBytes(), quint64(granted.load() * 100));
        held.clear();
        QCOMPARE(resources.usedBytes(), quint64(0));
    }

    void checkedDocumentEstimate()
    {
        MemoryFootprint footprint;
        footprint.layerBytes = 4;
        footprint.maskBytes = 1;
        footprint.compositeBytes = 4;
        footprint.undoBytes = 9;
        quint64 total = 0;
        QVERIFY(DocumentBudget::estimate(footprint, &total));
        QCOMPARE(total, quint64(18));
        footprint.stagingBytes = std::numeric_limits<quint64>::max();
        QVERIFY(!DocumentBudget::estimate(footprint, &total));
        QCOMPARE(total, std::numeric_limits<quint64>::max());
    }

    void pixelPlaneMathIsChecked()
    {
        quint64 bytes = 0;
        QVERIFY(DocumentBudget::planeBytes(QSize(100, 50), 4, &bytes));
        QCOMPARE(bytes, quint64(20000));
        QVERIFY(DocumentBudget::planeBytes(QSize(100, 50), 1, &bytes));
        QCOMPARE(bytes, quint64(5000));
        QVERIFY(!DocumentBudget::planeBytes(QSize(std::numeric_limits<int>::max(), std::numeric_limits<int>::max()), 5, &bytes));
    }
};

QTEST_GUILESS_MAIN(ResourcesTest)
#include "tst_resources.moc"
