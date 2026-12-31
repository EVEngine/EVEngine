// Opt-in check for Fluid3D's independent generateReflection setting.
function verifyReflectionToggle() {
    local localSurface = fluids.newSurfaceRenderer(64, 64);
    local material = localSurface.configureMaterial(false, 0.0, 0.0, 0.0, 0.85, 1.0);
    if (!material.ok) throw material.status.summary;
    local disabled = localSurface.configureReflection(false);
    if (!disabled.ok) throw disabled.status.summary;
    local enabled = localSurface.configureReflection(true);
    if (!enabled.ok) throw enabled.status.summary;
    return "VOLUME_REFLECTION_TOGGLE_PASS";
}
