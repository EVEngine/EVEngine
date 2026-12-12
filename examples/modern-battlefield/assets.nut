import { buildArtilleryPosition } from "./models/artillery-position.nut"
import { buildMachineGunPosition } from "./models/machine-gun-position.nut"
import { buildBunker } from "./models/bunker.nut"
import { buildMedicalBox } from "./models/medical-box.nut"
import { buildAmmunitionBox } from "./models/ammunition-box.nut"
import { buildConcretePost } from "./models/concrete-post.nut"
import { buildBarbedWire } from "./models/barbed-wire.nut"
import { buildHedgehog } from "./models/hedgehog.nut"
import { buildWoodenCrate } from "./models/wooden-crate.nut"
import { buildSandbags } from "./models/sandbags.nut"
import { buildMediumFighter } from "./models/medium-fighter.nut"
import { buildBomber } from "./models/bomber.nut"
import { buildAttackAircraft } from "./models/attack-aircraft.nut"
import { buildHelicopter } from "./models/helicopter.nut"
import { buildMachineGun } from "./models/machine-gun.nut"
import { buildArmoredCar } from "./models/armored-car.nut"
import { buildTankDestroyer } from "./models/tank-destroyer.nut"
import { buildSelfPropelledMortar } from "./models/self-propelled-mortar.nut"
import { buildSelfPropelledArtillery } from "./models/self-propelled-artillery.nut"
import { buildHeavyHowitzer } from "./models/heavy-howitzer.nut"
import { buildHowitzer } from "./models/howitzer.nut"
import { buildMortar } from "./models/mortar.nut"
import { buildAntiTankGun } from "./models/anti-tank-gun.nut"
import { newWorkshop, poseDetailed } from "./models/workshop.nut"
import { buildTank } from "./models/tank.nut"
// Original procedural assets. Metres; +Y up, +Z forward; radians.
// Renderables and meshes are retained by the library and each returned instance.
local cube=null, ball=null;
export function initAssets() {
    cube=gfx.newMeshCube(1.0); ball=gfx.newMeshSphere(10,6);
}
local function makeShape(x,y,z,sx,sy,sz,c,round=false,unlit=false) {
    local e=eve.Renderable3D(); e.setMesh(round?ball:cube);
    e.setPosition(x.tofloat(),y.tofloat(),z.tofloat());
    e.setScale(sx.tofloat(),sy.tofloat(),sz.tofloat());
    e.setTint(c[0].tofloat(),c[1].tofloat(),c[2].tofloat(),1.0);
    e.setReceiveLight(!unlit); e.setRoughness(0.88);
    return e;
}
export function shape(x,y,z,sx,sy,sz,c,round=false,unlit=false) {
    return makeShape(x,y,z,sx,sy,sz,c,round,unlit);
}
local builders = {
    ["anti-tank-gun"] = buildAntiTankGun,
    ["mortar"] = buildMortar,
    ["howitzer"] = buildHowitzer,
    ["heavy-howitzer"] = buildHeavyHowitzer,
    ["self-propelled-artillery"] = buildSelfPropelledArtillery,
    ["self-propelled-mortar"] = buildSelfPropelledMortar,
    ["tank-destroyer"] = buildTankDestroyer,
    ["armored-car"] = buildArmoredCar,
    ["machine-gun"] = buildMachineGun,
    ["helicopter"] = buildHelicopter,
    ["attack-aircraft"] = buildAttackAircraft,
    ["bomber"] = buildBomber,
    ["medium-fighter"] = buildMediumFighter,
    ["tank"] = buildTank,
    ["wooden-crate"] = buildWoodenCrate,
    ["hedgehog"] = buildHedgehog,
    ["barbed-wire"] = buildBarbedWire,
    ["concrete-post"] = buildConcretePost,
    ["ammunition-box"] = buildAmmunitionBox,
    ["medical-box"] = buildMedicalBox,
    ["bunker"] = buildBunker,
    ["machine-gun-position"] = buildMachineGunPosition,
    ["artillery-position"] = buildArtilleryPosition,
    ["sandbags"] = buildSandbags,
};
// Factory ids are documented in README.md. Unknown ids fail visibly.
local function makeBattlefieldModel(kind,x,y,z) {
    if (!(kind in builders)) throw "Unknown battlefield asset: "+kind;
    local a={kind=kind,x=x,y=y,z=z,yaw=0.0,turret=0.0,elevation=0.15,
        rotor=0.0,recoil=0.0,gunY=1.55,gunZ=0.0,barrel=2.6,
        armed=false,air=false};
    local workshop = newWorkshop(a);
    builders[kind](workshop, a);
    a.rig <- workshop.finishModel();
    return a;
}
// Canonical factory name avoids collisions with engine binding names in static analysis.
export function createBattlefieldModel(kind,x,y,z) { return makeBattlefieldModel(kind,x,y,z); }
// Compatibility entry point for the initial version of this example.
export function createAsset(kind,x,y,z) { return makeBattlefieldModel(kind,x,y,z); }
// Body yaw -> independent turret yaw -> elevating/recoiling barrel.
// No mesh regeneration, resource I/O or string-based engine lookup per frame.
export function poseAsset(a) { poseDetailed(a); }
