import { Resources, Skills, Quest, Notifications } from "./hud.nut"

// Presentation reads hp/cooldown; the UI never owns gameplay values.
persist hudState = { hp = 0.78, cooldown = 0.0 }
persist panels = {}
persist iconTexture = null
persist iconId = 0
persist dashTexture = null
persist dashIconId = 0
local canvas = { width = 1280.0, height = 720.0, scale = 1.0, margin = 24.0 }
local resolution = 0
local hudWindow = eve.Window()
local previousKeys = {}
local previousMouse = false

function pressed(key) {
    local down = keyboard.isDown(key)
    local before = key in previousKeys ? previousKeys[key] : false
    previousKeys[key] <- down
    return down && !before
}

local notice = "Click the scene to damage; Q or skill button to cast; R to heal"

function unmountHud() {
    foreach (panel in panels) panel.unmount()
    panels.clear()
}

function buildHud() {
    panels.resources <- Resources(ui, canvas, hudState.hp).mountAs("resources")
    panels.skills <- Skills(ui, canvas, iconId, dashIconId, hudState.cooldown / 4.0,
                           cast, activateDash).mountAs("skills")
    panels.quest <- Quest(ui, canvas).mountAs("quest")
    panels.notifications <- Notifications(ui, canvas, notice).mountAs("notifications")
}

function cast() {
    if (hudState.cooldown > 0.0) return
    hudState.cooldown = 4.0
    notice = "PULSE / cooldown started"
}

function takeDamage() {
    hudState.hp = hudState.hp > 0.15 ? hudState.hp - 0.15 : 0.0
    notice = "HIT / decorative HUD allows scene input"
}
function activateDash() { notice = "DASH / input received" }

function updateCanvas(scale, margin) {
    canvas = { width = canvas.width, height = canvas.height, scale = scale, margin = margin }
    foreach (panel in panels) panel.setProps({ canvas = canvas })
}

eve_init <- function() {
    unmountHud()
    local image = eve.Image()
    local pixels = image.newEmptyImageData(32, 32, "RGBA8")
    for (local y = 0; y < 32; ++y)
        for (local x = 0; x < 32; ++x)
        {
            local dx=x-15.5,dy=y-15.5;local radius=sqrt(dx*dx+dy*dy);
            local glyph=abs(radius-9.0)<1.5 || (abs(dx)<1.5 && abs(dy)<12.0) || (abs(dy)<1.5 && abs(dx)<12.0);
            pixels.setPixel(x,y,glyph?0.68:0.04,glyph?0.95:0.15,glyph?1.0:0.22,1.0);
        }
    if (iconTexture == null) iconTexture = gfx.newTexture(pixels, false, false)
    else gfx.updateTextureFromImageData(iconTexture, pixels)
    if (iconTexture == null) throw "Could not create HUD texture"
    if (iconId != 0) ui.unregisterTexture(iconId)
    iconId = ui.registerTexture(iconTexture)
    if (iconId == 0) throw "Could not register HUD texture"
    local dashPixels=image.newEmptyImageData(32,32,"RGBA8")
    for(local y=0;y<32;++y) for(local x=0;x<32;++x) {
        local glyph=abs(x-13.0-abs(y-15.5)*0.65)<2.0 || abs(x-6.0-abs(y-15.5)*0.65)<1.5;
        dashPixels.setPixel(x,y,glyph?1.0:0.12,glyph?0.74:0.10,glyph?0.30:0.07,1.0);
    }
    if(dashTexture==null)dashTexture=gfx.newTexture(dashPixels,false,false)
    else gfx.updateTextureFromImageData(dashTexture,dashPixels)
    if(dashIconId!=0)ui.unregisterTexture(dashIconId)
    dashIconId=ui.registerTexture(dashTexture)
    if(dashIconId==0)throw "Could not register dash texture"
    gfx.setBackgroundColor(0.025, 0.04, 0.075, 1.0)
    buildHud()
}

eve_update <- function(dt) {
    // dispatchEvents also queues click copies for legacy polling.
    while (ui.consumeClick() != "") {}
    if (!ui.wantCaptureKeyboard()) {
        if (pressed("Q")) cast()
        if (pressed("R")) hudState.hp = 1.0
        if (pressed("F1")) {
            updateCanvas(canvas.scale > 1.0 ? 1.0 : 1.25, canvas.margin)
        }
        if (pressed("F2")) {
            updateCanvas(canvas.scale, canvas.margin > 24.0 ? 24.0 : 90.0)
        }
        if (pressed("V")) {
            unmountHud()
            resolution = (resolution + 1) % 3
            if (resolution == 0) hudWindow.setSize(1280, 720)
            else if (resolution == 1) hudWindow.setSize(1280, 800)
            else hudWindow.setSize(1680, 720)
            // Window recreation shuts down the UI backend; registrations belong to that backend lifetime.
            iconId = 0
            dashIconId = 0
            eve_init()
        }
    }
    local mouseDown = mouse.isDown(1)
    if (!ui.wantCaptureMouse() && mouseDown && !previousMouse) {
        takeDamage()
    }
    previousMouse = mouseDown
    hudState.cooldown = hudState.cooldown > dt ? hudState.cooldown - dt : 0.0
    if (panels.resources.props.hp != hudState.hp)
        panels.resources.setProps({ hp = hudState.hp })
    local cooldown = hudState.cooldown / 4.0
    if (panels.skills.props.cooldown != cooldown)
        panels.skills.setProps({ cooldown = cooldown })
    if (panels.notifications.props.message != notice)
        panels.notifications.setProps({ message = notice })
}

eve_render <- function() {
    gfx.clear()
    // A training relay gives HUD contrast and a meaningful unobstructed input target.
    local w=hudWindow.getWidth().tofloat(),h=hudWindow.getHeight().tofloat();
    for(local y=180.0;y<h-150.0;y+=40.0)
        gfx.drawSolidRect(24.0,y,w-48.0,1.0,0.10,0.18,0.23,1.0);
    for(local x=40.0;x<w;x+=60.0)
        gfx.drawSolidRect(x,180.0,1.0,h-330.0,0.10,0.18,0.23,1.0);
    local cx=w*0.5,cy=h*0.5;
    gfx.drawSolidRect(cx-95.0,cy+65.0,190.0,16.0,0.07,0.13,0.17,1.0);
    gfx.drawSolidRect(cx-58.0,cy-40.0,116.0,108.0,0.13,0.24,0.29,1.0);
    gfx.drawSolidRect(cx-46.0,cy-28.0,92.0,68.0,0.04,0.09,0.13,1.0);
    gfx.drawSolidRect(cx-36.0,cy-16.0,72.0*hudState.hp,8.0,0.27,0.82,0.65,1.0);
    gfx.drawSolidRect(cx-4.0,cy-97.0,8.0,57.0,0.30,0.49,0.52,1.0);
    gfx.drawSolidRect(cx-13.0,cy-106.0,26.0,14.0,0.35,0.89,0.82,1.0);
    if(hudState.cooldown>0.0) {
        local radius=65.0+(4.0-hudState.cooldown)*50.0;
        gfx.drawSolidRect(cx-radius,cy+85.0,radius*2.0,3.0,0.24,0.66,0.80,0.6);
    }
    ui.beginFrameAndRender()
}

eve_reload <- function() { eve_init() }
eve_quit = function() {
    unmountHud()
    if (iconId != 0) ui.unregisterTexture(iconId)
    if (dashIconId != 0) ui.unregisterTexture(dashIconId)
    iconId = 0
    dashIconId = 0
    iconTexture = null
    dashTexture = null
}
