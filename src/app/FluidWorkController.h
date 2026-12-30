// Draw1 - SarkCore Systems (c) 2025-2026. Experimental fluid worker controller.
#pragma once

#include "InAppResourceCoordinator.h"
#include "InAppTaskCoordinator.h"
#include "core/FluidWork.h"
#include <QPointer>
#include <functional>
#include <memory>

namespace draw1 {

struct FluidWorkDelivery {
    FluidMemoryWorkResult result;
    // Kept until every copy of the delivery is released by its consumer.
    std::shared_ptr<BudgetTicket> reservation;
};

class FluidWorkController final : public QObject {
public:
    using Completion = std::function<void(FluidWorkStatus, FluidWorkDelivery)>;
    explicit FluidWorkController(InAppResourceCoordinator *resources, QObject *parent = nullptr);
    void setGeneration(std::uint64_t generation);
    bool submit(FluidMemoryWorkRequest request, quint64 documentBytes, Completion completion);
    bool cancel();
    bool busy() const noexcept { return busy_; }
private:
    InAppTaskCoordinator tasks_{1, 2};
    QPointer<InAppResourceCoordinator> resources_;
    std::uint64_t generation_ = 0;
    std::uint64_t highestSequence_ = 0;
    TaskId taskId_ = 0;
    bool busy_ = false;
    bool cancelRequested_ = false;
};
} // namespace draw1
