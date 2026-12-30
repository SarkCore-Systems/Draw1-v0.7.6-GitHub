// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#pragma once

#include <QObject>
#include <QThreadPool>
#include <QVector>
#include <QString>

#include <any>
#include <atomic>
#include <functional>
#include <memory>

namespace draw1 {

class CoordinatorRunnable;

using TaskId = quint64;

enum class TaskPriority : int { Maintenance = 0, UserIo = 1, InteractiveSupport = 2 };

class CancellationToken
{
public:
    CancellationToken() = default;
    bool isCancellationRequested() const noexcept
    {
        return m_cancelled && m_cancelled->load(std::memory_order_acquire);
    }

private:
    explicit CancellationToken(std::shared_ptr<std::atomic_bool> value) : m_cancelled(std::move(value)) {}
    std::shared_ptr<std::atomic_bool> m_cancelled;
    friend class InAppTaskCoordinator;
    friend class CoordinatorRunnable;
};

struct TaskContext {
    CancellationToken cancel;
    quint64 generation = 0;
};

struct TaskResult {
    TaskId id = 0;
    quint64 generation = 0;
    bool succeeded = false;
    bool cancelled = false;
    QString error;
    std::any payload;
};

using ProgressCallback = std::function<void(int, QString)>;
using TaskFunction = std::function<TaskResult(const TaskContext &, const ProgressCallback &)>;

struct TaskSpec {
    TaskPriority priority = TaskPriority::UserIo;
    quint64 generation = 0;
    QString coalesceKey;
    TaskFunction run;
    std::function<void(int, QString)> progress;
    std::function<void(TaskResult)> completed;
};

// Application-owned bounded scheduler. Jobs are plain local C++ functions; they
// never own documents or graphics resources and must poll cancellation at safe points.
class InAppTaskCoordinator final : public QObject
{
    Q_OBJECT
public:
    explicit InAppTaskCoordinator(int maxThreads = 0, int maxOutstanding = 32, QObject *parent = nullptr);
    ~InAppTaskCoordinator() override;

    TaskId submit(TaskSpec spec);
    bool cancel(TaskId id);
    void cancelGeneration(quint64 generation);
    void setCurrentGeneration(quint64 generation);
    void shutdown();

    int workerCount() const noexcept { return m_pool.maxThreadCount(); }
    int pendingCount() const noexcept;
    int runningCount() const noexcept { return m_running; }

private:
    struct State;
    void dispatch();
    void finish(const std::shared_ptr<State> &state, TaskResult result);
    void reportProgress(const std::shared_ptr<State> &state, int percent, QString message);

    QThreadPool m_pool;
    QVector<std::shared_ptr<State>> m_queue;
    QVector<std::shared_ptr<State>> m_states;
    int m_maxOutstanding = 32;
    int m_running = 0;
    quint64 m_nextId = 1;
    quint64 m_nextSequence = 1;
    quint64 m_currentGeneration = 0;
    bool m_hasCurrentGeneration = false;
    bool m_stopping = false;
    friend class CoordinatorRunnable;
};

} // namespace draw1
