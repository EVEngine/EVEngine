import { island_objects, island_boundary, generator_service_point } from "./island.nut"
local inventory=eve.Inventory()

local require_value = function(r, what) {
    if (!r.ok) throw "afterstorm: " + what + ": " + r.status.summary
    return r.value
}

local message = function(g, text, cue="click") {
    g.notice=text
    g.noticeTime=5.0
    g.cue=cue
}

export function new_game() {
    local service=generator_service_point()
    local world=physics.newWorld(0.0,0.0,true)
    local boundary=island_boundary()
    for(local i=0;i<boundary.len();i++) {
        local a=boundary[i], b=boundary[(i+1)%boundary.len()]
        local dx=(b[0]-a[0]).tofloat(), dy=(b[1]-a[1]).tofloat()
        local wall=world.newBody("static",(a[0]+b[0])*0.5,(a[1]+b[1])*0.5)
        wall.setAngle(atan2(dy,dx))
        wall.newRectangleFixture(sqrt(dx*dx+dy*dy)+8.0,12.0,0.0,0.0,0.0)
    }
    local objects=island_objects()
    local sensingWorld=require_value(sensing.newWorld(),"create sensing world")
    foreach(o in objects) {
        local sx=o.id==service.id ? service.point.x.tofloat() : o.x
        local sy=o.id==service.id ? service.point.y.tofloat() : o.y+12.0
        require_value(sensingWorld.upsert(o.id,sx,sy,"world","interactable",""),"register " + o.id)
        if(o.id=="workshop" || o.id=="generator" || o.id=="airship") {
            local body=world.newBody("static",o.x,o.y-25.0)
            body.newRectangleFixture(o.id=="workshop" ? 190.0 : (o.id=="airship" ? 150.0 : 85.0),48.0,0.0,0.0,0.0)
        }
    }
    local gate=world.newBody("static",905.0,490.0)
    gate.newRectangleFixture(24.0,80.0,0.0,0.0,0.0)
    local player=world.newBody("dynamic",300.0,710.0)
    player.newCircleFixture(12.0,1.0,0.0,0.0)
    player.setFixedRotation(true)
    player.setBullet(true)
    local bag=inventory.newBag(8)
    bag.setId("afterstorm.player")
    return {world=world, player=player, gate=gate, sensing=sensingWorld, objects=objects, bag=bag,
        phase="title", time=0.0, elapsed=0.0, accumulator=0.0, ax=0.0, ay=0.0,
        power=false, bridge=false, repaired=false, collected={}, valves=[0,0,0], valve=0,
        build=0.0, launch=0.0, direction=0, moving=false, near="", cue="",
        notice="The storm is over. The mail still has somewhere to go.", noticeTime=8.0,
        repairs=0, mistakes=0, muted=false, paused=false}
}

export function register_items() {
    local count=inventory.registerItemsFromJson(@"[
        {""id"":""copper"",""displayName"":""Copper coil"",""maxStack"":8},
        {""id"":""timber"",""displayName"":""Bridge timber"",""maxStack"":8},
        {""id"":""battery"",""displayName"":""Lift battery"",""maxStack"":1},
        {""id"":""mail"",""displayName"":""Lost mail"",""maxStack"":8}
    ]")
    if(count!=4) throw "afterstorm: item definitions were not registered"
}

local nearest = function(g) {
    local n=require_value(g.sensing.circle(g.player.getX(),g.player.getY(),78.0,
        "interactable","","","","",8),"nearby interaction query")
    for(local i=0;i<n;i++) {
        local candidate=g.sensing.resultAt(i)
        local id=candidate.getId()
        if(!(id in g.collected)) return id
    }
    return ""
}

