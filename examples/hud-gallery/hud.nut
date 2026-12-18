// A root UIComponent for one HUD panel. Layout uses design units and safe
// margins use display pixels. Call mountAs on the UI thread before updating it.
export class HudPanel extends eve.UIComponent {
    constructor(u, canvas, placement) {
        base.constructor(u, { canvas = canvas, placement = placement })
    }

    appliedCanvas = null

    function onMount() { configureHost() }
    function onUpdated() {
        if (appliedCanvas != props.canvas) applyCanvas()
    }

    function selectHost() {
        local u = this.ui()
        if (!u.select(hostName)) throw "HUD host unavailable: " + hostName
        return u
    }

    function configureHost() {
        applyCanvas()
        local u = this.ui()
        local p = props.placement
        u.setHostOverlay(true)
        u.setHostOverlayAlpha(0.0)
        u.setHostInputTransparent(!p.interactive)
        u.setHostAnchor(p.ax, p.ay)
        u.setHostPos(p.x, p.y, p.ax, p.ay)
        u.setHostSize(p.width, p.height)
    }

    function applyCanvas() {
        local u = selectHost()
        local c = props.canvas
        u.setHostHudCanvas(c.width, c.height, c.scale)
        u.setHostSafeArea(c.margin, c.margin, c.margin, c.margin)
        appliedCanvas = c
    }
}

export class Resources extends HudPanel {
    appliedHp = null
    trailSample = null

    constructor(u, canvas, initialHp) {
        base.constructor(u, canvas, {
            ax = 0.0, ay = 0.0, x = 16.0, y = 16.0,
            width = 390.0, height = 120.0, interactive = false
        })
        props.hp <- initialHp
    }

    function build() {
        local u = this.ui()
        // Reconciliation writes the resource bar's input into both fills.
        // Save the animated fill before the build so a prop update can resume it.
        trailSample = appliedHp != null && !forceFull ? selectHost().getValue("hp/trail") : null
        u.beginWindow("Resources", "root")
        u.text("VANGUARD / LEVEL 12", "title")
        u.resourceBar("hp", 360.0, 28.0, props.hp)
        u.text("Click the scene to take damage", "help")
        u.end()
    }

    function onMount() {
        base.onMount()
        applyDisplay()
    }

    function onUpdated() {
        base.onUpdated()
        applyDisplay()
    }

    function applyDisplay() {
        local u = selectHost()
        u.setImageTint("hp/value", 0.28, 0.92, 0.68, 1.0)
        u.setImageTint("hp/trail", 1.0, 0.58, 0.20, 1.0)
        u.setText("hp/label", "HP " + (props.hp * 100.0).tointeger() + " / 100")
        if (trailSample != null) {
            u.setValue("hp/trail", trailSample)
            if (appliedHp != props.hp) {
                local damage = props.hp < appliedHp
                u.animateItemValue("hp/trail", props.hp, damage ? 450.0 : 0.0,
                                   "outQuad", damage ? 350.0 : 0.0)
            }
        }
        appliedHp = props.hp
    }
}

export class Skills extends HudPanel {
    constructor(u, canvas, pulseIcon, dashIcon, fraction, castPulse, activateDash) {
        base.constructor(u, canvas, {
            ax = 0.5, ay = 1.0, x = 0.0, y = -16.0,
            width = 188.0, height = 130.0, interactive = true
        })
        props.pulseIcon <- pulseIcon
        props.dashIcon <- dashIcon
        props.cooldown <- fraction
        bindClick("pulse/activate", castPulse)
        bindClick("dash/activate", activateDash)
    }

    function build() {
        local u = this.ui()
        u.beginWindow("Skills", "root")
        u.beginRow("slots", 12.0)
        u.skillSlot("pulse", 88.0, props.pulseIcon, props.cooldown, "")
        u.skillSlot("dash", 88.0, props.dashIcon, 0.0, "")
        u.end()
        u.text(props.cooldown > 0.0 ? "PULSE / recharging" : "PULSE / ready", "cooldown-label")
        u.end()
    }

    function onMount() {
        base.onMount()
        applySlotDisplay()
    }

    function onUpdated() {
        base.onUpdated()
        applySlotDisplay()
    }

    function applySlotDisplay() {
        local u = selectHost()
        u.setText("pulse/key", "Q")
        u.setText("dash/key", "E")
        u.setEnabled("pulse/activate", props.cooldown <= 0.0)
    }
}

export class Quest extends HudPanel {
    constructor(u, canvas) {
        base.constructor(u, canvas, {
            ax = 1.0, ay = 0.0, x = -16.0, y = 16.0,
            width = 370.0, height = 120.0, interactive = false
        })
    }

    function build() {
        local u = this.ui()
        u.beginWindow("Quest", "root")
        u.text("OBJECTIVE", "title")
        u.text("Secure the relay station", "objective")
        u.text("F1: scale | F2: safe area | V: resolution", "controls")
        u.end()
    }
}

export class Notifications extends HudPanel {
    constructor(u, canvas, text) {
        base.constructor(u, canvas, {
            ax = 0.5, ay = 0.0, x = 0.0, y = 150.0,
            width = 650.0, height = 60.0, interactive = false
        })
        props.message <- text
    }

    function build() {
        local u = this.ui()
        u.beginWindow("Notifications", "root")
        u.text(props.message, "notice")
        u.end()
    }
}
