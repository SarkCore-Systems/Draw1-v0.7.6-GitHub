// Draw1 - SarkCore Systems (c) 2025-2026. Experimental fluid worker controller.
#include "FluidWorkController.h"
#include <QThread>
#include <limits>
#include <utility>

namespace draw1 {
namespace {
struct WorkPayload {
    FluidWorkStatus status = FluidWorkStatus::Failed;
    FluidMemoryWorkResult result;
};
}

FluidWorkController::FluidWorkController(InAppResourceCoordinator *resources, QObject *parent)
    : QObject(parent), resources_(resources) {}

void FluidWorkController::setGeneration(std::uint64_t generation)
{
    if (QThread::currentThread() != thread() || generation <= generation_) return;
    generation_ = generation;
    highestSequence_ = 0;
    taskId_ = 0;
    busy_ = false;
    cancelRequested_ = false;
    tasks_.setCurrentGeneration(generation);
}

bool FluidWorkController::submit(FluidMemoryWorkRequest request, quint64 documentBytes, Completion completion)
{
    if (QThread::currentThread() != thread() || !resources_ || busy_ || !generation_
        || request.generation != generation_ || request.sequence <= highestSequence_
        || request.maxTiles == 0 || request.maxTiles > 8 || request.steps < 1 || request.steps > 120)
        return false;
    const auto &snapshot = request.snapshot.profile;
    const QRect region = request.previewRegion;
    if (snapshot.state.cells.size() > request.maxTiles * std::size_t(FluidTile::side * FluidTile::side)
        || (snapshot.boundary && !snapshot.boundary->isValidFor(snapshot.state.width, snapshot.state.height))
        || region.x() < 0 || region.y() < 0 || region.width() <= 0 || region.height() <= 0
        || qint64(region.x()) + region.width() > snapshot.state.width
        || qint64(region.y()) + region.height() > snapshot.state.height
        || quint64(region.width()) * quint64(region.height()) > 4ull * 1024 * 1024)
        return false;
    const quint64 maskBytes = snapshot.boundary ? quint64(snapshot.boundary->coverage().size()) : 0;
    const quint64 tileCells = quint64(request.maxTiles) * FluidTile::side * FluidTile::side;
    const quint64 reservationBytes = 4 * quint64(request.maxTiles) * sizeof(FluidTile::Cells)
        + 3 * tileCells * sizeof(FluidSnapshotCell) + 3 * maskBytes
        + 4 * quint64(region.width()) * quint64(region.height()) + 8ull * 1024 * 1024;
    const quint64 limit = resources_->documentLimitBytes();
    if (documentBytes > limit || reservationBytes > limit - documentBytes) return false;
    try {
        auto ticket = std::make_shared<BudgetTicket>();
        if (resources_->tryReserveWithDocument(0, reservationBytes, documentBytes, ticket.get()) != BudgetStatus::Granted) return false;
        auto owned = std::make_shared<FluidMemoryWorkRequest>(std::move(request));
        const auto generation = owned->generation, sequence = owned->sequence;
        QPointer<FluidWorkController> self(this);
        TaskSpec task;
        task.priority = TaskPriority::InteractiveSupport;
        task.generation = generation;
        task.run = [owned, ticket](const TaskContext &context, const ProgressCallback &) {
            WorkPayload payload;
            payload.status = runFluidMemoryWork(*owned, payload.result, [&context] { return context.cancel.isCancellationRequested(); });
            TaskResult result;
            result.cancelled = payload.status == FluidWorkStatus::Cancelled;
            result.succeeded = payload.status == FluidWorkStatus::Succeeded;
            result.payload = std::move(payload);
            return result;
        };
        task.completed = [self, ticket, generation, sequence, completion = std::move(completion)](TaskResult taskResult) mutable {
            if (!self || self->generation_ != generation || self->highestSequence_ != sequence) return;
            self->taskId_ = 0;
            self->busy_ = false;
            const bool cancelled = taskResult.cancelled || self->cancelRequested_;
            self->cancelRequested_ = false;
            FluidWorkStatus status = cancelled ? FluidWorkStatus::Cancelled : FluidWorkStatus::Failed;
            FluidWorkDelivery delivery;
            if (auto *payload = std::any_cast<WorkPayload>(&taskResult.payload)) {
                if (!cancelled) status = payload->status;
                if (status == FluidWorkStatus::Succeeded) {
                    delivery.result = std::move(payload->result);
                    delivery.reservation = ticket;
                }
            }
            if (completion) completion(status, std::move(delivery));
        };
        const TaskId id = tasks_.submit(std::move(task));
        if (!id) return false;
        highestSequence_ = sequence;
        taskId_ = id;
        busy_ = true;
        return true;
    } catch (const std::bad_alloc &) { return false; }
}

bool FluidWorkController::cancel()
{
    if (QThread::currentThread() != thread() || !busy_ || !taskId_) return false;
    cancelRequested_ = true;
    if (tasks_.cancel(taskId_)) return true;
    cancelRequested_ = false;
    return false;
}
} // namespace draw1
