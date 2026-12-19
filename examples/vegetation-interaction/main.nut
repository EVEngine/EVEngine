persist vegetationRuntime = null
persist vegetationSource = null
persist vegetationHandle = null
persist vegetationCamera = null
persist vegetationObjects = []
persist vegetationMaterials = []
persist vegetationPlayer = null
persist vegetationX = 0.0
persist vegetationZ = 0.0
persist vegetationWind = true
persist vegetationContact = true
persist vegetationAuto = true
persist vegetationKeys = {}

function checked(result) {
    if (!result.ok) throw result.status.summary;
    return "value" in result ? result.value : null;
}
function vegetationDown(key) {
    return (key in vegetationKeys && vegetationKeys[key]) || keyboard.isDown(key);
}
function vegetationKeyPress() {
    asyncOnEvent("keypressed").then(function(name) {
        local key=name.tolower(); vegetationKeys[key] <- true;
        if (key=="f") vegetationWind=!vegetationWind;
        if (key=="i") vegetationContact=!vegetationContact;
        if (key=="space") vegetationAuto=!vegetationAuto;
        print("VEGETATION_STATE wind="+vegetationWind+" contact="+vegetationContact+" auto="+vegetationAuto);
        vegetationKeyPress();
    });
}
function vegetationKeyRelease() {
    asyncOnEvent("keyreleased").then(function(name) {
        vegetationKeys[name.tolower()] <- false;
        vegetationKeyRelease();
    });
}
function batch() { return {pos=[], nrm=[], uv=[], indices=[], factors=[]}; }
// Authored rest weights: fixed root, flexible branch tips, flutter only on leaf/grass tips.
function ribbon(b, x, z, y, h, width, lean, branch, flutter, variation) {
    local start = b.pos.len() / 3;
    for (local row=0; row<=6; row+=1) {
        local t = row / 6.0;
        for (local side=0; side<2; side+=1) {
            b.pos.extend([x+lean*t+(side-0.5)*width*(1.0-0.8*t),y+h*t,z]);
            b.nrm.extend([0.0,0.0,1.0]); b.uv.extend([side.tofloat(),t]);
            b.factors.extend([x,0.0,z,t*t,branch*t,flutter*t,variation,y+h,width]);
        }
        if (row<6) {
            local i=start+row*2;
            b.indices.extend([i,i+1,i+3,i,i+3,i+2]);
        }
    }
}
function plantBatch(b, r, g, blue) {
    local mesh=gfx.newMeshFromArrays(b.pos,b.nrm,b.uv,b.pos.len()/3,b.indices,b.indices.len());
    checked(gfx.setVegetationMeshFactors(mesh,b.factors));
    local material=gfx.newMaterial(); material.setDoubleSided(true); material.setShadingModel("unlit");
    material.setTint(r,g,blue,1.0); material.setRoughness(0.9);
    checked(vegetationRuntime.prepareFrame(gfx,material));
    vegetationMaterials.push(material);
    local entity=eve.Renderable3D(); entity.setMesh(mesh); entity.setMaterial(material);
    entity.setTint(r,g,blue,1.0); entity.setRoughness(0.9); vegetationObjects.push(entity);
}
eve_init = function() {
    local control=gfx.getRenderControl();
    if (!control.setLightingMode("forwardPlus")) throw "vegetation example requires Forward+ lighting";
    control.compile();
    if (vegetationRuntime != null) checked(vegetationRuntime.release());
    vegetationRuntime=checked(gfx.newVegetationRuntime());
    checked(vegetationRuntime.configure(0.0,0.5,0.0,8.0,2.0,8.0,64,64));
    vegetationObjects=[]; vegetationMaterials=[]; vegetationKeys={};
    vegetationKeyPress(); vegetationKeyRelease();
    vegetationCamera=eve.Camera3D(); vegetationCamera.setEye(7.0,6.0,11.0);
    vegetationCamera.setTarget(0.0,1.0,0.0); vegetationCamera.setAmbient(0.65,0.7,0.6);
    vegetationCamera.setActive(true);
    gfx.setBackgroundColor(0.12,0.19,0.22,1.0);
    gfx.setDirectionalLight(-0.5,-1.0,-0.4,1.6,1.5,1.25);
    local floor=eve.Renderable3D(); floor.setMesh(gfx.newMeshCube(1.0));
    floor.setScale(16.0,0.15,16.0); floor.setPosition(0.0,-0.12,0.0);
    floor.setTint(0.15,0.2,0.12,1.0); vegetationObjects.push(floor);
    local grass=batch(), shrubs=batch(), wood=batch(), leaves=batch();
    for (local row=0;row<14;row+=1) for (local col=0;col<18;col+=1) {
        local x=(col-8.5)*0.5, z=(row-6.5)*0.55;
        local v=((row*17+col*29)%100)/100.0;
        ribbon(grass,x,z,0.0,0.35+v*0.3,0.12,0.06,0.15,0.8,v);
    }
    for (local i=0;i<8;i+=1) {
        local x=(i%4-1.5)*1.5,z=(i/4)*3.0-1.5;
        ribbon(shrubs,x,z,0.0,1.1,0.4,0.25,0.65,0.5,i/8.0);
        ribbon(shrubs,x+0.2,z+0.1,0.0,0.8,0.3,-0.3,0.7,0.7,i/8.0);
    }
    foreach (x in [-4.5,4.5]) {
        ribbon(wood,x,-2.0,0.0,3.8,0.32,0.1,0.1,0.0,0.4);
        for (local i=0;i<5;i+=1) {
            local sign=i%2==0 ? -1.0 : 1.0;
            ribbon(wood,x,-2.0,1.4+i*0.35,0.9,0.13,sign*1.0,0.8,0.0,0.4);
            ribbon(leaves,x+sign*0.8,-1.98,2.0+i*0.3,0.7,0.8,sign*0.3,0.9,1.0,0.4);
        }
    }
    plantBatch(grass,0.3,0.62,0.13); plantBatch(shrubs,0.18,0.45,0.12);
    plantBatch(wood,0.38,0.22,0.1); plantBatch(leaves,0.29,0.55,0.13);
    vegetationPlayer=eve.Renderable3D(); vegetationPlayer.setMesh(gfx.newMeshSphere(16,12));
    vegetationPlayer.setScale(0.35,0.84,0.35); vegetationPlayer.setTint(0.95,0.47,0.12,1.0);
    vegetationObjects.push(vegetationPlayer);
    vegetationSource=eve.VegetationInteractor(); vegetationSource.radius=1.0; vegetationSource.height=2.2;
    vegetationHandle=checked(vegetationRuntime.registerInteractor(vegetationSource));
    print("VEGETATION_READY: WASD move | Space auto walk | F wind | I interaction");
};
eve_update = function(dt) {
    local vx=0.0,vz=0.0;
    if (vegetationDown("a")) vx-=2.5;
    if (vegetationDown("d")) vx+=2.5;
    if (vegetationDown("w")) vz-=2.5;
    if (vegetationDown("s")) vz+=2.5;
    if (vegetationAuto && vx==0.0 && vz==0.0) {
        local t=vegetationRuntime.getTime();
        local nx=math.polarY(3.0,t*0.6),nz=math.polarX(1.8,t*0.6);
        vx=math.polarX(1.8,t*0.6); vz=-math.polarY(1.08,t*0.6);
        vegetationX=nx; vegetationZ=nz;
    } else { vegetationX+=vx*dt; vegetationZ+=vz*dt; }
    vegetationPlayer.setPosition(vegetationX,0.85,vegetationZ);
    vegetationSource.setPosition(vegetationX,0.0,vegetationZ);
    vegetationSource.setVelocity(vx,0.0,vz); vegetationSource.strength=vegetationContact ? 1.0 : 0.0;
    checked(vegetationRuntime.updateInteractor(vegetationHandle,vegetationSource));
    checked(vegetationRuntime.setWind(1.0,0.3,vegetationWind ? 0.75 : 0.0));
    local remaining=dt;
    while (remaining>0.0) { local step=remaining>0.1 ? 0.1 : remaining; checked(vegetationRuntime.advance(step)); remaining-=step; }
    foreach (material in vegetationMaterials) checked(vegetationRuntime.prepareFrame(gfx,material));
};
eve_render = function() { gfx.clear(); gfx.render3D(); };
