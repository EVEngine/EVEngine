#include "building/editor/EditorBuildingTarget.h"

#include "editor/EditorSession.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <span>

namespace eve::editor {
namespace {

editing::Result<void> toolFailure(editing::Status status, const char* rule,
                                  std::string message) {
    return editing::failed<void>(status, editing::RuleId(rule), std::move(message));
}

BuildingPlacementTarget* boundTarget(EditorContext& context, std::uint64_t epoch) {
    return context.session() && epoch && context.session()->targetBindingEpoch() == epoch
               ? dynamic_cast<BuildingPlacementTarget*>(context.target())
               : nullptr;
}

editing::Result<void> bindingChanged() {
    return toolFailure(editing::Status::Conflict, "editor.building.curve-tool-binding-changed",
                       "The curve target binding changed during the gesture");
}

OverlayStyle styleFor(const editing::GizmoPrimitive& primitive) {
    const auto channel = [&](size_t index) {
        return static_cast<unsigned int>(std::clamp(primitive.color[index], 0.0, 1.0) *
                                         255.0 + 0.5);
    };
    const unsigned int color = (channel(3) << 24U) | (channel(0) << 16U) |
                               (channel(1) << 8U) | channel(2);
    return {color, primitive.dashed ? 1.f : 2.f, false};
}

}  // namespace

BuildingEdgeCurveTool::BuildingEdgeCurveTool(IBuildingViewportAdapter* viewport,
                                             editing::IEditAuthority* authority)
    : viewport_(viewport), authority_(authority) {}

void BuildingEdgeCurveTool::setViewportAdapter(IBuildingViewportAdapter* viewport) {
    if (drag_) drag_->cancelDrag();
    drag_.reset();
    viewport_ = viewport;
}

void BuildingEdgeCurveTool::setAuthority(editing::IEditAuthority* authority) {
    if (drag_) drag_->cancelDrag();
    drag_.reset();
    authority_ = authority;
}

editing::Result<void> BuildingEdgeCurveTool::setSelection(
    BuildingEdgeCurveToolSelection selection) {
    if (isDragging())
        return toolFailure(editing::Status::Conflict,
                           "editor.building.curve-tool-gesture-active",
                           "Cannot replace curve selection during an active drag");
    if (selection.buildingId.empty() || selection.memberInstanceId <= 0 ||
        selection.controlPoints.size() != 4 || selection.subdivisions <= 0)
        return toolFailure(editing::Status::Rejected,
                           "editor.building.curve-tool-selection-invalid",
                           "Curve selection requires a building, member, four controls and positive subdivisions");
    selection_ = std::move(selection);
    preview_.reset();
    lastReceipt_.reset();
    diagnostics_.clear();
    lastStatus_ = editing::Status::Applied;
    return editing::applied<void>();
}

void BuildingEdgeCurveTool::clearSelection() {
    if (drag_) drag_->cancelDrag();
    drag_.reset();
    selection_.reset();
    preview_.reset();
    diagnostics_.clear();
    lastStatus_ = editing::Status::NotFound;
}

bool BuildingEdgeCurveTool::isDragging() const { return drag_ && drag_->isDragging(); }

void BuildingEdgeCurveTool::recordFailure(
    const editing::Status& status,
    const std::vector<editing::Diagnostic>& diagnostics) {
    lastStatus_ = status;
    diagnostics_ = diagnostics;
}

void BuildingEdgeCurveTool::recordPreview(
    building_editing::BuildingEdgeCurveDragPreview preview) {
    lastStatus_ = preview.status;
    diagnostics_ = preview.diagnostics;
    preview_ = std::move(preview);
}

ToolResponse BuildingEdgeCurveTool::begin(EditorContext& context,
                                          const EditorPointerEvent& event) {
    if (isDragging() || !context.session() || !selection_ || !viewport_) return ToolResponse::ignored();
    const auto epoch = context.session()->targetBindingEpoch();
    if (!boundTarget(context, epoch)) return ToolResponse::ignored();
    auto ray = viewport_->pointerRay(event);
    if (!ray.ok()) {
        recordFailure(ray.code(), ray.diagnostics());
        return ToolResponse::ignored();
    }
    auto* target = boundTarget(context, epoch);
    if (!target) {
        auto failure = bindingChanged();
        recordFailure(failure.code(), failure.diagnostics());
        return ToolResponse::ignored();
    }
    auto drag = std::make_unique<building_editing::BuildingEdgeCurveDragSession>(
        target, selection_->buildingId, selection_->memberInstanceId, selection_->controlPoints,
        selection_->subdivisions, selection_->surfaceName);
    const BuildingViewportRay& value = ray.value();
    auto begun = drag->beginDrag(value.origin[0], value.origin[1], value.origin[2], value.direction[0],
                                 value.direction[1], value.direction[2]);
    if (!begun.ok()) {
        recordFailure(begun.code(), begun.diagnostics());
        return ToolResponse::ignored();
    }
    if (!boundTarget(context, epoch)) {
        auto failure = bindingChanged();
        recordFailure(failure.code(), failure.diagnostics());
        return ToolResponse::ignored();
    }
    drag_             = std::move(drag);
    dragBindingEpoch_ = epoch;
    recordPreview(std::move(begun.value()));
    return ToolResponse::capture();
}

editing::Result<void> BuildingEdgeCurveTool::updatePreview(EditorContext& context, const EditorPointerEvent& event) {
    if (!boundTarget(context, dragBindingEpoch_)) {
        cancel(context);
        return bindingChanged();
    }
    if (!viewport_) {
        return toolFailure(editing::Status::Failed, "editor.building.curve-tool-viewport-missing",
                           "Curve tool viewport adapter is unavailable");
    }
    auto ray = viewport_->pointerRay(event);
    const bool rayReady = ray.ok();
    if (!boundTarget(context, dragBindingEpoch_)) {
        cancel(context);
        return bindingChanged();
    }
    if (!rayReady) return editing::Result<void>::failure(ray.status());
    const BuildingViewportRay& value = ray.value();
    auto moved = drag_->updateDrag(value.origin[0], value.origin[1], value.origin[2],
                                   value.direction[0], value.direction[1],
                                   value.direction[2]);
    const bool                 previewReady = moved.ok();
    if (!boundTarget(context, dragBindingEpoch_)) {
        cancel(context);
        return bindingChanged();
    }
    if (!previewReady) return editing::Result<void>::failure(moved.status());
    recordPreview(std::move(moved.value()));
    return editing::applied<void>();
}

ToolResponse BuildingEdgeCurveTool::move(EditorContext& context, const EditorPointerEvent& event) {
    if (!isDragging()) return ToolResponse::ignored();
    auto updated = updatePreview(context, event);
    if (!updated.ok()) recordFailure(updated.code(), updated.diagnostics());
    if (isDragging()) return ToolResponse::consumed();
    cancel(context);
    return ToolResponse::release();
}

ToolResponse BuildingEdgeCurveTool::finish(EditorContext& context,
                                           const EditorPointerEvent& event) {
    if (!isDragging()) return ToolResponse::ignored();
    auto updated = updatePreview(context, event);
    if (!updated.ok()) {
        recordFailure(updated.code(), updated.diagnostics());
        cancel(context);
        return ToolResponse::release();
    }
    const auto epoch     = dragBindingEpoch_;
    auto operation = drag_->finishDrag();
    drag_.reset();
    dragBindingEpoch_ = 0;
    if (!operation.ok()) {
        recordFailure(operation.code(), operation.diagnostics());
        return ToolResponse::release();
    }
    auto* target = boundTarget(context, epoch);
    if (!target || !authority_) {
        auto failure = toolFailure(editing::Status::Failed,
                                   "editor.building.curve-tool-authority-missing",
                                   "Curve commit requires its selected target and authority");
        recordFailure(failure.code(), failure.diagnostics());
        return ToolResponse::release();
    }
    editing::TransactionSpec transaction;
    transaction.id = editing::TransactionId(
        descriptor_.id + "." + std::to_string(++transactionSequence_));
    transaction.label = descriptor_.label;
    transaction.origin = editing::ActionOrigin::User;
    transaction.target = target->targetId();
    transaction.baseRevision = target->revision();
    transaction.mergeKey = "building.edge-curve.handle";
    const std::array<editing::DomainOperation, 1> operations{std::move(operation.value())};
    auto*                                         authority = authority_;
    auto plan = authority->preflight(transaction, std::span<const editing::DomainOperation>(operations));
    if (!plan.ok()) {
        recordFailure(plan.code(), plan.diagnostics());
        return ToolResponse::release();
    }
    if (!boundTarget(context, epoch) || authority_ != authority) {
        auto failure = toolFailure(editing::Status::Conflict, "editor.building.curve-tool-preflight-context-changed",
                                   "The curve target binding or authority changed during preflight");
        recordFailure(failure.code(), failure.diagnostics());
        preview_.reset();
        return ToolResponse::release();
    }
    auto receipt = authority->commit(plan.value());
    if (!receipt.ok()) {
        recordFailure(receipt.code(), receipt.diagnostics());
        return ToolResponse::release();
    }
    lastStatus_ = editing::Status::Applied;
    diagnostics_ = receipt.value().diagnostics;
    lastReceipt_ = std::move(receipt.value());
    if (selection_ && preview_ && boundTarget(context, epoch)) {
        selection_->controlPoints = preview_->curve.controlPoints;
        if (!lastReceipt_->affectedObjects.empty()) {
            const std::string& value = lastReceipt_->affectedObjects.front().object.value();
            int member = 0;
            const auto parsed = std::from_chars(value.data(), value.data() + value.size(), member);
            if (parsed.ec == std::errc{} && parsed.ptr == value.data() + value.size() &&
                member > 0)
                selection_->memberInstanceId = member;
        }
    }
    return ToolResponse::release();
}

ToolResponse BuildingEdgeCurveTool::pointerEvent(EditorContext& context,
                                                 const EditorPointerEvent& event) {
    if (event.phase == EditorPointerEvent::Phase::Down)
        return event.button == 0 ? begin(context, event) : ToolResponse::ignored();
    if (event.phase == EditorPointerEvent::Phase::Move) return move(context, event);
    if (event.phase == EditorPointerEvent::Phase::Up) return finish(context, event);
    if (!isDragging()) return ToolResponse::ignored();
    cancel(context);
    return ToolResponse::release();
}

void BuildingEdgeCurveTool::deactivate(EditorContext& context) { cancel(context); }

void BuildingEdgeCurveTool::cancel(EditorContext&) {
    if (drag_) {
        drag_->cancelDrag();
        preview_.reset();
    }
    drag_.reset();
    dragBindingEpoch_ = 0;
}

void BuildingEdgeCurveTool::drawOverlay(EditorContext& context, IEditorOverlay& overlay) {
    if (!preview_ || !viewport_ || (isDragging() && !boundTarget(context, dragBindingEpoch_))) return;
    for (const editing::GizmoPrimitive& primitive : preview_->gizmo.primitives) {
        const OverlayStyle style = styleFor(primitive);
        if (primitive.kind == "sphere") {
            auto center = viewport_->projectWorld(primitive.position);
            if (center.ok()) overlay.circle(center.value(), 7.f, style);
            continue;
        }
        if (primitive.kind != "line") continue;
        std::array<double, 3> from = primitive.position;
        std::array<double, 3> to = primitive.position;
        for (size_t axis = 0; axis < 3; ++axis) {
            const double half = primitive.direction[axis] * primitive.length * 0.5;
            from[axis] -= half;
            to[axis] += half;
        }
        auto projectedFrom = viewport_->projectWorld(from);
        auto projectedTo = viewport_->projectWorld(to);
        if (projectedFrom.ok() && projectedTo.ok())
            overlay.line(projectedFrom.value(), projectedTo.value(), style);
    }
}

}  // namespace eve::editor
