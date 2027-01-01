
function basic() {
    if (eve.Mouse == null) {
        print("can not find Mouse");
        return false;
    }

    local p = eve.Mouse();
    if (p.getName() != "Mouse") {
        print("Mouse name is not right: ");
        print(p.getName());
        return false;
    }
    return true;
}

function relativeMode() {
    if (eve.Mouse == null) return false;
    local m = eve.Mouse();
    if (m.setRelativeMode == null || m.getRelativeMode == null) return false;
    if (m.getMovementX == null || m.getMovementY == null) return false;
    m.getMovementX();
    local my = m.getMovementY();
    if (typeof my != "float" && typeof my != "integer") return false;
    // SDL may reject relative mode without a focused window; only verify the
    // round trip when the backend accepts the request.
    local enabled = m.setRelativeMode(true);
    if (!enabled.ok) return enabled.diagnostics.len() > 0;
    if (!m.getRelativeMode()) return false;
    local disabled = m.setRelativeMode(false);
    if (!disabled.ok) return false;
    if (m.getRelativeMode()) return false;
    return true;
}

function visibility() {
    local m = eve.Mouse();
    if (m.setVisible == null || m.isVisible == null) return false;
    m.setVisible(true);
    local visible = m.isVisible();
    m.setVisible(false);
    local hidden = m.isVisible();
    m.setVisible(true);
    return visible && !hidden;
}
