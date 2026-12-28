// Run from the repository root with @resvg/resvg-js and pngjs installed.
// Only needed when changing the master SVG. Normal builds use the checked-in outputs.
const fs = require("node:fs");
const { Resvg } = require("@resvg/resvg-js");
const { PNG } = require("pngjs");

const svg = fs.readFileSync("assets/evengine-icon.svg");
function render(width, background) {
    return new Resvg(svg, { fitTo: { mode: "width", value: width }, background }).render().asPng();
}

// Windows: one PNG-backed icon group, including fractional DPI scales.
const sizes = [16, 20, 24, 32, 40, 48, 64, 96, 128, 256];
const header = Buffer.alloc(6 + 16 * sizes.length);
header.writeUInt16LE(1, 2);
header.writeUInt16LE(sizes.length, 4);
let offset = header.length;
const images = sizes.map((size, i) => {
    const image = render(size);
    const entry = 6 + i * 16;
    header[entry] = header[entry + 1] = size % 256;
    header.writeUInt16LE(1, entry + 4);
    header.writeUInt16LE(32, entry + 6);
    header.writeUInt32LE(image.length, entry + 8);
    header.writeUInt32LE(offset, entry + 12);
    offset += image.length;
    return image;
});
fs.writeFileSync("assets/evengine.ico", Buffer.concat([header, ...images]));

// SDL expects straight alpha. Keep the window module independent of image codecs.
fs.writeFileSync("assets/evengine-128.rgba", PNG.sync.read(render(128)).data);
const res = "platform/android/apk/app/src/main/res";
for (const [density, size] of Object.entries({ mdpi: 48, hdpi: 72, xhdpi: 96, xxhdpi: 144, xxxhdpi: 192 })) {
    fs.writeFileSync(res + "/mipmap-" + density + "/ic_launcher.png", render(size));
}

// App Store icons must be opaque RGB.
const ios = PNG.sync.read(render(1024, "#060c29"));
fs.writeFileSync("platform/ios/Assets.xcassets/AppIcon.appiconset/EVEngine.png",
    PNG.sync.write(ios, { colorType: 2 }));

// The SDK copies platform/macosx into platform/ for the app bundle assembler.
function chunk(type, payload) {
    const record = Buffer.alloc(8);
    record.write(type);
    record.writeUInt32BE(8 + payload.length, 4);
    return Buffer.concat([record, payload]);
}
const icons = { icp4: 16, icp5: 32, icp6: 64, ic07: 128, ic08: 256, ic09: 512, ic10: 1024 };
fs.writeFileSync("platform/macosx/EVEngine.icns", chunk("icns", Buffer.concat(
    Object.entries(icons).map(([type, size]) => chunk(type, render(size)))
)));
