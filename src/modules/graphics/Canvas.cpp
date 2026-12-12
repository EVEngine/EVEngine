#include "graphics/Canvas.h"
#include <exception>
#include <memory>
#include <simplesquirrel/simplesquirrel.hpp>
#include <utility>
#include "common/SquirrelBinding.h"
#include "common/SquirrelOwnership.h"
#include "graphics/CanvasScriptBindings.h"
#include "graphics/Texture.h"
#include "image/ImageData.h"

// Canvas.cpp


// CanvasScriptBindings.cpp
namespace eve::graphics {
void exposeCanvasScriptBindings(ssq::Table& table) {
    const auto vm = table.getHandle();
    auto cls = table.addClass<Canvas>("Canvas", std::function<Canvas*()>([]() -> Canvas* { return nullptr; }), true);
    cls.addFunc("getWidth", &Canvas::getWidth);
    cls.addFunc("getHeight", &Canvas::getHeight);
    cls.addFunc("getTexture", &Canvas::getTexture);
    cls.addFunc("newHDRImageData", &Canvas::newHDRImageData);
    // Synchronous owner-thread snapshot; script owns the resulting ImageData.
    cls.addFunc("readPixels", [vm](Canvas* self) {
        try {
            if (!self) throw std::runtime_error("canvas must not be null");
            std::unique_ptr<image::ImageData> pixels(self->newImageData());
            if (!pixels) throw std::runtime_error("canvas has no readable RGBA8 pixels");
            auto owned = eve::script::makeOwnedSquirrelInstance<image::ImageData>(vm, std::move(pixels));
            if (!owned.ok()) return eve::script::projectStatusResult(vm, owned.status());
            auto result = eve::script::projectStatusResult(vm, Status::success(), std::move(owned).takeValue());
            result.set("ownership", std::string("script-owned"));
            return result;
        } catch (const std::exception& error) {
            return eve::script::projectResult(vm, Result<void>::failure(Diagnostic::error(
                                                      DiagnosticCode::Failed, error.what(), "canvas.readPixels")));
        }
    });
}
}  // namespace eve::graphics
