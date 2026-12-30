#include "mouse/Mouse.h"
#include <simplesquirrel/simplesquirrel.hpp>
#include <utility>
#include <vector>
#include "common/MouseButtonId.h"
#include "common/SquirrelBinding.h"
#include "mouse/sdl/Mouse.h"

namespace eve::mouse {

namespace {
int scriptButton(const ssq::Object &value) {
    if (value.getType() == ssq::Type::INTEGER) {
        const auto button = value.toInt();
        if (!std::in_range<int>(button)) throw ssq::TypeException("mouse button integer is outside the int range");
        return static_cast<int>(button);
    }
    if (value.getType() == ssq::Type::STRING) {
        if (const auto *id = input::findMouseButton(value.toString())) return id->script;
    }
    throw ssq::TypeException("expected mouse button left, right, middle, x1, x2 or an integer");
}
}  // namespace

Module_IMPL(Mouse, new sdl::Mouse());

Mouse::~Mouse() {}


void Mouse::expose(ssq::Table& table) {
    auto cls = table.addClass(name, Mouse::create, false);
    expose(cls);
}

void Mouse::expose(ssq::Class& cls) {
    cls.addFunc("getName", &Mouse::getName);
    // Bind as float: SSQ/Squirrel treat C++ double as userdata, which breaks script arith.
    cls.addFunc("getX", [](Mouse *m) -> float { return m ? float(m->getX()) : 0.f; });
    cls.addFunc("getY", [](Mouse *m) -> float { return m ? float(m->getY()) : 0.f; });
    cls.addFunc("pressCount", [](Mouse *m, const ssq::Object &button) { return m->pressCount(scriptButton(button)); });
    cls.addFunc("clearPressCounts", &Mouse::clearPressCounts);
    cls.addFunc("getWheelX", &Mouse::getWheelX);
    cls.addFunc("getWheelY", &Mouse::getWheelY);
    cls.addFunc("setX", [](Mouse *m, float x) { if (m) m->setX(x); });
    cls.addFunc("setY", [](Mouse *m, float y) { if (m) m->setY(y); });
    cls.addFunc("setPosition", [](Mouse *m, float x, float y) { if (m) m->setPosition(x, y); });
    cls.addFunc("isDown", [](Mouse *m, const ssq::Object &button) -> bool {
        if (!m) return false;
        return m->isDown(std::vector<int>{scriptButton(button)});
    });
    cls.addFunc("setVisible", &Mouse::setVisible);
    cls.addFunc("isVisible", &Mouse::isVisible);
    cls.addFunc("setGrabbed", &Mouse::setGrabbed);
    cls.addFunc("isGrabbed", &Mouse::isGrabbed);
    cls.addFunc("setRelativeMode", [vm = cls.getHandle()](Mouse *mouse, bool relative) {
        if (!mouse)
            return script::projectResult(
                vm, Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument, "Mouse is unavailable",
                                                            "mouse.relative-mode")));
        return script::projectResult(vm, mouse->setRelativeMode(relative));
    });
    cls.addFunc("getRelativeMode", &Mouse::getRelativeMode);
    cls.addFunc("getMovementX", [](Mouse *m) -> float { return m ? float(m->getMovementX()) : 0.f; });
    cls.addFunc("getMovementY", [](Mouse *m) -> float { return m ? float(m->getMovementY()) : 0.f; });
}

}  // namespace eve::mouse
