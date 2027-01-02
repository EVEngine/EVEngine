// clang-format off
/* eve-test-policy:
{
  "schema": "evengine.test-policy",
  "version": 1,
  "default": "module-composition",
  "module": "editor",
  "modules": ["editor", "level_editing"]
}
*/
// clang-format on

#include "editor/EditorSession.h"

#include "editor/EditorAuthority.h"
#include "editor/EditorCommandService.h"
#include "editor/EditorTargetCoordinator.h"
#include "editor/FieldBrushTool.h"
#include "map/level/editing/FieldTargets.h"
#include "map/level/editing/TileBuffer.h"
#include "zeroerr/assert.h"
#include "zeroerr/unittest.h"

namespace {
using namespace eve::editor;

EditorPointerEvent pointer(EditorPointerEvent::Phase phase, int id) {
    EditorPointerEvent event;
    event.phase     = phase;
    event.pointerId = id;
    return event;
}

class CaptureTool final : public IEditorTool {
public:
    const ToolDescriptor& descriptor() const override { return descriptor_; }

    ToolResponse pointerEvent(EditorContext& context, const EditorPointerEvent&) override {
        if (switchTo) context.session()->bindTarget(*switchTo);
        return ToolResponse::capture();
    }

    void cancel(EditorContext& context) override {
        ++cancellations;
        if (context.target()) ++cancellationsWithTarget;
        if (context.transactions().isActive()) ++cancellationsWithTransaction;
    }

    IEditableTarget* switchTo                     = nullptr;
    int              cancellations                = 0;
    int              cancellationsWithTarget      = 0;
    int              cancellationsWithTransaction = 0;

private:
    ToolDescriptor descriptor_{"capture", "Capture", {}};
};

class TrackedTarget final : public EditableTargetState, public IDomainOperationTarget {
public:
    TargetId     targetId() const override { return TargetId("tracked"); }
    Result<void> applyDomainOperation(const DomainOperation&) override { return eve::editing::noOp(); }
};
}  // namespace

TEST_CASE("editor.session.target_switch_rolls_back_stroke_and_releases_pointer") {
    eve::level_editing::TileBuffer       firstBuffer(3, 3);
    eve::level_editing::TileBuffer       secondBuffer(3, 3);
    eve::level_editing::TileBufferTarget first("first", &firstBuffer);
    eve::level_editing::TileBufferTarget second("second", &secondBuffer);
    ConstantBrushFalloff                 falloff;
    CircleBrushKernel                    kernel(&falloff);
    PaintIntFieldOperation               paint(7);
    FieldBrushTool                       tool("paint", "Paint", &kernel, &paint);
    tool.setRadius(0.5f);
    EditorSession session;
    session.bindTarget(first);
    REQUIRE(session.addTool(&tool));
    REQUIRE(session.activateTool("paint"));

    using Phase = EditorPointerEvent::Phase;
    REQUIRE(session.dispatchPointer(pointer(Phase::Down, 1)).capturePointer);
    REQUIRE(first.readInt(0, 0) == 7);
    session.bindTarget(second);
    CHECK(!session.hasPointerCapture());
    CHECK(!session.transactions().isActive());
    CHECK(first.readInt(0, 0) == 0);
    CHECK(!session.dispatchPointer(pointer(Phase::Up, 1)).handled);
    REQUIRE(session.dispatchPointer(pointer(Phase::Down, 2)).capturePointer);
    REQUIRE(session.dispatchPointer(pointer(Phase::Up, 2)).releasePointer);
    CHECK(second.readInt(0, 0) == 7);
    REQUIRE(session.transactions().undo());
    CHECK(second.readInt(0, 0) == 0);
    REQUIRE(session.transactions().redo());
    CHECK(second.readInt(0, 0) == 7);
}

TEST_CASE("editor.session.reentrant_target_switch_discards_obsolete_capture_response") {
    TrackedTarget first;
    TrackedTarget second;
    CaptureTool   tool;
    tool.switchTo = &second;
    EditorSession session;
    session.bindTarget(first);
    REQUIRE(session.addTool(&tool));
    REQUIRE(session.activateTool("capture"));

    using Phase         = EditorPointerEvent::Phase;
    const auto response = session.dispatchPointer(pointer(Phase::Down, 1));
    CHECK(response.handled);
    CHECK(!response.capturePointer);
    CHECK(!session.hasPointerCapture());
    CHECK(session.target() == &second);
    CHECK(tool.cancellations == 0);

    tool.switchTo = nullptr;
    REQUIRE(session.transactions().begin("new target transaction"));
    REQUIRE(session.dispatchPointer(pointer(Phase::Down, 2)).capturePointer);
    CHECK(tool.cancellations == 1);
    CHECK(tool.cancellationsWithTarget == 0);
    CHECK(tool.cancellationsWithTransaction == 0);
    CHECK(session.transactions().isActive());
    REQUIRE(session.transactions().rollback());
}

TEST_CASE("editor.session.tracked_target_unload_and_coordinator_teardown_cancel_gestures") {
    TrackedTarget        target;
    CaptureTool          tool;
    EditorCommandService commands;
    EditorSession        session;
    REQUIRE(session.addTool(&tool));
    REQUIRE(session.activateTool("capture"));
    using Phase = EditorPointerEvent::Phase;
    {
        EditorTargetCoordinator coordinator(commands);
        REQUIRE(coordinator.registerTarget(target).ok());
        REQUIRE(coordinator.bind(session, target.targetId()).ok());
        REQUIRE(session.dispatchPointer(pointer(Phase::Down, 1)).capturePointer);
        REQUIRE(coordinator.unregisterTarget(target.targetId()).ok());
        CHECK(session.target() == nullptr);
        CHECK(!session.hasPointerCapture());
        CHECK(tool.cancellations == 0);
        session.update(0.f);
        CHECK(tool.cancellations == 1);

        REQUIRE(coordinator.registerTarget(target).ok());
        REQUIRE(coordinator.bind(session, target.targetId()).ok());
        REQUIRE(session.dispatchPointer(pointer(Phase::Down, 2)).capturePointer);
    }
    CHECK(!session.hasPointerCapture());
    CHECK(session.target() == nullptr);
    session.update(0.f);
    CHECK(tool.cancellations == 2);
    CHECK(tool.cancellationsWithTarget == 0);
}
