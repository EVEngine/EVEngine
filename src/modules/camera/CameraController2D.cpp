#include "camera/CameraController2D.h"

#include "graphics/CameraPixel.h"
#include "graphics/RenderSystem.h"

#include <glm/common.hpp>
#include <glm/vector_relational.hpp>
#include <simplesquirrel/simplesquirrel.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace eve::camera {

void CameraController2D::setCamera(graphics::Camera2D* camera) { camera_ = camera; }

Result<void> CameraController2D::setTarget(float x, float y) {
    if (!std::isfinite(x) || !std::isfinite(y))
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "Camera target coordinates must be finite", "camera.setTarget"));
    target_ = {x, y};
    return Result<void>::success();
}

Result<void> CameraController2D::setDragZone(float x, float y) {
    if (!(x >= 0.f && x <= 1.f && y >= 0.f && y <= 1.f))
        return Result<void>::failure(Diagnostic::error(
            DiagnosticCode::InvalidArgument, "Drag-zone extents must be within zero and one", "camera.setDragZone"));
    drag_ = {x, y};
    return Result<void>::success();
}

Result<void> CameraController2D::setDamping(float damping) {
    if (!std::isfinite(damping) || damping < 0.f)
        return Result<void>::failure(Diagnostic::error(
            DiagnosticCode::InvalidArgument, "Camera damping must be finite and nonnegative", "camera.setDamping"));
    damping_ = damping;
    return Result<void>::success();
}

namespace {
bool validBounds(float minX, float minY, float maxX, float maxY) {
    return std::isfinite(minX) && std::isfinite(minY) && std::isfinite(maxX) && std::isfinite(maxY) && minX < maxX &&
           minY < maxY;
}
}  // namespace

Result<void> CameraController2D::setBounds(float minX, float minY, float maxX, float maxY) {
    if (!validBounds(minX, minY, maxX, maxY))
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "Invalid camera bounds", "camera.setBounds"));
    min_     = {minX, minY};
    max_     = {maxX, maxY};
    bounded_ = true;
    return Result<void>::success();
}

void CameraController2D::clearBounds() { bounded_ = false; }

Result<void> CameraController2D::setRoom(const std::string& id, int priority, float minX, float minY, float maxX,
                                         float maxY) {
    if (id.empty() || !validBounds(minX, minY, maxX, maxY))
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "Invalid camera room identifier or bounds", "camera.setRoom"));
    Room       room{id, priority, {minX, minY}, {maxX, maxY}};
    const auto existing = std::find_if(rooms_.begin(), rooms_.end(), [&](const Room& other) { return other.id == id; });
    if (existing == rooms_.end())
        rooms_.push_back(std::move(room));
    else
        *existing = std::move(room);
    return Result<void>::success();
}

Result<void> CameraController2D::removeRoom(const std::string& id) {
    if (std::erase_if(rooms_, [&](const Room& room) { return room.id == id; }) == 0)
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::NotFound, "Camera room does not exist", "camera.removeRoom"));
    return Result<void>::success();
}

Result<void> CameraController2D::setRoomExitMargin(float distance) {
    if (!std::isfinite(distance) || distance < 0.f)
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "Room exit margin must be finite and nonnegative",
                                                       "camera.setRoomExitMargin"));
    roomExitMargin_ = distance;
    return Result<void>::success();
}

std::string CameraController2D::getActiveRoom() const { return activeRoom_; }

const CameraController2D::Room* CameraController2D::selectRoom() const {
    const Room* best = nullptr;
    for (const auto& room : rooms_) {
        const bool  active = room.id == activeRoom_;
        const float margin = active ? roomExitMargin_ : 0.f;
        if (!glm::all(glm::greaterThanEqual(target_, room.min - margin)) ||
            !glm::all(glm::lessThanEqual(target_, room.max + margin)))
            continue;
        if (!best || room.priority > best->priority || (active && room.priority == best->priority)) best = &room;
    }
    return best;
}

