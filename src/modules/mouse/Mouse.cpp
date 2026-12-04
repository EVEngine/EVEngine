#include "mouse/Mouse.h"
#include <simplesquirrel/simplesquirrel.hpp>
#include <vector>
#include "common/SquirrelBinding.h"
#include "mouse/sdl/Mouse.h"

namespace eve::mouse {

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
    cls.addFunc("getWheelX", &Mouse::getWheelX);
    cls.addFunc("getWheelY", &Mouse::getWheelY);
    cls.addFunc("setX", [](Mouse *m, float x) { if (m) m->setX(x); });
    cls.addFunc("setY", [](Mouse *m, float y) { if (m) m->setY(y); });
    cls.addFunc("setPosition", [](Mouse *m, float x, float y) { if (m) m->setPosition(x, y); });
    cls.addFunc("isDown", [](Mouse *m, int button) -> bool {
        if (!m) return false;
        return m->isDown(std::vector<int>{button});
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
