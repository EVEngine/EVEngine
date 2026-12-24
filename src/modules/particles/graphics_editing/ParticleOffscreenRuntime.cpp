#include "particles/graphics_editing/ParticleOffscreen.h"

#include "graphics/Canvas.h"
#include "particles/ParticleEmitter.h"
#include "particles/ParticleSystem.h"

#include <cmath>
#include <memory>

namespace eve::particles_graphics_editing {
namespace {
const EditorValue* field(const EditorValue& value, const char* key) {
    const auto* object=value.getIf<EditorValue::Object>(); if(!object)return nullptr;
    auto found=object->find(key); return found==object->end()?nullptr:&found->second;
}
}

Result<void> ParticleEmitterOffscreenPresenter::draw(
    const ParticleOffscreenPreviewRequest& request, const ParticleGraphCompileResult& compiled,
    const ParticleGraphPreviewResult& estimate, graphics::Graphics* graphics,
    graphics::Canvas* canvas) {
    if (!graphics || !canvas || compiled.documentRevision != request.graph.revision ||
        estimate.documentRevision != request.graph.revision)
        return eve::editing::failed<void>(EditorStatus::Conflict, RuleId("editor.particles.preview-stale"), "Particle runtime preview requires current graph and graphics targets");
    const EditorValue* output=field(compiled.configuration,"output");
    const EditorValue* bufferValue=output?field(*output,"bufferSize"):nullptr;
    const auto* buffer=bufferValue?bufferValue->getIf<int64_t>():nullptr;
    if(!buffer||*buffer<1||*buffer>request.particleBudget)
        return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.particles.preview-buffer"), "Particle preview buffer is invalid or exceeds its budget");
    const auto release = [](particles::ParticleEmitter* value) { value->release(); };
    std::unique_ptr<particles::ParticleEmitter, decltype(release)> emitter(
        particles::ParticleEmitter::createEmitter(static_cast<int>(*buffer)), release);
    if (!emitter)
        return eve::editing::failed<void>(EditorStatus::Failed, RuleId("editor.particles.preview-emitter"),
                                          "Could not create an isolated particle emitter");
    auto applied=ParticleGraphRuntimeBuilder().apply(request.graph,emitter.get(),textures_);
    if(!applied.ok())return applied;
    emitter->setGpuSimulation(false);
    emitter->setAutoRandomSeed(false);
    emitter->setCanvas(canvas);
    emitter->setPosition(static_cast<float>(request.width) * 0.5f, static_cast<float>(request.height) * 0.5f);
    emitter->start();
    const int fullSteps=static_cast<int>(std::floor(estimate.simulatedSeconds/request.fixedStep));
    const double remainder=estimate.simulatedSeconds-static_cast<double>(fullSteps)*request.fixedStep;
    std::uint64_t tick=0;
    for(int i=0;i<fullSteps+(remainder>1e-12?1:0);++i){
        const double seconds=i<fullSteps?request.fixedStep:remainder;
        auto duration=eve::Duration::fromSeconds(seconds);
        if(!duration)return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.particles.preview-step"), "Particle preview fixed step is invalid");
        auto advanced = emitter->advance({eve::SimulationTick(++tick), duration.value()});
        if (!advanced) return advanced;
    }
    particles::ParticleRenderSystem::renderEmitter(graphics,emitter.get());
    return eve::editing::applied<void>();
}

}  // namespace eve::particles_graphics_editing