local interact = function(g) {
    g.near=nearest(g)
    foreach(o in g.objects) {
        if(o.id!=g.near) continue
        if("item" in o) {
            if(g.bag.addItem(o.item,1)!=1) throw "afterstorm: bag rejected pickup"
            g.collected[o.id] <- true
            message(g,o.item=="mail" ? "A letter, still dry. Someone is waiting for this." :
                "Recovered: " + o.item + ".","pickup")
        } else if(o.id=="generator") {
            if(g.power) message(g,"The generator hums. The island has a heartbeat again.")
            else if(g.bag.countItem("copper")<2) message(g,"Two copper coils are missing. Search the salvage crates.","deny")
            else {g.phase="tuning";g.ax=0.0;g.ay=0.0;message(g,"Read the service plate. Match all three settings.")}
        } else if(o.id=="winch") {
            if(g.bridge) message(g,"Bridge secured. The far dock is open.")
            else if(!g.power) message(g,"The bridge winch needs power from the generator.","deny")
            else if(g.bag.countItem("timber")<2) message(g,"Two timber bundles will span the gap.","deny")
            else if(g.build<=0.0) {
                if(g.bag.removeItem("timber",2)!=2) throw "afterstorm: timber payment failed"
                g.build=2.5
                message(g,"The winch pulls the new deck across the clouds.","repair")
            }
        } else if(o.id=="workshop") {
            if(g.repaired) message(g,"Lift core restored. Return to the Skylark and depart.")
            else if(g.bag.countItem("battery")==0) message(g,"Mara's note: recover the lift battery from the far dock.")
            else if(!g.power) message(g,"The repair bench needs power.","deny")
            else {
                if(g.bag.removeItem("battery",1)!=1) throw "afterstorm: battery payment failed"
                g.repaired=true;g.repairs++
                message(g,"Lift core restored! The Skylark can fly again.","repair")
            }
        } else if(o.id=="airship") {
            if(!g.repaired) message(g,"A damaged lift core. Find the battery, then use the workshop.","deny")
            else {g.phase="launching";g.ax=0.0;g.ay=0.0;message(g,"Next stop: everyone who thought the mail was lost.","win")}
        }
        return
    }
    message(g,"Move closer to a crate, machine or workshop.","deny")
}

export function game_action(g,action) {
    if(action=="mute") {g.muted=!g.muted;return}
    if(action=="pause" && (g.phase=="explore" || g.phase=="tuning")) {g.paused=!g.paused;return}
    if(g.paused) return
    if(g.phase=="title") {if(action=="start") g.phase="explore";return}
    if(g.phase=="tuning") {
        if(action=="left") g.valve=(g.valve+2)%3
        if(action=="right") g.valve=(g.valve+1)%3
        if(action=="up") g.valves[g.valve]=(g.valves[g.valve]+1)%4
        if(action=="down") g.valves[g.valve]=(g.valves[g.valve]+3)%4
        if(action=="cancel") g.phase="explore"
        if(action=="interact") {
            if(g.valves[0]==2 && g.valves[1]==1 && g.valves[2]==3) {
                if(g.bag.removeItem("copper",2)!=2) throw "afterstorm: copper payment failed"
                g.power=true;g.repairs++;g.phase="explore"
                message(g,"Power restored. Warm lights return to the repair station.","repair")
            } else {g.mistakes++;message(g,"Pressure mismatch. No parts lost; adjust and try again.","deny")}
        }
        return
    }
    if(g.phase!="explore") return
    if(action=="left") {g.ax=-1.0;g.ay=0.0}
    if(action=="right") {g.ax=1.0;g.ay=0.0}
    if(action=="up") {g.ax=0.0;g.ay=-1.0}
    if(action=="down") {g.ax=0.0;g.ay=1.0}
    if(action=="stop") {g.ax=0.0;g.ay=0.0}
    if(action=="interact") interact(g)
}

export function update_game(g,dt) {
    g.time+=dt
    if(g.paused) return
    if(g.noticeTime>0.0) g.noticeTime-=dt
    if(g.phase=="launching") {
        g.launch+=dt
        if(g.launch>=7.0) g.phase="complete"
    }
    if(g.phase=="explore" || g.phase=="tuning") g.elapsed+=dt
    if(g.build>0.0) {
        g.build-=dt
        if(g.build<=0.0) {
            g.bridge=true;g.repairs++
            g.gate.setActive(false)
            message(g,"Bridge secured. Cross to the far dock.","repair")
        }
    }
    g.moving=g.phase=="explore" && (g.ax!=0.0 || g.ay!=0.0)
    if(g.moving) {
        if(g.ax<0) g.direction=1
        else if(g.ax>0) g.direction=2
        else if(g.ay<0) g.direction=3
        else g.direction=0
    }
    local length=sqrt(g.ax*g.ax+g.ay*g.ay)
    local speed=g.moving ? 180.0/(length>0.0 ? length : 1.0) : 0.0
    g.player.setLinearVelocity(g.ax*speed,g.ay*speed)
    // Physical position belongs exclusively to Box2D; render/observe only read it.
    g.world.update(dt)
    if(g.phase=="explore") g.near=nearest(g)
}
