# Material reference

Run `eve run --debug` from this folder. The fixed view places an 18% grey
sphere, a polished metal sphere, a matte wood-coloured block and a two-piece
figure on a neutral floor. All meshes are generated at startup.

The scene sets ACES tone mapping, then its key light, camera exposure and bloom,
then the scene anti-aliasing feature and per-object linear colour, roughness and metallic values. Use
`eve_screenshot` for a native reference image. Keep the resolution, light and
geometry fixed when comparing camera or material settings.

![1280 × 720 reference captured with engine readback](reference.png)
