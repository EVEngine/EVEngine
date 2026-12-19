// Multi-domain EditorHost with a visible status view of the real mount state.
// Domains advertise EditorPackage; Host autoMount + exportMcp completes MCP.

persist hostWorld = {
    editor = null,
    host = null,
    action = null,
    voxel = null,
    status = "boot"
};

function boot() {
    if (hostWorld.editor != null) return;
    local editor = eve.Editor();
    local action = eve.ActionEditorModule();
    local voxel = eve.VoxelEditorModule();
    local host = editor.newHost("world", "World Host");
    local mounted = host.autoMount();
    if (mounted < 0) throw "EditorHost package mount failed";
    if (!host.exportMcp()) throw "EditorHost MCP export failed";
    local status = "Mounted packages: " + mounted + " | Panels: " + host.getPanelCount();
    ui.beginBuild();
    ui.beginWindow("EditorHost / World", "root");
    ui.text("Native editor package composition", "title");
    ui.separator("sep");
    ui.text(status, "status");
    ui.text("Action package: " + (host.isMounted("action_editor") ? "mounted" : "not mounted"), "action");
    ui.text("Voxel package: " + (host.isMounted("voxel_editor") ? "mounted" : "not mounted"), "voxel");
    ui.text("MCP scope: world. Domain panels are UI-neutral descriptors.", "scope");
    ui.end();
    if (!ui.mountBuildAs("world-status")) throw "World status window mount failed";
    if (!ui.select("world-status")) throw "World status window selection failed";
    ui.setHostOverlay(true);
    ui.setHostPos(24.0, 24.0, 0.0, 0.0);
    ui.setHostSize(760.0, 260.0);
    hostWorld = { editor = editor, host = host, action = action, voxel = voxel, status = status };
}

function eve_init() {
    boot();
}

function eve_render() {
    gfx.clear();
    ui.beginFrameAndRender();
}
