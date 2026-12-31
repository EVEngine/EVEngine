#include "graphics/editor/GraphicsEditorModule.h"

#include "common/Exception.h"
#include "common/SquirrelOwnership.h"
#include "graphics/editor/ReflectionProbeVisualizer.h"

#include <simplesquirrel/simplesquirrel.hpp>

#include <functional>
#include <utility>

namespace eve::graphics_editor {

Module_IMPL(GraphicsEditorModule, new GraphicsEditorModule());

std::unique_ptr<editor::ReflectionProbeVisualizer> GraphicsEditorModule::newReflectionProbeVisualizer(
    graphics::ReflectionProbeCapture* probe) const {
    return std::make_unique<editor::ReflectionProbeVisualizer>(probe);
}

void GraphicsEditorModule::expose(ssq::Table& table) {
    auto visualizer = table.addClass<editor::ReflectionProbeVisualizer>(
        "ReflectionProbeVisualizer",
        std::function<editor::ReflectionProbeVisualizer*()>([]() -> editor::ReflectionProbeVisualizer* {
            throw Exception("Use GraphicsEditorModule.createReflectionProbeVisualizer");
        }),
        true);
    visualizer.addFunc("setExtents", &editor::ReflectionProbeVisualizer::setExtents);
    visualizer.addFunc("getLineCount", &editor::ReflectionProbeVisualizer::getLineCount);
    visualizer.addFunc("getLineStart", &editor::ReflectionProbeVisualizer::getLineStart);
    visualizer.addFunc("getLineEnd", &editor::ReflectionProbeVisualizer::getLineEnd);
    visualizer.addFunc("getColorR", &editor::ReflectionProbeVisualizer::getColorR);
    visualizer.addFunc("getColorG", &editor::ReflectionProbeVisualizer::getColorG);
    visualizer.addFunc("getColorB", &editor::ReflectionProbeVisualizer::getColorB);
    visualizer.addFunc("getCenterX", &editor::ReflectionProbeVisualizer::getCenterX);
    visualizer.addFunc("getCenterY", &editor::ReflectionProbeVisualizer::getCenterY);
    visualizer.addFunc("getCenterZ", &editor::ReflectionProbeVisualizer::getCenterZ);
    visualizer.addFunc("getStatusLabel", &editor::ReflectionProbeVisualizer::getStatusLabel);

    auto module = table.addClass(name, GraphicsEditorModule::create, false);
    expose(module);
}

void GraphicsEditorModule::expose(ssq::Class& cls) {
    const auto vm = cls.getHandle();
    cls.addFunc("createReflectionProbeVisualizer",
                [vm](GraphicsEditorModule* self, graphics::ReflectionProbeCapture* probe) {
                    auto owned = script::makeOwnedSquirrelInstance(vm, self->newReflectionProbeVisualizer(probe));
                    if (!owned.ok()) throw Exception("Could not create reflection probe visualizer");
                    return std::move(owned).takeValue();
                });
}

}  // namespace eve::graphics_editor
