#pragma once

#include "common/Export.h"
#include "common/Result.h"

#include <glm/vec2.hpp>

#include <string>
#include <vector>

namespace ssq {
class Table;
}

namespace eve::graphics {
class Camera2D;
}

namespace eve::camera {

/** @brief Smooth 2D camera follow with a screen-space drag zone and optional level bounds. */
class EVENGINE_API_WORLD CameraController2D {
public:
    /** @brief Bind an existing camera.
     * @ownership The camera is borrowed.
     * @lifetime The camera must remain valid until unbound or the controller is destroyed.
     */
    void setCamera(graphics::Camera2D* camera);
    /** @brief Set the world-space point to follow. */
    Result<void> setTarget(float x, float y);
    /** @brief Set the drag-zone half extents as fractions of the viewport half extents. */
    Result<void> setDragZone(float x, float y);
    /** @brief Set follow damping per second. Zero follows immediately. */
    Result<void> setDamping(float damping);
    /** @brief Confine the visible viewport to this world-space rectangle. */
    Result<void> setBounds(float minX, float minY, float maxX, float maxY);
    /** @brief Remove world bounds. */
    void clearBounds();
    /** @brief Assign viewport confinement while the target is inside a room. */
    Result<void> setRoom(const std::string& id, int priority, float minX, float minY, float maxX, float maxY);
    /** @brief Remove a room definition. */
    Result<void> removeRoom(const std::string& id);
    /** @brief Set the exit hysteresis in world units. Higher priority rooms still take over. */
    Result<void> setRoomExitMargin(float distance);
    /** @brief Return the active room identifier after camera evaluation. */
    std::string getActiveRoom() const;
    /** @brief Follow the target using the dimensions of the camera's drawable viewport. */
    Result<void> update(float dt, int width, int height);
    /** @brief Center on the target immediately, applying the current bounds. */
    Result<void> snap(int width, int height);

    /** @brief Register script bindings. */
    static void expose(ssq::Table& table);

private:
    struct Room {
        std::string id;
        int         priority;
        glm::vec2   min;
        glm::vec2   max;
    };

    /** @brief Find the eligible camera room.
     * @ownership Borrowed from this controller.
     * @lifetime Valid until the room collection changes or the controller is destroyed.
     */
    const Room*  selectRoom() const;
    Result<void> apply(int width, int height, float dt, bool centerTarget);

    graphics::Camera2D* camera_ = nullptr;
    glm::vec2           target_{0.f};
    glm::vec2           drag_{0.f};
    glm::vec2           min_{0.f};
    glm::vec2           max_{0.f};
    float               damping_ = 8.f;
    bool                bounded_ = false;
    std::vector<Room>   rooms_;
    std::string         activeRoom_;
    float               roomExitMargin_ = 0.f;
};

}  // namespace eve::camera
