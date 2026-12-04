#include "particles/graphics_editing/ParticleOffscreen.h"

namespace eve::particles_graphics_editing {

Result<OffscreenPreviewArtifact> ParticleOffscreenPreviewService::render(
    const ParticleOffscreenPreviewRequest& request) const {
    if (!previews_ || (!draw_ && !presenter_) || request.previewId.empty())
        return eve::editing::failed<OffscreenPreviewArtifact>(EditorStatus::Rejected,
            RuleId("editor.particles.offscreen-renderer"), "Particle preview requires identity, service and draw callback");
    ParticleGraphDomain domain;
    ParticleGraphCompileResult compiled = domain.compile(request.graph);
    if (compiled.status != EditorStatus::Applied) {
        return Result<OffscreenPreviewArtifact>::failure(
            eve::Status(compiled.status, compiled.diagnostics));
    }
    const auto estimate =
        ParticleGraphDomain::estimateCompiled(compiled, request.seconds, request.fixedStep, request.particleBudget, 0);
    if (estimate.status != EditorStatus::Applied) {
        return Result<OffscreenPreviewArtifact>::failure(
            eve::Status(estimate.status, estimate.diagnostics));
    }
    OffscreenPreviewRequest offscreen;
    offscreen.previewId = request.previewId; offscreen.sourceRevision = request.graph.revision;
    offscreen.width = request.width; offscreen.height = request.height;
    return previews_->render(offscreen, [&](graphics::Graphics* graphics, graphics::Canvas* canvas) {
        if (presenter_) return presenter_->draw(request, compiled, estimate, graphics, canvas);
        return draw_(compiled, estimate, graphics, canvas);
    });
}

}  // namespace eve::particles_graphics_editing
