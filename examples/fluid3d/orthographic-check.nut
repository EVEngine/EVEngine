// Opt-in check for the Fluid3D-compatible orthographic SSF projection.
function verifyVolumeFluidOrthographicProjection() {
    local defaults = fluids.volumeDefaults();
    if (!defaults.ok) throw defaults.status.summary;
    local created = fluids.newVolumeSimulator(defaults.value);
    if (!created.ok) throw created.status.summary;
    local solver = created.value;
    local emission = fluids.volumeEmissionDefaults();
    if (!emission.ok) throw emission.status.summary;
    local particle = clone emission.value.description.prototype;
    particle.position = [0.0, 1.0, 0.0];
    local emitted = solver.emit([particle]);
    if (!emitted.ok) throw emitted.status.summary;

    local surface = fluids.newSurfaceRenderer(64, 64);
    local configured = surface.configureProjection(true, 1.0);
    if (!configured.ok) throw configured.status.summary;
    surface.setCameraXYZ(0.0, 1.0, 3.0, 0.0, 1.0, 0.0, 45.0);
    surface.renderVolume(solver);
    if (!surface.usingGpu()) throw "Orthographic SSF did not use the GPU path";
    if (surface.configureProjection(true, 0.0).ok)
        throw "Invalid orthographic half size was accepted";
    return true;
}
