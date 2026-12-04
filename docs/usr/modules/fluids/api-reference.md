# fluids：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## FluidSim

- `getMaxParticles()` → `int`；[绑定实现 L467](../../../../src/modules/fluids/Fluids.cpp#L467)。
- `getParticleCount()` → `int`；[绑定实现 L466](../../../../src/modules/fluids/Fluids.cpp#L466)。
- `setAdhesion(adhesion: float)` → `void`；[绑定实现 L459](../../../../src/modules/fluids/Fluids.cpp#L459)。
- `setCohesion(cohesion: float)` → `void`；[绑定实现 L458](../../../../src/modules/fluids/Fluids.cpp#L458)。
- `setDamping(damping: float)` → `void`；[绑定实现 L461](../../../../src/modules/fluids/Fluids.cpp#L461)。
- `setGravity(x: float, y: float, z: float)` → `void`；[绑定实现 L456](../../../../src/modules/fluids/Fluids.cpp#L456)。
- `setParticleRadius(radius: float)` → `void`；[绑定实现 L462](../../../../src/modules/fluids/Fluids.cpp#L462)。
- `setPbfIterations(passes: int)` → `void`；[绑定实现 L460](../../../../src/modules/fluids/Fluids.cpp#L460)。
- `setSdfSphere(cx: float, cy: float, cz: float, radius: float, res: int)` → `void`；[绑定实现 L455](../../../../src/modules/fluids/Fluids.cpp#L455)。
- `setSupportRadius(h: float)` → `void`；[绑定实现 L463](../../../../src/modules/fluids/Fluids.cpp#L463)。
- `setViscosity(viscosity: float)` → `void`；[绑定实现 L457](../../../../src/modules/fluids/Fluids.cpp#L457)。
- `spawnDrop(center: vec3, radius: float, count: int)` → `int`；[绑定实现 L464](../../../../src/modules/fluids/Fluids.cpp#L464)。
- `usingGpu()` → `bool`；[绑定实现 L468](../../../../src/modules/fluids/Fluids.cpp#L468)。

## FluidSurface

- `compositeConfiguredSceneRefraction(scene: ImageData)` → `dynamic`；[绑定实现 L560](../../../../src/modules/fluids/Fluids.cpp#L560)。
- `compositeConfiguredSurfaceBlend(scene: ImageData)` → `dynamic`；[绑定实现 L579](../../../../src/modules/fluids/Fluids.cpp#L579)。
- `compositeDiffuse(pool: VolumeFluidDiffuse, radius: float, opacity: float, fadeSeconds: float)` → `dynamic`；[绑定实现 L526](../../../../src/modules/fluids/Fluids.cpp#L526)。
- `compositeSceneRefraction(scene: ImageData, distortion: float, absorption: float)` → `dynamic`；[绑定实现 L538](../../../../src/modules/fluids/Fluids.cpp#L538)。
- `configureAnisotropy(enabled: bool)` → `dynamic`；[绑定实现 L629](../../../../src/modules/fluids/Fluids.cpp#L629)。
- `configureColors(br: float, bg: float, bb: float, rr: float, rg: float, rb: float)` → `dynamic`；[绑定实现 L625](../../../../src/modules/fluids/Fluids.cpp#L625)。
- `configureFoam(enabled: bool, downsample: int)` → `dynamic`；[绑定实现 L534](../../../../src/modules/fluids/Fluids.cpp#L534)。
- `configureMaterial(lighting: bool, smoothness: float, metalness: float, ambientMultiplier: float, reflection: float, opacity: float)` → `dynamic`；[绑定实现 L616](../../../../src/modules/fluids/Fluids.cpp#L616)。
- `configureParticleBlend(source: int, destination: int, depthWrite: bool)` → `dynamic`；[绑定实现 L575](../../../../src/modules/fluids/Fluids.cpp#L575)。
- `configureProjection(orthographic: bool, verticalHalfSize: float)` → `dynamic`；[绑定实现 L638](../../../../src/modules/fluids/Fluids.cpp#L638)。
- `configureReflection(enabled: bool)` → `dynamic`；[绑定实现 L622](../../../../src/modules/fluids/Fluids.cpp#L622)。
- `configureRefraction(transparency: float, absorption: float, coefficient: float, downsample: int)` → `dynamic`；[绑定实现 L552](../../../../src/modules/fluids/Fluids.cpp#L552)。
- `configureRefractionEnabled(enabled: bool)` → `dynamic`；[绑定实现 L557](../../../../src/modules/fluids/Fluids.cpp#L557)。
- `configureRendererSettings(object: dynamic)` → `dynamic`；[绑定实现 L600](../../../../src/modules/fluids/Fluids.cpp#L600)。
- `configureSurface(thicknessScale: float, thicknessCutoff: float, depthFalloff: float, smoothIterations: int)` → `dynamic`；[绑定实现 L591](../../../../src/modules/fluids/Fluids.cpp#L591)。
- `configureSurfaceBlend(source: int, destination: int)` → `dynamic`；[绑定实现 L571](../../../../src/modules/fluids/Fluids.cpp#L571)。
- `configureSurfaceBlurRadius(radius: float)` → `dynamic`；[绑定实现 L613](../../../../src/modules/fluids/Fluids.cpp#L613)。
- `configureSurfaceDownsample(factor: int)` → `dynamic`；[绑定实现 L632](../../../../src/modules/fluids/Fluids.cpp#L632)。
- `configureSurfaceEnabled(enabled: bool)` → `dynamic`；[绑定实现 L597](../../../../src/modules/fluids/Fluids.cpp#L597)。
- `configureThicknessDownsample(factor: int)` → `dynamic`；[绑定实现 L635](../../../../src/modules/fluids/Fluids.cpp#L635)。
- `copyToImage(image: ImageData)` → `dynamic`；[绑定实现 L650](../../../../src/modules/fluids/Fluids.cpp#L650)。
- `copyToTexture(graphics: Graphics, texture: Texture)` → `dynamic`；[绑定实现 L513](../../../../src/modules/fluids/Fluids.cpp#L513)。
- `getHeight()` → `int`；[绑定实现 L647](../../../../src/modules/fluids/Fluids.cpp#L647)。
- `getWidth()` → `int`；[绑定实现 L646](../../../../src/modules/fluids/Fluids.cpp#L646)。
- `prepare()` → `dynamic`；[绑定实现 L510](../../../../src/modules/fluids/Fluids.cpp#L510)。
- `renderConfiguredVolume(solver: VolumeFluid)` → `dynamic`；[绑定实现 L502](../../../../src/modules/fluids/Fluids.cpp#L502)。
- `renderGasVolume(solver: VolumeFluid, absorption: float)` → `dynamic`；[绑定实现 L486](../../../../src/modules/fluids/Fluids.cpp#L486)。
- `renderVolume(solver: VolumeFluid)` → `dynamic`；[绑定实现 L474](../../../../src/modules/fluids/Fluids.cpp#L474)。
- `renderVolumeColorOnly(solver: VolumeFluid)` → `dynamic`；[绑定实现 L484](../../../../src/modules/fluids/Fluids.cpp#L484)。
- `renderVolumeColorToTexture(solver: VolumeFluid, graphics: Graphics, texture: Texture)` → `dynamic`；[绑定实现 L517](../../../../src/modules/fluids/Fluids.cpp#L517)。
- `renderVolumeInterpolated(solver: VolumeFluid, alpha: float)` → `dynamic`；[绑定实现 L476](../../../../src/modules/fluids/Fluids.cpp#L476)。
- `renderVolumeWithoutSurface(solver: VolumeFluid, absorption: float)` → `dynamic`；[绑定实现 L494](../../../../src/modules/fluids/Fluids.cpp#L494)。
- `rendererSettings()` → `dynamic`；[绑定实现 L609](../../../../src/modules/fluids/Fluids.cpp#L609)。
- `setCamera(eye: vec3, target: vec3, up: vec3, fovYDeg: float)` → `void`；[绑定实现 L642](../../../../src/modules/fluids/Fluids.cpp#L642)。
- `setCameraXYZ(ex: float, ey: float, ez: float, tx: float, ty: float, tz: float, fov: float)` → `dynamic`；[绑定实现 L643](../../../../src/modules/fluids/Fluids.cpp#L643)。
- `setMode(mode: int)` → `void`；[绑定实现 L590](../../../../src/modules/fluids/Fluids.cpp#L590)。
- `usingGpu()` → `bool`；[绑定实现 L648](../../../../src/modules/fluids/Fluids.cpp#L648)。
- `writePpm(path: string)` → `void`；[绑定实现 L649](../../../../src/modules/fluids/Fluids.cpp#L649)。

## OceanBoat

- `apply(frame: OceanSpectrumFrame, wakeObject: dynamic, rate: int, throttle: float, rudder: float)` → `dynamic`；[绑定实现 L85](../../../../src/modules/fluids/OceanInteractionBindings.cpp#L85)。

## OceanBoatBuilder

- `configure(object: dynamic)` → `dynamic`；[绑定实现 L72](../../../../src/modules/fluids/OceanInteractionBindings.cpp#L72)。
- `settings()` → `dynamic`；[绑定实现 L69](../../../../src/modules/fluids/OceanInteractionBindings.cpp#L69)。

## OceanBoatReceipt

- `summary()` → `dynamic`；[绑定实现 L96](../../../../src/modules/fluids/OceanInteractionBindings.cpp#L96)。

## OceanGpuFrameBuilder

- `submit()` → `dynamic`；[绑定实现 L159](../../../../src/modules/fluids/OceanRenderBindings.cpp#L159)。

## OceanGpuFrameToken

- `time()` → `dynamic`；[绑定实现 L164](../../../../src/modules/fluids/OceanRenderBindings.cpp#L164)。

## OceanGpuSpectrum

- `frameBuilder(tick: int, rate: int)` → `dynamic`；[绑定实现 L152](../../../../src/modules/fluids/OceanRenderBindings.cpp#L152)。

## OceanHullMaskPublication

- `publish()` → `dynamic`；[绑定实现 L196](../../../../src/modules/fluids/OceanRenderBindings.cpp#L196)。

## OceanRenderFrameBuilder

- `publish()` → `dynamic`；[绑定实现 L223](../../../../src/modules/fluids/OceanRenderBindings.cpp#L223)。

## OceanRenderer

- `draw()` → `dynamic`；[绑定实现 L203](../../../../src/modules/fluids/OceanRenderBindings.cpp#L203)。
- `frameBuilder(frame: dynamic, wake: dynamic, placement: dynamic)` → `dynamic`；[绑定实现 L204](../../../../src/modules/fluids/OceanRenderBindings.cpp#L204)。
- `gpuFrameBuilder(source: OceanGpuSpectrum, token: OceanGpuFrameToken, wake: dynamic, placement: dynamic)` → `dynamic`；[绑定实现 L212](../../../../src/modules/fluids/OceanRenderBindings.cpp#L212)。
- `hullMaskBuilder(config: dynamic)` → `dynamic`；[绑定实现 L189](../../../../src/modules/fluids/OceanRenderBindings.cpp#L189)。

## OceanRendererBuilder

- `configure(settings: dynamic)` → `dynamic`；[绑定实现 L170](../../../../src/modules/fluids/OceanRenderBindings.cpp#L170)。
- `settings()` → `dynamic`；[绑定实现 L167](../../../../src/modules/fluids/OceanRenderBindings.cpp#L167)。

## OceanSpectrum

- `frameBuilder(tick: int, rate: int)` → `dynamic`；[绑定实现 L33](../../../../src/modules/fluids/OceanBindings.cpp#L33)。
- `variance()` → `dynamic`；[绑定实现 L32](../../../../src/modules/fluids/OceanBindings.cpp#L32)。

## OceanSpectrumBuilder

- `configure(object: dynamic)` → `dynamic`；[绑定实现 L20](../../../../src/modules/fluids/OceanBindings.cpp#L20)。
- `settings()` → `dynamic`；[绑定实现 L17](../../../../src/modules/fluids/OceanBindings.cpp#L17)。

## OceanSpectrumFrame

- `sample(x: float, z: float)` → `dynamic`；[绑定实现 L44](../../../../src/modules/fluids/OceanBindings.cpp#L44)。
- `time()` → `dynamic`；[绑定实现 L43](../../../../src/modules/fluids/OceanBindings.cpp#L43)。

## OceanSprayBuilder

- `configure(value: dynamic)` → `dynamic`；[绑定实现 L92](../../../../src/modules/fluids/OceanSprayBindings.cpp#L92)。
- `settings()` → `dynamic`；[绑定实现 L89](../../../../src/modules/fluids/OceanSprayBindings.cpp#L89)。

## OceanSprayFrame

- `stepBuilder(water: dynamic, wake: dynamic, rate: int)` → `dynamic`；[绑定实现 L102](../../../../src/modules/fluids/OceanSprayBindings.cpp#L102)。
- `summary()` → `dynamic`；[绑定实现 L108](../../../../src/modules/fluids/OceanSprayBindings.cpp#L108)。

## OceanSprayPublication

- `publish()` → `dynamic`；[绑定实现 L160](../../../../src/modules/fluids/OceanSprayBindings.cpp#L160)。

## OceanSprayRenderer

- `draw()` → `dynamic`；[绑定实现 L157](../../../../src/modules/fluids/OceanSprayBindings.cpp#L157)。
- `frameBuilder(frame: OceanSprayFrame, view: dynamic)` → `dynamic`；[绑定实现 L150](../../../../src/modules/fluids/OceanSprayBindings.cpp#L150)。

## OceanSprayStepBuilder

- `addReceipt(id: int, receipt: OceanBoatReceipt)` → `dynamic`；[绑定实现 L121](../../../../src/modules/fluids/OceanSprayBindings.cpp#L121)。

## OceanWake

- `commitStep(step: OceanWakeStep)` → `dynamic`；[绑定实现 L42](../../../../src/modules/fluids/OceanInteractionBindings.cpp#L42)。
- `injectReceipt(receipt: OceanBoatReceipt, rate: int)` → `dynamic`；[绑定实现 L60](../../../../src/modules/fluids/OceanInteractionBindings.cpp#L60)。
- `prepareStep(frame: OceanSpectrumFrame, endTick: int, rate: int)` → `dynamic`；[绑定实现 L36](../../../../src/modules/fluids/OceanInteractionBindings.cpp#L36)。
- `recenter(x: float, z: float)` → `dynamic`；[绑定实现 L46](../../../../src/modules/fluids/OceanInteractionBindings.cpp#L46)。
- `sample(x: float, z: float)` → `dynamic`；[绑定实现 L52](../../../../src/modules/fluids/OceanInteractionBindings.cpp#L52)。
- `sampleSurface(frame: OceanSpectrumFrame, x: float, z: float)` → `dynamic`；[绑定实现 L48](../../../../src/modules/fluids/OceanInteractionBindings.cpp#L48)。

## OceanWakeBuilder

- `configure(object: dynamic)` → `dynamic`；[绑定实现 L24](../../../../src/modules/fluids/OceanInteractionBindings.cpp#L24)。
- `settings()` → `dynamic`；[绑定实现 L21](../../../../src/modules/fluids/OceanInteractionBindings.cpp#L21)。

## ShallowWater

- `clearColliders()` → `dynamic`；[绑定实现 L724](../../../../src/modules/fluids/Fluids.cpp#L724)。
- `depthAt(x: float, z: float)` → `dynamic`；[绑定实现 L731](../../../../src/modules/fluids/Fluids.cpp#L731)。
- `disturbAt(x: float, z: float, radius: float, heightDelta: float, radialSpeed: float)` → `dynamic`；[绑定实现 L682](../../../../src/modules/fluids/Fluids.cpp#L682)。
- `setColliderSphere(label: int, cx: float, cy: float, cz: float, radius: float, vx: float, vy: float, vz: float, displacementScale: float, dragScale: float)` → `dynamic`；[绑定实现 L706](../../../../src/modules/fluids/Fluids.cpp#L706)。
- `surfaceHeightAt(x: float, z: float)` → `dynamic`；[绑定实现 L729](../../../../src/modules/fluids/Fluids.cpp#L729)。
- `usedBackendFallback()` → `dynamic`；[绑定实现 L738](../../../../src/modules/fluids/Fluids.cpp#L738)。
- `usingGpu()` → `dynamic`；[绑定实现 L737](../../../../src/modules/fluids/Fluids.cpp#L737)。
- `velocityXAt(x: float, z: float)` → `dynamic`；[绑定实现 L732](../../../../src/modules/fluids/Fluids.cpp#L732)。
- `velocityZAt(x: float, z: float)` → `dynamic`；[绑定实现 L733](../../../../src/modules/fluids/Fluids.cpp#L733)。

## VolumeFluid

- `accumulateExternalForceZones(object: dynamic, fixedTimeSeconds: float)` → `dynamic`；[绑定实现 L267](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L267)。
- `accumulateWindZones(object: dynamic, fixedTimeSeconds: float)` → `dynamic`；[绑定实现 L260](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L260)。
- `actorMassProperties(actorGroup: int)` → `dynamic`；[绑定实现 L515](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L515)。
- `addRandomVelocity(intensity: float, seed: int)` → `dynamic`；[绑定实现 L496](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L496)。
- `applyActorGroupColors()` → `dynamic`；[绑定实现 L472](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L472)。
- `applyDataColors(channel: int, object: dynamic)` → `dynamic`；[绑定实现 L474](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L474)。
- `applyMaterialChannels()` → `dynamic`；[绑定实现 L612](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L612)。
- `applyMaterialChannelsWithColors(object: dynamic)` → `dynamic`；[绑定实现 L614](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L614)。
- `applyParticleDrag(particleIndex: int, x: float, y: float, z: float, stiffness: float, damping: float, seconds: float)` → `dynamic`；[绑定实现 L572](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L572)。
- `applyQueryColors(queryObject: dynamic, colorObject: dynamic, r: float, g: float, b: float, a: float, maxHitsPerQuery: int)` → `dynamic`；[绑定实现 L670](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L670)。
- `applyQueryColorsPreservingOutside(queryObject: dynamic, colorObject: dynamic, maxHitsPerQuery: int)` → `dynamic`；[绑定实现 L687](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L687)。
- `applyRandomColors(object: dynamic, seed: int)` → `dynamic`；[绑定实现 L485](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L485)。
- `applySolidColor(r: float, g: float, b: float, a: float)` → `dynamic`；[绑定实现 L466](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L466)。
- `applyVelocityColors(sensibility: float)` → `dynamic`；[绑定实现 L469](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L469)。
- `bindDynamicParticles(object: dynamic, colliderLabel: int, compliance: float, breakThreshold: float, constrainOrientation: bool)` → `dynamic`；[绑定实现 L330](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L330)。
- `bindStaticParticles(object: dynamic, colliderLabel: int, constrainOrientation: bool)` → `dynamic`；[绑定实现 L317](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L317)。
- `clear()` → `dynamic`；[绑定实现 L308](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L308)。
- `configureParticleEvents(capacity: int)` → `dynamic`；[绑定实现 L296](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L296)。
- `contacts()` → `dynamic`；[绑定实现 L749](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L749)。
- `debugParticleFrames(actorGroup: int, size: float, maxParticles: int)` → `dynamic`；[绑定实现 L382](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L382)。
- `debugParticleGrid(maxCells: int)` → `dynamic`；[绑定实现 L366](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L366)。
- `debugSdfSlice(colliderLabel: int, axis: int, slice: float, maxDistance: float, maxSamples: int)` → `dynamic`；[绑定实现 L443](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L443)。
- `drainParticleEvents()` → `dynamic`；[绑定实现 L304](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L304)。
- `emitBurst(object: dynamic, count: int)` → `dynamic`；[绑定实现 L752](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L752)。
- `getParticleCount()` → `dynamic`；[绑定实现 L761](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L761)。
- `grabContactParticles(colliderLabel: int, x: float, y: float, z: float, qx: float, qy: float, qz: float, qw: float, distanceThreshold: float)` → `dynamic`；[绑定实现 L581](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L581)。
- `killActorParticles(actorGroup: int)` → `dynamic`；[绑定实现 L564](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L564)。
- `killParticle(particleIndex: int)` → `dynamic`；[绑定实现 L309](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L309)。
- `overlapBox(x: float, y: float, z: float, hx: float, hy: float, hz: float, qx: float, qy: float, qz: float, qw: float)` → `dynamic`；[绑定实现 L633](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L633)。
- `overlapSphere(x: float, y: float, z: float, radius: float)` → `dynamic`；[绑定实现 L621](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L621)。
- `paintSphere(x: float, y: float, z: float, radius: float, material: dynamic)` → `dynamic`；[绑定实现 L626](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L626)。
- `particleImpostors(actorGroup: int, radiusScale: float, r: float, g: float, b: float, a: float, alpha: float, maxInstances: int)` → `dynamic`；[绑定实现 L421](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L421)。
- `particleInstances(actorGroup: int, sx: float, sy: float, sz: float, alpha: float, maxInstances: int)` → `dynamic`；[绑定实现 L400](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L400)。
- `queryBatch(object: dynamic, maxHitsPerQuery: int)` → `dynamic`；[绑定实现 L661](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L661)。
- `queryBox(x: float, y: float, z: float, hx: float, hy: float, hz: float, qx: float, qy: float, qz: float, qw: float, contactOffset: float, maxDistance: float, maxHits: int, phaseMask: int)` → `dynamic`；[绑定实现 L652](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L652)。
- `querySimplexes(object: dynamic, maxHitsPerQuery: int)` → `dynamic`；[绑定实现 L712](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L712)。
- `querySphere(x: float, y: float, z: float, radius: float, contactOffset: float, maxDistance: float, maxHits: int, phaseMask: int)` → `dynamic`；[绑定实现 L645](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L645)。
- `raycast(ox: float, oy: float, oz: float, dx: float, dy: float, dz: float, maxDistance: float, maxHits: int, phaseMask: int)` → `dynamic`；[绑定实现 L639](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L639)。
- `releaseGrabbedParticles(colliderLabel: int)` → `dynamic`；[绑定实现 L603](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L603)。
- `restore(object: dynamic)` → `dynamic`；[绑定实现 L284](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L284)。
- `sampleField(object: dynamic)` → `dynamic`；[绑定实现 L357](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L357)。
- `setActorCollisionFilter(actorGroup: int, collisionFilter: int)` → `dynamic`；[绑定实现 L537](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L537)。
- `setActorFilterCategory(actorGroup: int, category: int)` → `dynamic`；[绑定实现 L529](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L529)。
- `setActorSelfCollisions(actorGroup: int, enabled: bool)` → `dynamic`；[绑定实现 L557](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L557)。
- `setColliders(object: dynamic)` → `dynamic`；[绑定实现 L721](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L721)。
- `setGravity(x: float, y: float, z: float)` → `dynamic`；[绑定实现 L243](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L243)。
- `setHeightFieldColliders(object: dynamic)` → `dynamic`；[绑定实现 L735](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L735)。
- `setParticleExternalForces(object: dynamic)` → `dynamic`；[绑定实现 L253](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L253)。
- `setParticleWinds(object: dynamic)` → `dynamic`；[绑定实现 L246](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L246)。
- `setSdfColliders(object: dynamic)` → `dynamic`；[绑定实现 L728](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L728)。
- `setSimplexes(object: dynamic)` → `dynamic`；[绑定实现 L705](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L705)。
- `setStitches(object: dynamic)` → `dynamic`；[绑定实现 L350](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L350)。
- `snapshot()` → `dynamic`；[绑定实现 L281](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L281)。
- `stepWithThermalContacts(dt: float, substeps: int, object: dynamic)` → `dynamic`；[绑定实现 L274](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L274)。
- `teleportActor(currentObject: dynamic, targetObject: dynamic)` → `dynamic`；[绑定实现 L503](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L503)。
- `unbindStaticParticles(object: dynamic)` → `dynamic`；[绑定实现 L344](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L344)。
- `updateActorMaterial(actorGroup: int, emissionObject: dynamic)` → `dynamic`；[绑定实现 L546](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L546)。
- `updateGrabbedParticles(colliderLabel: int, x: float, y: float, z: float, qx: float, qy: float, qz: float, qw: float)` → `dynamic`；[绑定实现 L592](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L592)。
- `updateSdfColliderPoses(object: dynamic)` → `dynamic`；[绑定实现 L742](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L742)。

## VolumeFluidContactTracker

- `reset()` → `dynamic`；[绑定实现 L18](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L18)。

## VolumeFluidCoupling

- `attach(body: Body3D, object: dynamic)` → `dynamic`；[绑定实现 L95](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L95)。
- `attachSdf(body: Body3D, object: dynamic)` → `dynamic`；[绑定实现 L108](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L108)。
- `detach(label: int)` → `dynamic`；[绑定实现 L121](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L121)。
- `lastClampedBodyCount()` → `int`；[绑定实现 L125](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L125)。
- `setImpulseLimits(linear: float, angular: float)` → `dynamic`；[绑定实现 L122](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L122)。
- `stepWithThermalContacts(world: World3D, fluid: VolumeFluid, dt: float, substeps: int, object: dynamic)` → `dynamic`；[绑定实现 L136](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L136)。

## VolumeFluidDiffuse

- `clear()` → `dynamic`；[绑定实现 L92](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L92)。
- `getAvailableCapacity()` → `dynamic`；[绑定实现 L91](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L91)。
- `getParticleCount()` → `dynamic`；[绑定实现 L90](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L90)。
- `restore(object: dynamic)` → `dynamic`；[绑定实现 L69](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L69)。
- `snapshot()` → `dynamic`；[绑定实现 L66](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L66)。

## VolumeFluidEmitter

- `advanceBurst(solver: VolumeFluid, object: dynamic, count: int, threshold: float)` → `dynamic`；[绑定实现 L223](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L223)。
- `emitParticle(solver: VolumeFluid, object: dynamic, offset: float, dt: float)` → `dynamic`；[绑定实现 L195](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L195)。

## VolumeFluidFoam

- `advanceFromActor(fluid: VolumeFluid, pool: VolumeFluidDiffuse, dt: float, actorGroup: int)` → `dynamic`；[绑定实现 L40](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L40)。
- `advanceFromActorInterpolated(fluid: VolumeFluid, pool: VolumeFluidDiffuse, dt: float, actorGroup: int, alpha: float)` → `dynamic`；[绑定实现 L52](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L52)。
- `restore(object: dynamic)` → `dynamic`；[绑定实现 L24](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L24)。
- `snapshot()` → `dynamic`；[绑定实现 L21](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L21)。

## VolumeFluidJetEmitter

- `advanceMoving(solver: VolumeFluid, object: dynamic, begin: dynamic, end: dynamic, dt: float, limit: int, threshold: float, inheritVelocity: float)` → `dynamic`；[绑定实现 L154](../../../../src/modules/fluids/VolumeFluidBindings.cpp#L154)。

## 接收者见绑定源码

- `composeVolumeEmitterShapes(baseObject: dynamic, shapesObject: dynamic)` → `dynamic`；[绑定实现 L221](../../../../src/modules/fluids/VolumeFluidFactoryBindings.cpp#L221)。
- `fluidRendererSettingsDefaults()` → `dynamic`；[绑定实现 L446](../../../../src/modules/fluids/Fluids.cpp#L446)。
- `getName()` → `string`；[绑定实现 L815](../../../../src/modules/fluids/Fluids.cpp#L815)。
- `getRendererCount()` → `int`；[绑定实现 L819](../../../../src/modules/fluids/Fluids.cpp#L819)。
- `getShallowWaterCount()` → `int`；[绑定实现 L821](../../../../src/modules/fluids/Fluids.cpp#L821)。
- `getSimulatorCount()` → `int`；[绑定实现 L817](../../../../src/modules/fluids/Fluids.cpp#L817)。
- `newSimulator(maxParticles: int)` → `FluidSim`；[绑定实现 L816](../../../../src/modules/fluids/Fluids.cpp#L816)。
- `newSurfaceRenderer(width: int, height: int)` → `FluidSurface`；[绑定实现 L818](../../../../src/modules/fluids/Fluids.cpp#L818)。
- `prepareVolumeFluidEmitterBlueprint3D(object: dynamic)` → `dynamic`；[绑定实现 L248](../../../../src/modules/fluids/VolumeFluidFactoryBindings.cpp#L248)。
- `prepareVolumeGranularEmitterBlueprint3D(object: dynamic)` → `dynamic`；[绑定实现 L262](../../../../src/modules/fluids/VolumeFluidFactoryBindings.cpp#L262)。
- `sdfField3DBlobFromModel(model: ModelData, meshIndex: int, sx: float, sy: float, sz: float, resolution: int)` → `dynamic`；[绑定实现 L75](../../../../src/modules/fluids/VolumeFluidFactoryBindings.cpp#L75)。
- `volumeColliderDefaults()` → `dynamic`；[绑定实现 L16](../../../../src/modules/fluids/VolumeFluidFactoryBindings.cpp#L16)。
- `volumeEmissionFromCube(sx: float, sy: float, sz: float, spacing: float, surface: bool)` → `dynamic`；[绑定实现 L194](../../../../src/modules/fluids/VolumeFluidFactoryBindings.cpp#L194)。
- `volumeEmissionFromDisk(radius: float, spacing: float, edgeEmission: bool)` → `dynamic`；[绑定实现 L210](../../../../src/modules/fluids/VolumeFluidFactoryBindings.cpp#L210)。
- `volumeEmissionFromEdge(length: float, spacing: float, radialVelocityDegrees: float)` → `dynamic`；[绑定实现 L202](../../../../src/modules/fluids/VolumeFluidFactoryBindings.cpp#L202)。
- `volumeEmissionFromImage(image: ImageData, pixelScale: float, maximumSize: float, spacing: float, threshold: float, srgb: bool)` → `dynamic`；[绑定实现 L153](../../../../src/modules/fluids/VolumeFluidFactoryBindings.cpp#L153)。
- `volumeEmissionFromModel(model: ModelData, meshIndex: int, sx: float, sy: float, sz: float, spacing: float)` → `dynamic`；[绑定实现 L119](../../../../src/modules/fluids/VolumeFluidFactoryBindings.cpp#L119)。
- `volumeEmissionFromSphere(radius: float, spacing: float, surface: bool)` → `dynamic`；[绑定实现 L186](../../../../src/modules/fluids/VolumeFluidFactoryBindings.cpp#L186)。
- `volumeEmitterBlueprintMetrics(resolution: float, restDensity: float, smoothing: float)` → `dynamic`；[绑定实现 L272](../../../../src/modules/fluids/VolumeFluidFactoryBindings.cpp#L272)。
- `volumeFluidEmitterBlueprintDefaults()` → `dynamic`；[绑定实现 L244](../../../../src/modules/fluids/VolumeFluidFactoryBindings.cpp#L244)。
- `volumeGranularEmitterBlueprintDefaults()` → `dynamic`；[绑定实现 L258](../../../../src/modules/fluids/VolumeFluidFactoryBindings.cpp#L258)。
- `volumeHeightFieldColliderDefaults()` → `dynamic`；[绑定实现 L24](../../../../src/modules/fluids/VolumeFluidFactoryBindings.cpp#L24)。
- `volumeSdfColliderDefaults()` → `dynamic`；[绑定实现 L19](../../../../src/modules/fluids/VolumeFluidFactoryBindings.cpp#L19)。
- `volumeSdfColliderFromModel(model: ModelData, meshIndex: int, sx: float, sy: float, sz: float, resolution: int)` → `dynamic`；[绑定实现 L33](../../../../src/modules/fluids/VolumeFluidFactoryBindings.cpp#L33)。
- `volumeSdfPoseDefaults()` → `dynamic`；[绑定实现 L29](../../../../src/modules/fluids/VolumeFluidFactoryBindings.cpp#L29)。
- `volumeThermalRuleDefaults()` → `dynamic`；[绑定实现 L9](../../../../src/modules/fluids/VolumeFluidFactoryBindings.cpp#L9)。
- `volumeWindZoneDefaults()` → `dynamic`；[绑定实现 L13](../../../../src/modules/fluids/VolumeFluidFactoryBindings.cpp#L13)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
