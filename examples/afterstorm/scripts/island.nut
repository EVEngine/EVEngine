// Stable authored identities, map-space feet anchors, and collision geometry.
// Coordinates refer to the 1536 x 1024 ground layer. Props are independent sprites.
export function island_objects() {
    return [
        {id="workshop", kind="workshop", x=365.0, y=345.0, w=310.0, h=310.0, label="Repair workshop"},
        {id="generator", kind="generator", x=695.0, y=315.0, w=155.0, h=155.0, label="Storm generator"},
        {id="winch", kind="planks", x=830.0, y=460.0, w=60.0, h=60.0, label="Bridge winch"},
        {id="airship", kind="airship", x=1240.0, y=435.0, w=330.0, h=330.0, label="The Skylark"},
        {id="copper-a", kind="crate", x=235.0, y=525.0, w=65.0, h=65.0, label="Salvage copper", item="copper"},
        {id="copper-b", kind="crate", x=475.0, y=725.0, w=65.0, h=65.0, label="Salvage copper", item="copper"},
        {id="wood-a", kind="planks", x=195.0, y=705.0, w=70.0, h=70.0, label="Gather bridge timber", item="timber"},
        {id="wood-b", kind="planks", x=680.0, y=615.0, w=70.0, h=70.0, label="Gather bridge timber", item="timber"},
        {id="battery", kind="battery", x=1280.0, y=650.0, w=65.0, h=65.0, label="Recover lift battery", item="battery"},
        {id="mail-a", kind="crate", x=570.0, y=245.0, w=48.0, h=48.0, label="Recover lost mail", item="mail"},
        {id="mail-b", kind="crate", x=1390.0, y=530.0, w=48.0, h=48.0, label="Recover lost mail", item="mail"}
    ]
}

export function island_boundary() {
    // One connected walkable outline; the bridge throat is initially physically gated.
    return [[125,250],[220,195],[370,170],[475,220],[640,155],[810,180],
        [860,295],[815,415],[880,460],[1000,460],[1050,355],[1180,290],
        [1370,280],[1450,340],[1440,465],[1470,555],[1400,645],[1290,715],
        [1110,715],[1050,660],[1070,570],[1000,520],[880,520],[790,565],
        [840,640],[800,745],[600,820],[330,815],[140,750],[95,640],
        [135,530],[90,425]]
}

// Decode and validate the authored point before constructing the session.
export function generator_service_point() {
    local decoded=eve.json.decode(eve.Filesystem().readText("service-point.json"))
    if(!decoded.ok) throw "afterstorm: service-point.json: " + decoded.status.summary
    local doc=decoded.value
    if(typeof doc!="table" || doc.len()!=5 || doc.schema!="afterstorm.service-point" ||
        typeof doc.version!="integer" || doc.version!=1 || doc.id!="generator")
        throw "afterstorm: expected generator service-point document v1"
    local area=doc.serviceArea, point=doc.point
    if(typeof area!="table" || area.len()!=4 || typeof point!="table" || point.len()!=2)
        throw "afterstorm: malformed service area or point"
    foreach(v in [area.left,area.right,area.top,area.bottom,point.x,point.y]) {
        if(typeof v!="float" && typeof v!="integer") throw "afterstorm: non-numeric service coordinate"
    }
    if(!(0<=area.left && area.left<=point.x && point.x<=area.right && area.right<=1536 &&
        0<=area.top && area.top<=point.y && point.y<=area.bottom && area.bottom<=1024))
        throw "afterstorm: invalid generator service position"
    return doc
}
