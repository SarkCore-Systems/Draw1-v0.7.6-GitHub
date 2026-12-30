#include "app/InAppTaskCoordinator.h"

#include <QSemaphore>
#include <QSignalSpy>
#include <QThread>
#include <QtTest>

#include <atomic>
#include <mutex>
#include <vector>

using namespace draw1;

class CoordinatorTest final : public QObject
{
    Q_OBJECT
private slots:
    void boundedQueueRejectsExcessWork()
    {
        InAppTaskCoordinator coordinator(1, 2);
        QSemaphore hold;
        TaskSpec first;
        first.run = [&hold](const TaskContext &ctx, const ProgressCallback &) {
            hold.acquire();
            return TaskResult{0, ctx.generation, !ctx.cancel.isCancellationRequested(), ctx.cancel.isCancellationRequested(), {}, {}};
        };
        QVERIFY(coordinator.submit(std::move(first)) != 0);
        QTRY_COMPARE(coordinator.runningCount(), 1);
        TaskSpec queued;
        queued.run = [](const TaskContext &ctx, const ProgressCallback &) { return TaskResult{0, ctx.generation, true}; };
        QVERIFY(coordinator.submit(std::move(queued)) != 0);
        TaskSpec overflow;
        overflow.run = [](const TaskContext &ctx, const ProgressCallback &) { return TaskResult{0, ctx.generation, true}; };
        QCOMPARE(coordinator.submit(std::move(overflow)), TaskId(0));
        hold.release();
        QTRY_COMPARE(coordinator.pendingCount(), 0);
    }

    void staleGenerationDoesNotCallCompletion()
    {
        InAppTaskCoordinator coordinator(1, 8);
        QSemaphore hold;
        bool completed = false;
        TaskSpec task;
        task.generation = 7;
        task.run = [&hold](const TaskContext &ctx, const ProgressCallback &) {
            hold.acquire();
            return TaskResult{0, ctx.generation, true};
        };
        task.completed = [&completed](TaskResult) { completed = true; };
        QVERIFY(coordinator.submit(std::move(task)) != 0);
        QTRY_COMPARE(coordinator.runningCount(), 1);
        coordinator.setCurrentGeneration(8);
        hold.release();
        QTRY_COMPARE(coordinator.runningCount(), 0);
        QVERIFY(!completed);
    }

    void cancellationTokenIsSharedWithWorker()
    {
        InAppTaskCoordinator coordinator(1, 8);
        QSemaphore started;
        QSemaphore finish;
        std::atomic_bool sawCancel{false};
        TaskSpec task;
        task.run = [&started, &finish, &sawCancel](const TaskContext &ctx, const ProgressCallback &) {
            started.release();
            finish.acquire();
            sawCancel = ctx.cancel.isCancellationRequested();
            return TaskResult{0, ctx.generation, false, sawCancel.load()};
        };
        const TaskId id = coordinator.submit(std::move(task));
        QVERIFY(id != 0);
        QVERIFY(started.tryAcquire(1, 5000));
        QVERIFY(coordinator.cancel(id));
        finish.release();
        QTRY_VERIFY(sawCancel.load());
    }

    void priorityOrderIsStable()
    {
        InAppTaskCoordinator coordinator(1, 8);
        QSemaphore gate;
        QSemaphore firstStarted;
        std::mutex mutex;
        std::vector<int> order;
        auto make = [&gate, &firstStarted, &mutex, &order](int number, TaskPriority priority, bool hold) {
            TaskSpec task;
            task.priority = priority;
            task.run = [&gate, &firstStarted, &mutex, &order, number, hold](const TaskContext &ctx, const ProgressCallback &) {
                if (hold) { firstStarted.release(); gate.acquire(); }
                { std::lock_guard<std::mutex> lock(mutex); order.push_back(number); }
                return TaskResult{0, ctx.generation, true};
            };
            return task;
        };
        coordinator.submit(make(0, TaskPriority::Maintenance, true));
        QVERIFY(firstStarted.tryAcquire(1, 5000));
        coordinator.submit(make(1, TaskPriority::Maintenance, false));
        coordinator.submit(make(2, TaskPriority::UserIo, false));
        coordinator.submit(make(3, TaskPriority::InteractiveSupport, false));
        gate.release();
        QTRY_COMPARE(coordinator.pendingCount(), 0);
        std::lock_guard<std::mutex> lock(mutex);
        QCOMPARE(order.size(), size_t(4));
        QCOMPARE(order[0], 0);
        QCOMPARE(order[1], 3);
        QCOMPARE(order[2], 2);
        QCOMPARE(order[3], 1);
    }

    void duplicateQueuedWorkIsCoalesced()
    {
        InAppTaskCoordinator coordinator(1, 4);
        QSemaphore gate;
        QSemaphore started;
        bool oldCancelled = false;
        std::atomic_int runs{0};
        TaskSpec blocker;
        blocker.run = [&gate, &started](const TaskContext &ctx, const ProgressCallback &) {
            started.release();
            gate.acquire();
            return TaskResult{0, ctx.generation, true};
        };
        QVERIFY(coordinator.submit(std::move(blocker)) != 0);
        QVERIFY(started.tryAcquire(1, 5000));
        TaskSpec oldTask;
        oldTask.coalesceKey = QStringLiteral("thumbnail:doc:2");
        oldTask.run = [&runs](const TaskContext &ctx, const ProgressCallback &) {
            ++runs;
            return TaskResult{0, ctx.generation, true};
        };
        oldTask.completed = [&oldCancelled](TaskResult result) { oldCancelled = result.cancelled; };
        QVERIFY(coordinator.submit(std::move(oldTask)) != 0);
        TaskSpec newTask;
        newTask.coalesceKey = QStringLiteral("thumbnail:doc:2");
        newTask.run = [&runs](const TaskContext &ctx, const ProgressCallback &) {
            ++runs;
            return TaskResult{0, ctx.generation, true};
        };
        QVERIFY(coordinator.submit(std::move(newTask)) != 0);
        QVERIFY(oldCancelled);
        gate.release();
        QTRY_COMPARE(coordinator.pendingCount(), 0);
        QCOMPARE(runs.load(), 1);
    }

    void callbacksRunOnCoordinatorThread()
    {
        InAppTaskCoordinator coordinator(1, 4);
        bool correctThread = false;
        TaskSpec task;
        task.run = [](const TaskContext &ctx, const ProgressCallback &progress) {
            progress(150, QStringLiteral("done"));
            return TaskResult{0, ctx.generation, true};
        };
        task.progress = [&correctThread](int value, QString) {
            correctThread = value == 100 && QThread::currentThread() == QCoreApplication::instance()->thread();
        };
        task.completed = [&correctThread](TaskResult) {
            correctThread = correctThread && QThread::currentThread() == QCoreApplication::instance()->thread();
        };
        QVERIFY(coordinator.submit(std::move(task)) != 0);
        QTRY_VERIFY(correctThread);
    }
};

QTEST_GUILESS_MAIN(CoordinatorTest)
#include "tst_coordinator.moc"
