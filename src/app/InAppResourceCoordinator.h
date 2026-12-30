// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#pragma once

#include <QObject>
#include <QString>

#include <cstdint>
#include <memory>

namespace draw1 {

using TaskId = quint64;

enum class BudgetStatus { Granted, OverBudget, Overflow };

struct ResourceLimits {
    quint64 documentTargetBytes = 1024ULL * 1024 * 1024;
    quint64 fallbackBytes = 512ULL * 1024 * 1024;
    quint64 headroomBytes = 256ULL * 1024 * 1024;
    quint64 availableMemoryBytes = 0;
};

struct ResourceBudgetState;

class BudgetTicket final
{
public:
    BudgetTicket() = default;
    ~BudgetTicket();
    BudgetTicket(BudgetTicket &&other) noexcept;
    BudgetTicket &operator=(BudgetTicket &&other) noexcept;
    BudgetTicket(const BudgetTicket &) = delete;
    BudgetTicket &operator=(const BudgetTicket &) = delete;

    void release() noexcept;
    quint64 bytes() const noexcept { return m_bytes; }
    explicit operator bool() const noexcept { return m_bytes != 0; }

private:
    BudgetTicket(std::shared_ptr<ResourceBudgetState> state, quint64 bytes) noexcept;
    std::shared_ptr<ResourceBudgetState> m_state;
    quint64 m_bytes = 0;
    friend class InAppResourceCoordinator;
};

// Serialises app-owned CPU worker slots and conservative document RAM reservations.
class InAppResourceCoordinator final : public QObject
{
    Q_OBJECT
public:
    explicit InAppResourceCoordinator(ResourceLimits limits = {}, QObject *parent = nullptr);

    BudgetStatus tryReserve(TaskId owner, quint64 bytes, BudgetTicket *out);
    // Atomically include a caller-provided document footprint with all current reservations.
    BudgetStatus tryReserveWithDocument(TaskId owner, quint64 bytes, quint64 documentBytes, BudgetTicket *out);
    quint64 documentLimitBytes() const noexcept;
    quint64 usedBytes() const noexcept;
    int workerCount() const noexcept { return m_workerCount; }

private:
    std::shared_ptr<ResourceBudgetState> m_state;
    int m_workerCount = 1;
};

} // namespace draw1
