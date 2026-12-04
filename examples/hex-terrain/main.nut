persist hexWorld = null
persist hexCamera = null
persist hexYaw = 0.72
persist hexPitch = 0.62
persist hexSeed = 20260825
persist hexTime = 0.0

function rebuildWorld(seed) {
    local paramsResult=procgen.newParams();
    if(!paramsResult.ok) throw "hex terrain parameters: "+paramsResult.status.summary;
    local p=paramsResult.value;
    p.setInt("width",38); p.setInt("height",28); p.setInt("seed",seed);
    p.setFloat("radius",0.62); p.setFloat("seaLevel",0.43);
    p.setFloat("heightScale",3.8); p.setInt("riverCount",6);
    p.setBool("decorations",true); p.setFloat("vegetationDensity",1.15);
    local meshResult=procgen.generateMesh("mesh.hexterrain",p,gfx);
    if(!meshResult.ok) throw "hex terrain: "+meshResult.status.summary;
    hexWorld.setMesh(meshResult.value);
    hexSeed=seed;
    print("hex-terrain generated seed="+hexSeed+"\n");
}

eve_init=function(){
    // Both stages ship as committed SPIR-V, so the example needs no runtime
    // compiler. Regenerate with
    //   glslc -o shaders/hex_terrain.vert.spv shaders/hex_terrain.vert
    //   glslc -o shaders/hex_terrain.frag.spv shaders/hex_terrain.frag
    local loaded=gfx.loadMeshShaderSpv("shaders/hex_terrain.vert.spv",
                                       "shaders/hex_terrain.frag.spv");
    if(!loaded.ok) throw "hex-terrain: shader unavailable: "+loaded.status.summary;
    if(hexWorld==null) {
        hexWorld=eve.Renderable3D();
        hexWorld.setTint(1.0,1.0,1.0,1.0);
        hexWorld.setCastShadow(true);
    }
    hexWorld.setShader(loaded.value);
    rebuildWorld(hexSeed);
    hexCamera=eve.Camera3D(); hexCamera.setFov(45.0); hexCamera.setAmbient(0.36,0.40,0.46);
    hexCamera.setClipPlanes(0.1, 180.0);
    hexCamera.setActive(true);
    gfx.setBackgroundColor(0.075,0.11,0.17,1.0);
    gfx.setDirectionalLight(-0.55,0.78,0.32,1.55,1.38,1.12);
};

eve_update=function(dt){
    hexTime+=dt;
    gfx.setCloudShadows(0.22,5.5,hexTime,0.35,0.38,0.56,0.65);
    if(key_just_pressed("r","R")) {
        try { rebuildWorld(procgen.randomSeed()); }
        catch (error) { print("hex-terrain retained current island: "+error+"\n"); }
    }
    hexYaw+=dt*0.045;
    local cx=17.2,cz=14.8,dist=54.0;
    hexCamera.setEye(cx+dist*cos(hexPitch)*sin(hexYaw),dist*sin(hexPitch)+7.0,
                     cz+dist*cos(hexPitch)*cos(hexYaw));
    hexCamera.setTarget(cx,0.8,cz);
};

eve_render=function(){gfx.clear();gfx.render3D();};
