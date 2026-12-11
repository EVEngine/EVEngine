local function fill(world, x, y, w, h, material) {
    for (local row = y; row < y + h; row++)
        for (local col = x; col < x + w; col++)
            world.setMaterial(col, row, material);
}

local function basin(world, x, y, w, h) {
    fill(world, x, y, 3, h, "stone");
    fill(world, x + w - 3, y, 3, h, "stone");
    fill(world, x, y + h - 3, w, 3, "stone");
}

local function reservoir(world) {
    basin(world, 12, 36, 51, 42);
    basin(world, 100, 54, 65, 41);
    fill(world, 15, 64, 45, 11, "water");
    fill(world, 15, 59, 45, 5, "oil");
    fill(world, 103, 81, 59, 11, "water");
    world.paintCircle(37, 24, 8, "sand");
    world.paintCircle(136, 77, 8, "ice");
    fill(world, 70, 82, 26, 3, "stone");
    fill(world, 85, 85, 4, 32, "stone");
}

local function furnace(world) {
    basin(world, 16, 63, 63, 38);
    basin(world, 96, 68, 64, 40);
    fill(world, 19, 90, 57, 8, "water");
    fill(world, 99, 98, 58, 7, "oil");
    fill(world, 104, 88, 48, 4, "wood");
    world.paintCircle(43, 46, 7, "lava");
    world.paintCircle(127, 86, 5, "fire");
    world.paintCircle(145, 96, 3, "fire");
    fill(world, 45, 27, 85, 3, "stone");
}

local function impact(world) {
    fill(world, 22, 84, 132, 5, "stone");
    fill(world, 42, 89, 5, 30, "stone");
    fill(world, 128, 89, 5, 30, "stone");
    fill(world, 62, 59, 52, 4, "wood");
    fill(world, 62, 63, 4, 21, "wood");
    fill(world, 110, 63, 4, 21, "wood");
    fill(world, 70, 80, 36, 4, "gunpowder");
    fill(world, 116, 32, 48, 3, "stone");
}

local function spillway(world) {
    // The central pier supports a timber deck above a shallow channel.
    fill(world, 63, 37, 53, 5, "wood");
    fill(world, 87, 42, 5, 49, "wood");
    fill(world, 20, 82, 20, 35, "stone");
    fill(world, 40, 96, 27, 21, "stone");
    fill(world, 67, 91, 48, 26, "stone");
    fill(world, 115, 100, 41, 17, "stone");
    fill(world, 156, 85, 5, 32, "stone");
    fill(world, 40, 91, 27, 5, "water");
    return {
        region = [63, 33, 115, 90], supportY = 90,
        sourceX = 45, sourceY = 86,
        drainX = 147, drainY = 99,
        cutX = 89, cutY = 84
    };
}

export function loadScene(world, preset, width, height) {
    world.clear();
    // A protected three-cell rim keeps even an empty experiment bounded.
    fill(world, 0, 0, width, 3, "stone");
    fill(world, 0, height - 3, width, 3, "stone");
    fill(world, 0, 3, 3, height - 6, "stone");
    fill(world, width - 3, 3, 3, height - 6, "stone");
    if (preset == 0) reservoir(world);
    if (preset == 1) furnace(world);
    if (preset == 2) impact(world);
    return preset == 4 ? spillway(world) : null;
}
