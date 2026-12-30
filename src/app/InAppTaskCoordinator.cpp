// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#include "InAppTaskCoordinator.h"

#include <QMetaObject>
#include <QPointer>
#include <QRunnable>
#include <QThread>

#include <algorithm>
#include <exception>

namespace draw1 {

struct InAppTaskCoordinator::State {
    TaskId id = 0;
    quint64 sequence = 0;
    TaskSpec spec;
    std::shared_ptr<std::atomic_bool> cancelled = std::make_shared<std::atomic_bool>(false);
    bool running = false;
};

class CoordinatorRunnable final : public QRunnable
{
public:
    CoordinatorRunnable(QPointer<InAppTaskCoordinator> owner, std::shared_ptr<InAppTaskCoordinator::State> state)
        : m_owner(owner), m_state(std::move(state))
    {
        setAutoDelete(true);
    }

    void run() override
    {
        auto state = m_state;
        QPointer<InAppTaskCoordinator> owner = m_owner;
        TaskResult result;
        result.id = state->id;
        result.generation = state->spec.generation;
        const TaskContext context{CancellationToken(state->cancelled), state->spec.generation};
        try {
            if (context.cancel.isCancellationRequested()) {
                result.cancelled = true;
            } else if (state->spec.run) {
                const ProgressCallback progress = [owner, state](int percent, QString message) {
                    if (!owner)
                        return;
                    QMetaObject::invokeMethod(owner.data(), [owner, state, percent, message = std::move(message)]() mutable {
                        if (owner)
                            owner->reportProgress(state, percent, std::move(message));
                    }, Qt::QueuedConnection);
                };
                result = state->spec.run(context, progress);
                result.id = state->id;
                result.generation = state->spec.generation;
                result.cancelled = result.cancelled || context.cancel.isCancellationRequested();
            } else {
                result.error = QStringLiteral("The background task has no work function.");
            }
        } catch (const std::exception &e) {
            result.error = QString::fromUtf8(e.what());
        } catch (...) {
            result.error = QStringLiteral("The background task failed with an unknown error.");
        }
        if (owner) {
            QMetaObject::invokeMethod(owner.data(), [owner, state, result = std::move(result)]() mutable {
                if (owner)
                    owner->finish(state, std::move(result));
            }, Qt::QueuedConnection);
        }
}

private:
    QPointer<InAppTaskCoordinator> m_owner;
    std::shared_ptr<InAppTaskCoordinator::State> m_state;
};

InAppTaskCoordinator::InAppTaskCoordinator(int maxThreads, int maxOutstanding, QObject *parent)
    : QObject(parent), m_maxOutstanding(std::max(1, maxOutstanding))
{
    const int cores = QThread::idealThreadCount();
    const int policyThreads = cores > 0 ? std::min(2, std::max(1, cores - 1)) : 1;
    const int chosenThreads = maxThreads > 0 ? std::max(1, std::min(maxThreads, 2)) : policyThreads;
    m_pool.setMaxThreadCount(chosenThreads);
    m_pool.setExpiryTimeout(30000);
}

InAppTaskCoordinator::~InAppTaskCoordinator()
{
    shutdown();
}

TaskId InAppTaskCoordinator::submit(TaskSpec spec)
{
    if (m_stopping || !spec.run)
        return 0;

    if (!spec.coalesceKey.isEmpty()) {
        const auto previous = m_states;
        for (const auto &state : previous) {
            if (state->spec.coalesceKey == spec.coalesceKey)
                cancel(state->id);
        }
        if (m_states.size() >= m_maxOutstanding)
            return 0;
    }
    if (m_states.size() >= m_maxOutstanding)
        return 0;

    auto state = std::make_shared<State>();
    state->id = m_nextId++;
    if (state->id == 0)
        state->id = m_nextId++;
    state->sequence = m_nextSequence++;
    state->spec = std::move(spec);
    m_states.push_back(state);
    m_queue.push_back(state);
    dispatch();
    return state->id;
}

bool InAppTaskCoordinator::cancel(TaskId id)
{
    for (int i = 0; i < m_states.size(); ++i) {
        const auto state = m_states[i];
        if (state->id != id)
            continue;
        state->cancelled->store(true, std::memory_order_release);
        if (!state->running) {
            m_queue.removeAll(state);
            TaskResult result;
            result.id = state->id;
            result.generation = state->spec.generation;
            result.cancelled = true;
            finish(state, std::move(result));
        }
        return true;
    }
    return false;
}

void InAppTaskCoordinator::cancelGeneration(quint64 generation)
{
    const auto states = m_states;
    for (const auto &state : states) {
        if (state->spec.generation == generation)
            cancel(state->id);
    }
}

void InAppTaskCoordinator::setCurrentGeneration(quint64 generation)
{
    m_currentGeneration = generation;
    m_hasCurrentGeneration = true;
    const auto states = m_states;
    for (const auto &state : states) {
        if (state->spec.generation != generation)
            cancel(state->id);
    }
}

void InAppTaskCoordinator::shutdown()
{
    if (m_stopping)
        return;
    m_stopping = true;
    for (const auto &state : m_states)
        state->cancelled->store(true, std::memory_order_release);
    m_queue.clear();
    m_pool.waitForDone();
    m_running = 0;
    m_states.clear();
}

int InAppTaskCoordinator::pendingCount() const noexcept
{
    return m_states.size();
}

void InAppTaskCoordinator::dispatch()
{
    while (!m_stopping && m_running < m_pool.maxThreadCount() && !m_queue.isEmpty()) {
        int best = 0;
        for (int i = 1; i < m_queue.size(); ++i) {
            const auto &candidate = m_queue[i];
            const auto &current = m_queue[best];
            if (static_cast<int>(candidate->spec.priority) > static_cast<int>(current->spec.priority)
                || (candidate->spec.priority == current->spec.priority && candidate->sequence < current->sequence))
                best = i;
        }
        const auto state = m_queue.takeAt(best);
        state->running = true;
        ++m_running;
        m_pool.start(new CoordinatorRunnable(this, state));
    }
}

void InAppTaskCoordinator::finish(const std::shared_ptr<State> &state, TaskResult result)
{
    if (!state->running && !m_queue.contains(state) && !m_states.contains(state))
        return;
    if (state->running)
        --m_running;
    state->running = false;
    m_queue.removeAll(state);
    m_states.removeAll(state);
    const bool stale = m_hasCurrentGeneration && state->spec.generation != m_currentGeneration;
    if (!stale && state->spec.completed)
        state->spec.completed(std::move(result));
    dispatch();
}

void InAppTaskCoordinator::reportProgress(const std::shared_ptr<State> &state, int percent, QString message)
{
    if (!state->running || state->cancelled->load(std::memory_order_acquire))
        return;
    if (m_hasCurrentGeneration && state->spec.generation != m_currentGeneration)
        return;
    if (state->spec.progress)
        state->spec.progress(std::clamp(percent, 0, 100), std::move(message));
}

} // namespace draw1
