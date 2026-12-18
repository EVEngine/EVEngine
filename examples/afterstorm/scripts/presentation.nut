local limit=function(v,a,b) {return v<a ? a : (v>b ? b : v)}
local rect=function(x,y,w,h,r,g,b,a=1.0) {gfx.drawSolidRect(x.tofloat(),y.tofloat(),w.tofloat(),h.tofloat(),r.tofloat(),g.tofloat(),b.tofloat(),a.tofloat())}
local text=function(v,s,x,y,scale=1.0,r=0.95,g=0.93,b=0.83) {
    gfx.drawText(scale>1.4 ? v.titleFont : v.font,s,x.tofloat(),y.tofloat(),r.tofloat(),g.tofloat(),b.tofloat(),1.0,(scale>1.4 ? scale*0.5 : scale).tofloat())
}
local sprite=function(texture,x,y,w,h,alpha=1.0,brightness=1.0) {
    gfx.drawTexturedRect(texture,x.tofloat(),y.tofloat(),w.tofloat(),h.tofloat(),brightness,brightness,brightness,alpha.tofloat())
}

export function create_view() {
    local textures={}
    foreach(name in ["ground","workshop","generator","airship","bridge","crate","planks","battery","lantern"])
        textures[name] <- gfx.loadTexture("assets/"+name+".png")
    local frames=[]
    for(local i=1;i<=16;i++) frames.push(gfx.loadTexture("assets/hero/"+i+".png"))
    local font=gfx.newFont(eve.Font().newFontDataFromFile("assets/fonts/DejaVuSans-Bold.ttf",24),
        " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789/.-:+[]()%!?=,_'")
    local titleFont=gfx.newFont(eve.Font().newFontDataFromFile("assets/fonts/DejaVuSans-Bold.ttf",48),
        " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789")
    return {textures=textures,frames=frames,font=font,titleFont=titleFont,camX=0.0,camY=200.0}
}

local objective=function(g) {
    if(!g.power) return g.bag.countItem("copper")<2 ? "Recover two copper coils from salvage crates" : "Tune the storm generator on the north terrace"
    if(!g.bridge) return g.bag.countItem("timber")<2 ? "Gather two timber bundles for the bridge" : "Repair the bridge at the winch"
    if(!g.repaired) return g.bag.countItem("battery")==0 ? "Cross the bridge and recover the lift battery" : "Bring the battery back to the repair workshop"
    return "Return to the Skylark and deliver the mail"
}

