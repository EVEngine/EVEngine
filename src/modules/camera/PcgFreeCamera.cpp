#include "camera/PcgFreeCamera.h"
#include <algorithm>
#include <cmath>
#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <limits>
#include <simplesquirrel/simplesquirrel.hpp>
#include "common/SquirrelBinding.h"
#include "graphics/RenderSystem3D.h"
namespace eve::camera{namespace{bool finite(float v){return std::isfinite(v);}}
Result<void> PcgFreeCamera::configure(bool e,bool l,bool h,float look,float move,float sprint,bool scroll,float inc,float roll){if(!finite(look)||!finite(move)||!finite(sprint)||!finite(inc)||!finite(roll)||look<0||move<0||sprint<move||inc<0)return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,"invalid free-camera configuration","camera.pcgFree.configure"));enabled_=e;lockCursor_=l;holdRight_=h;lookSpeed_=look;moveSpeed_=move;sprintSpeed_=sprint;scrollIncrease_=scroll;increase_=inc;roll_=roll;if(!e)captured_=false;return Result<void>::success();}
Result<void> PcgFreeCamera::capture(graphics::Camera3D* camera) {
    if (!camera)
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "camera is required", "camera.pcgFree.capture"));
    const double dx     = static_cast<double>(camera->getTargetX()) - camera->getEyeX();
    const double dy     = static_cast<double>(camera->getTargetY()) - camera->getEyeY();
    const double dz     = static_cast<double>(camera->getTargetZ()) - camera->getEyeZ();
    const double length = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (!std::isfinite(length) || length <= 1e-6)
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "camera direction is degenerate", "camera.pcgFree.capture"));
    yaw_      = static_cast<float>(glm::degrees(std::atan2(dx, dz)));
    pitch_    = static_cast<float>(glm::degrees(std::asin(std::clamp(dy / length, -1.0, 1.0))));
    captured_ = enabled_;
    return Result<void>::success();
}
Result<void> PcgFreeCamera::setRoll(float r){if(!finite(r))return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,"roll must be finite","camera.pcgFree.roll"));roll_=r;return Result<void>::success();}
Result<void> PcgFreeCamera::update(graphics::Camera3D* camera, const PcgFreeCameraInput& input, float dt) {
    if (!camera)
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "camera is required", "camera.pcgFree.update"));
    if (!enabled_ || !input.focused || (holdRight_ ? input.rightReleased : input.escapePressed)) {
        captured_ = false;
        return Result<void>::success();
    }
    if (!finite(dt) || dt < 0 || !finite(input.mouseX) || !finite(input.mouseY) || !finite(input.scroll) ||
        !finite(input.forward) || !finite(input.right) || !finite(input.up))
        return Result<void>::failure(Diagnostic::error(
            DiagnosticCode::InvalidArgument, "free-camera input and dt must be finite", "camera.pcgFree.update"));

    if (!captured_ && (holdRight_ ? input.rightPressed : input.leftPressed)) {
        auto captured = capture(camera);
        if (!captured) return captured;
    }
    if (!captured_) return Result<void>::success();

    const auto fitsFloat = [](double value) {
        return std::isfinite(value) && std::abs(value) <= std::numeric_limits<float>::max();
    };
    const double sprintSpeed = scrollIncrease_
                                   ? std::max(static_cast<double>(moveSpeed_),
                                              sprintSpeed_ + static_cast<double>(input.scroll) / 500.0 * increase_)
                                   : sprintSpeed_;
    if (!fitsFloat(sprintSpeed))
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "free-camera speed overflow", "camera.pcgFree.update"));
    const double     yaw   = std::fmod(yaw_ + static_cast<double>(lookSpeed_) * input.mouseX / 20.0, 360.0);
    const double     pitch = std::fmod(pitch_ - static_cast<double>(lookSpeed_) * input.mouseY / 10.0, 360.0);
    const double     y = glm::radians(yaw), p = glm::radians(pitch);
    const double     roll = glm::radians(std::fmod(static_cast<double>(roll_), 360.0));
    const glm::dvec3 forward(std::cos(p) * std::sin(y), std::sin(p), std::cos(p) * std::cos(y));
    const double     rightSign = std::copysign(1.0, std::cos(p));
    const glm::dvec3 right(-rightSign * std::cos(y), 0.0, rightSign * std::sin(y));
    const glm::dvec3 baseUp      = glm::cross(right, forward);
    const glm::dvec3 up          = baseUp * std::cos(roll) + right * std::sin(roll);
    const glm::dvec3 rolledRight = right * std::cos(roll) - baseUp * std::sin(roll);
    const double     speed       = static_cast<double>(dt) * (input.sprint ? sprintSpeed : moveSpeed_);
    glm::dvec3       eye(camera->getEyeX(), camera->getEyeY(), camera->getEyeZ());
    eye += speed * (forward * static_cast<double>(input.forward) + rolledRight * static_cast<double>(input.right) +
                    glm::dvec3(0.0, input.up, 0.0));
    const auto target = eye + forward * 100.0;
    for (int axis = 0; axis < 3; ++axis)
        if (!fitsFloat(eye[axis]) || !fitsFloat(target[axis]))
            return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument, "free-camera pose overflow",
                                                           "camera.pcgFree.update"));
    yaw_         = static_cast<float>(yaw);
    pitch_       = static_cast<float>(pitch);
    sprintSpeed_ = static_cast<float>(sprintSpeed);
    camera->setEye(static_cast<float>(eye.x), static_cast<float>(eye.y), static_cast<float>(eye.z));
    camera->setTarget(static_cast<float>(target.x), static_cast<float>(target.y), static_cast<float>(target.z));
    camera->setUp(static_cast<float>(up.x), static_cast<float>(up.y), static_cast<float>(up.z));
    return Result<void>::success();
}
void exposePcgFreeCameraBindings(ssq::Table&t){auto in=t.addClass("PcgFreeCameraInput",ssq::Class::Ctor<PcgFreeCameraInput()>());in.addVar("mouseX",&PcgFreeCameraInput::mouseX);in.addVar("mouseY",&PcgFreeCameraInput::mouseY);in.addVar("scroll",&PcgFreeCameraInput::scroll);in.addVar("forward",&PcgFreeCameraInput::forward);in.addVar("right",&PcgFreeCameraInput::right);in.addVar("up",&PcgFreeCameraInput::up);in.addVar("sprint",&PcgFreeCameraInput::sprint);in.addVar("rightPressed",&PcgFreeCameraInput::rightPressed);in.addVar("rightReleased",&PcgFreeCameraInput::rightReleased);in.addVar("leftPressed",&PcgFreeCameraInput::leftPressed);in.addVar("escapePressed",&PcgFreeCameraInput::escapePressed);in.addVar("focused",&PcgFreeCameraInput::focused);auto m=t.addClass("PcgFreeCamera",ssq::Class::Ctor<PcgFreeCamera()>());auto vm=t.getHandle();m.addFunc("configure",[vm](PcgFreeCamera*s,bool e,bool l,bool h,float a,float b,float c,bool d,float f,float r){return eve::script::projectResult(vm,s->configure(e,l,h,a,b,c,d,f,r));});m.addFunc("capture",[vm](PcgFreeCamera*s,graphics::Camera3D*c){return eve::script::projectResult(vm,s->capture(c));});m.addFunc("release",[](PcgFreeCamera*s){s->release();});m.addFunc("update",[vm](PcgFreeCamera*s,graphics::Camera3D*c,const PcgFreeCameraInput*i,float dt){return eve::script::projectResult(vm,i?s->update(c,*i,dt):Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,"input is required","camera.pcgFree.update")));});m.addFunc("setRoll",[vm](PcgFreeCamera*s,float r){return eve::script::projectResult(vm,s->setRoll(r));});m.addFunc("getCaptured",[](const PcgFreeCamera*s){return s->getCaptured();});m.addFunc("getSprintSpeed",[](const PcgFreeCamera*s){return s->getSprintSpeed();});m.addFunc("getYaw",[](const PcgFreeCamera*s){return s->getYaw();});m.addFunc("getPitch",[](const PcgFreeCamera*s){return s->getPitch();});m.addFunc("getRoll",[](const PcgFreeCamera*s){return s->getRoll();});}
}  // namespace eve::camera
