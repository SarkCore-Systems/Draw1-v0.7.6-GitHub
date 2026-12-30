// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#include "InAppResourceCoordinator.h"

#include <QThread>

#include <algorithm>
#include <limits>
#include <mutex>
#include <utility>

namespace draw1 {

struct ResourceBudgetState {
    mutable std::mutex mutex;
    quint64 limit = 0;
    quint64 used = 0;
};

BudgetTicket::BudgetTicket(std::shared_ptr<ResourceBudgetState> state, quint64 bytes) noexcept
    : m_state(std::move(state)), m_bytes(bytes)
{
}

BudgetTicket::~BudgetTicket()
{
    release();
}

BudgetTicket::BudgetTicket(BudgetTicket &&other) noexcept
    : m_state(std::move(other.m_state)), m_bytes(std::exchange(other.m_bytes, 0))
{
}

BudgetTicket &BudgetTicket::operator=(BudgetTicket &&other) noexcept
{
    if (this == &other)
        return *this;
    release();
    m_state = std::move(other.m_state);
    m_bytes = std::exchange(other.m_bytes, 0);
    return *this;
}

void BudgetTicket::release() noexcept
{
    const quint64 bytes = std::exchange(m_bytes, 0);
    auto state = std::move(m_state);
    if (!state || bytes == 0)
        return;
    std::lock_guard<std::mutex> lock(state->mutex);
    state->used = bytes <= state->used ? state->used - bytes : 0;
}

InAppResourceCoordinator::InAppResourceCoordinator(ResourceLimits limits, QObject *parent)
    : QObject(parent), m_state(std::make_shared<ResourceBudgetState>())
{
    const quint64 target = std::max<quint64>(1, limits.documentTargetBytes);
    if (limits.availableMemoryBytes == 0) {
        m_state->limit = std::min(target, std::max<quint64>(1, limits.fallbackBytes));
    } else if (limits.availableMemoryBytes <= limits.headroomBytes) {
        m_state->limit = 0;
    } else {
        m_state->limit = std::min(target, limits.availableMemoryBytes - limits.headroomBytes);
    }
    const int cores = QThread::idealThreadCount();
    m_workerCount = cores > 0 ? std::min(2, std::max(1, cores - 1)) : 1;
}

BudgetStatus InAppResourceCoordinator::tryReserve(TaskId owner, quint64 bytes, BudgetTicket *out)
{
    return tryReserveWithDocument(owner, bytes, 0, out);
}

BudgetStatus InAppResourceCoordinator::tryReserveWithDocument(TaskId owner, quint64 bytes, quint64 documentBytes, BudgetTicket *out)
{
    Q_UNUSED(owner);
    if (!out)
        return BudgetStatus::OverBudget;
    out->release();
    std::lock_guard<std::mutex> lock(m_state->mutex);
    if (bytes > std::numeric_limits<quint64>::max() - m_state->used)
        return BudgetStatus::Overflow;
    if (documentBytes > m_state->limit || m_state->used > m_state->limit - documentBytes
        || bytes > m_state->limit - documentBytes - m_state->used)
        return BudgetStatus::OverBudget;
    *out = BudgetTicket(m_state, bytes);
    m_state->used += bytes;
    return BudgetStatus::Granted;
}

quint64 InAppResourceCoordinator::documentLimitBytes() const noexcept
{
    return m_state->limit;
}

quint64 InAppResourceCoordinator::usedBytes() const noexcept
{
    std::lock_guard<std::mutex> lock(m_state->mutex);
    return m_state->used;
}

} // namespace draw1