export function render_game(v,g) {
    local px=g.player.getX(), py=g.player.getY()
    local tx=g.phase=="launching" || g.phase=="complete" ? 1100.0 : px
    v.camX=limit(tx-640.0,0.0,256.0)
    v.camY=limit(py-430.0,0.0,224.0)
    if(g.phase=="title") {v.camX=128.0;v.camY=80.0}
    local cx=v.camX, cy=v.camY
    gfx.clear()
    sprite(v.textures.ground,-cx,-cy,1536,1024)
    if(g.bridge || g.build>0.0)
        sprite(v.textures.bridge,815-cx,343-cy,250,250,g.bridge ? 1.0 : 1.0-g.build/2.5)
    local drawables=[]
    foreach(o in g.objects) if(!(o.id in g.collected)) drawables.push(o)
    if(g.phase!="launching" && g.phase!="complete")
        drawables.push({id="hero",kind="hero",x=px,y=py,w=85.0,h=85.0})
    drawables.sort(function(a,b) {return a.y<b.y ? -1 : (a.y>b.y ? 1 : 0)})
    foreach(o in drawables) {
        if(o.kind=="hero") {
            local frame=g.moving && !g.paused ? (g.time*8).tointeger()%4 : 0
            sprite(v.frames[g.direction*4+frame],o.x-cx-48.0,o.y-cy-90.75,96,96)
        } else {
            local dx=0.0,dy=0.0
            if(o.id=="airship") {
                dy=sin(g.time*1.3)*3.0
                if(g.launch>0) {dx=-g.launch*g.launch*15;dy-=g.launch*38}
            }
            sprite(v.textures[o.kind],o.x-cx-o.w*0.5+dx,o.y-cy-o.h+dy,o.w,o.h,
                1.0,o.id=="generator" && !g.power ? 0.67 : 1.0)
        }
    }
    // Lamps and drifting sparks are presentation only; progress is owned by simulation.
    foreach(p in [[245.0,355.0],[790.0,480.0],[1040.0,520.0]]) {
        sprite(v.textures.lantern,p[0]-cx-20,p[1]-cy-45,40,45,1.0,g.power ? 1.0 : 0.35)
        if(g.power) {
            for(local j=0;j<5;j++) {
                local a=g.time*0.6+j*1.256
                rect(p[0]-cx+cos(a)*21,p[1]-cy-24+sin(a)*15,2,2,1.0,0.78,0.30,0.65)
            }
        }
    }
    // Residual drizzle eases after restoring power; deterministic, dt-driven visual phase.
    local drops=g.power ? 12 : 60
    for(local i=0;i<drops;i++) {
        local rx=((i*193+g.time*32).tointeger()%1320)-20
        local ry=((i*71+g.time*410).tointeger()%840)-20
        rect(rx,ry,1,9,0.75,0.85,0.95,g.power ? 0.09 : 0.16)
    }
    if(!g.power) rect(0,0,1280,800,0.05,0.12,0.20,0.11)
    // Quiet editorial HUD; the game remains the dominant surface.
    if(g.phase!="title" && g.phase!="complete") {
    rect(22,18,1236,82,0.025,0.075,0.09,0.92)
    rect(22,18,4,82,0.83,0.65,0.33)
    text(v,"AFTERSTORM",42,29,1.0)
    text(v,"THE LAST AIRMAIL",43,62,0.48,0.64,0.77,0.76)
    text(v,objective(g),300,32,0.66)
    text(v,"COPPER "+g.bag.countItem("copper")+"   TIMBER "+g.bag.countItem("timber")+
        "   BATTERY "+g.bag.countItem("battery")+"   MAIL "+g.bag.countItem("mail")+"/2",300,65,0.52,0.68,0.83,0.80)
    rect(22,747,1236,35,0.025,0.075,0.09,0.88)
    text(v,"WASD / arrows: walk    E: interact    P: pause    M: sound    R: restart",40,755,0.53)
    if(g.phase=="explore" && g.near!="") {
        foreach(o in g.objects) if(o.id==g.near) {
            local label="[E] "+o.label
            local xx=490, yy=645
            rect(xx-10,yy-7,280,32,0.025,0.09,0.10,0.93)
            text(v,label,xx,yy,0.58,1.0,0.85,0.50)
        }
    }
    if(g.noticeTime>0 && g.phase!="title") {
        rect(115,685,1050,45,0.025,0.075,0.09,0.94)
        text(v,g.notice,140,698,0.60)
    }
    }
    if(g.phase=="title") {
        rect(0,0,1280,800,0.015,0.045,0.065,0.38)
        rect(95,185,660,390,0.025,0.075,0.09,0.94)
        rect(95,185,5,390,0.83,0.65,0.33)
        text(v,"AFTERSTORM",135,220,2.0)
        text(v,"THE LAST AIRMAIL",139,288,0.8,0.89,0.72,0.42)
        text(v,"The storm took the bridge. It did not take the letters.",139,342,0.62)
        text(v,"You are Mara, the island's last mechanic.",139,378,0.62)
        text(v,"Restore power. Rebuild the crossing. Bring the Skylark home.",139,410,0.58)
        text(v,"[ENTER]  Begin your shift",139,476,0.85,0.91,0.80,0.52)
        text(v,"Explore at your own pace. No timer. No lost progress on mistakes.",139,530,0.48)
    }
    if(g.phase=="tuning") {
        rect(0,0,1280,800,0.015,0.04,0.05,0.6)
        rect(240,180,800,420,0.025,0.075,0.09,0.98)
        text(v,"STORM GENERATOR",280,210,1.25)
        text(v,"Service plate: PRESSURE 2 / FLOW 1 / SPARK 3",280,265,0.67,0.92,0.76,0.43)
        foreach(i,name in ["PRESSURE","FLOW","SPARK"]) {
            local x=290+i*235
            rect(x-10,325,190,130,g.valve==i ? 0.19 : 0.07,0.20,0.21)
            text(v,name,x,342,0.62)
            text(v,g.valves[i].tostring(),x+60,380,1.7,0.96,0.79,0.43)
        }
        text(v,"Left / Right: select     Up / Down: adjust",280,490,0.65)
        text(v,"E: engage generator     Escape: return",280,535,0.65)
    }
    if(g.paused) {
        rect(0,0,1280,800,0.01,0.03,0.04,0.65)
        text(v,"SHIFT PAUSED",460,330,1.5)
        text(v,"P to continue",535,395,0.75)
    }
    if(g.phase=="complete") {
        rect(0,0,1280,800,0.02,0.07,0.09,0.65)
        text(v,"THE MAIL WILL ARRIVE",300,260,1.8)
        text(v,"A small island. A little patience. One more journey.",350,335,0.75)
        text(v,"Station restored    /    Lost letters recovered: "+g.bag.countItem("mail")+" of 2",350,390,0.7)
        text(v,"Thank you for keeping the lights on, Mara.",350,440,0.7,0.96,0.80,0.48)
        text(v,"[R] Start a new shift",460,530,0.85)
    }
}