Result<void> CameraController2D::update(float dt, int width, int height) { return apply(width, height, dt, false); }

Result<void> CameraController2D::snap(int width, int height) { return apply(width, height, 0.f, true); }

Result<void> CameraController2D::apply(int width, int height, float dt, bool centerTarget) {
    if (!camera_ || width <= 0 || height <= 0 || !std::isfinite(dt) || dt < 0.f)
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "Invalid camera binding, viewport dimensions, or delta time",
                                                       "camera.apply"));
    float zoom = camera_->getZoom();
    if (camera_->getPixelPerfect()) {
        zoom = graphics::computePixelPerfectScale(camera_->getPixelsPerUnit(), camera_->getPixelRefWidth(),
                                                  camera_->getPixelRefHeight(), width, height)
                   .zoom2D;
    }
    if (!std::isfinite(zoom) || zoom <= 0.f)
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "Camera zoom must be finite and positive", "camera.camera2d"));

    const glm::vec2 halfViewport = glm::vec2(width, height) / (2.f * zoom);
    const glm::vec2 current(camera_->getX(), camera_->getY());
    glm::vec2       center = target_;
    if (!centerTarget) {
        const glm::vec2 delta      = target_ - current;
        const glm::vec2 dragExtent = halfViewport * drag_;
        const float     response   = damping_ > 0.f ? -std::expm1(-damping_ * dt) : 1.f;
        center                     = current + (delta - glm::clamp(delta, -dragExtent, dragExtent)) * response;
    }
    const auto* room = selectRoom();
    activeRoom_      = room ? room->id : std::string{};
    if (bounded_ || room) {
        const glm::vec2 minimum  = room ? room->min : min_;
        const glm::vec2 maximum  = room ? room->max : max_;
        const glm::vec2 midpoint = minimum * .5f + maximum * .5f;
        center =
            glm::clamp(center, glm::min(minimum + halfViewport, midpoint), glm::max(maximum - halfViewport, midpoint));
    }
    camera_->setPosition(center.x, center.y);
    return Result<void>::success();
}

void CameraController2D::expose(ssq::Table& table) {
    auto controller = table.addClass<CameraController2D>(
        "CameraController2D", std::function<CameraController2D*()>([] { return new CameraController2D; }), true);
    controller.addFunc("setCamera", &CameraController2D::setCamera);
    controller.addFunc("setTarget",
                       [](CameraController2D* self, float x, float y) { return self->setTarget(x, y).ok(); });
    controller.addFunc("setDragZone",
                       [](CameraController2D* self, float x, float y) { return self->setDragZone(x, y).ok(); });
    controller.addFunc("setDamping",
                       [](CameraController2D* self, float damping) { return self->setDamping(damping).ok(); });
    controller.addFunc("setBounds", [](CameraController2D* self, float minX, float minY, float maxX, float maxY) {
        return self->setBounds(minX, minY, maxX, maxY).ok();
    });
    controller.addFunc("clearBounds", &CameraController2D::clearBounds);
    controller.addFunc(
        "setRoom", [](CameraController2D* self, const std::string& id, int priority, float minX, float minY, float maxX,
                      float maxY) { return self->setRoom(id, priority, minX, minY, maxX, maxY).ok(); });
    controller.addFunc("removeRoom",
                       [](CameraController2D* self, const std::string& id) { return self->removeRoom(id).ok(); });
    controller.addFunc("setRoomExitMargin",
                       [](CameraController2D* self, float distance) { return self->setRoomExitMargin(distance).ok(); });
    controller.addFunc("getActiveRoom", &CameraController2D::getActiveRoom);
    controller.addFunc("update", [](CameraController2D* self, float dt, int width, int height) {
        return self->update(dt, width, height).ok();
    });
    controller.addFunc("snap",
                       [](CameraController2D* self, int width, int height) { return self->snap(width, height).ok(); });
}

}  // namespace eve::camera
