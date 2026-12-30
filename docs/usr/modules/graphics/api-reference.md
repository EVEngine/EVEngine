# graphics：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## AmbientOcclusion

- `applyFromDepthTo(gfx: Graphics, linearDepth: Texture, dest: Canvas)` → `void`；[绑定实现 L1379](../../../../src/modules/graphics/Graphics.cpp#L1379)。
- `applyOverlayTo(gfx: Graphics, aoMap: Texture, dest: Canvas)` → `void`；[绑定实现 L1377](../../../../src/modules/graphics/Graphics.cpp#L1377)。
- `getBias()` → `float`；[绑定实现 L1363](../../../../src/modules/graphics/Graphics.cpp#L1363)。
- `getBlurShader()` → `Shader`；[绑定实现 L1385](../../../../src/modules/graphics/Graphics.cpp#L1385)。
- `getDownscale()` → `float`；[绑定实现 L1370](../../../../src/modules/graphics/Graphics.cpp#L1370)。
- `getFromDepthShader()` → `Shader`；[绑定实现 L1387](../../../../src/modules/graphics/Graphics.cpp#L1387)。
- `getGtaoShader()` → `Shader`；[绑定实现 L1384](../../../../src/modules/graphics/Graphics.cpp#L1384)。
- `getHbaoShader()` → `Shader`；[绑定实现 L1383](../../../../src/modules/graphics/Graphics.cpp#L1383)。
- `getIntensity()` → `float`；[绑定实现 L1364](../../../../src/modules/graphics/Graphics.cpp#L1364)。
- `getMode()` → `string`；[绑定实现 L1355](../../../../src/modules/graphics/Graphics.cpp#L1355)。
- `getOverlayShader()` → `Shader`；[绑定实现 L1386](../../../../src/modules/graphics/Graphics.cpp#L1386)。
- `getPower()` → `float`；[绑定实现 L1365](../../../../src/modules/graphics/Graphics.cpp#L1365)。
- `getQuality()` → `string`；[绑定实现 L1353](../../../../src/modules/graphics/Graphics.cpp#L1353)。
- `getRadius()` → `float`；[绑定实现 L1362](../../../../src/modules/graphics/Graphics.cpp#L1362)。
- `getSsaoShader()` → `Shader`；[绑定实现 L1382](../../../../src/modules/graphics/Graphics.cpp#L1382)。
- `hasParam(name: string)` → `bool`；[绑定实现 L1366](../../../../src/modules/graphics/Graphics.cpp#L1366)。
- `setThickness(thickness: float)` → `void`；[绑定实现 L1361](../../../../src/modules/graphics/Graphics.cpp#L1361)。

## AntiAliasing

- `getFxaaShader()` → `Shader`；[绑定实现 L1500](../../../../src/modules/graphics/Graphics.cpp#L1500)。
- `getMode()` → `string`；[绑定实现 L1489](../../../../src/modules/graphics/Graphics.cpp#L1489)。
- `getNfaaShader()` → `Shader`；[绑定实现 L1503](../../../../src/modules/graphics/Graphics.cpp#L1503)。
- `getQuality()` → `string`；[绑定实现 L1487](../../../../src/modules/graphics/Graphics.cpp#L1487)。
- `getSmaaShader()` → `Shader`；[绑定实现 L1501](../../../../src/modules/graphics/Graphics.cpp#L1501)。
- `getSsaaShader()` → `Shader`；[绑定实现 L1502](../../../../src/modules/graphics/Graphics.cpp#L1502)。
- `hasParam(name: string)` → `bool`；[绑定实现 L1490](../../../../src/modules/graphics/Graphics.cpp#L1490)。

## Camera2D

- `clearPixelConfig()` → `void`；[绑定实现 L432](../../../../src/modules/graphics/Graphics.cpp#L432)。
- `getPixelPerfect()` → `bool`；[绑定实现 L434](../../../../src/modules/graphics/Graphics.cpp#L434)。
- `getPixelRefHeight()` → `int`；[绑定实现 L442](../../../../src/modules/graphics/Graphics.cpp#L442)。
- `getPixelRefWidth()` → `int`；[绑定实现 L441](../../../../src/modules/graphics/Graphics.cpp#L441)。
- `getPixelScale()` → `int`；[绑定实现 L443](../../../../src/modules/graphics/Graphics.cpp#L443)。
- `getPixelSnap()` → `bool`；[绑定实现 L436](../../../../src/modules/graphics/Graphics.cpp#L436)。
- `getPixelsPerUnit()` → `float`；[绑定实现 L440](../../../../src/modules/graphics/Graphics.cpp#L440)。
- `getZoom()` → `float`；[绑定实现 L427](../../../../src/modules/graphics/Graphics.cpp#L427)。
- `screenToWorldY(screenX: float, screenY: float, viewW: float, viewH: float)` → `float`；[绑定实现 L445](../../../../src/modules/graphics/Graphics.cpp#L445)。
- `worldToScreenX(worldX: float, worldY: float, viewW: float, viewH: float)` → `float`；[绑定实现 L446](../../../../src/modules/graphics/Graphics.cpp#L446)。
- `worldToScreenY(worldX: float, worldY: float, viewW: float, viewH: float)` → `float`；[绑定实现 L447](../../../../src/modules/graphics/Graphics.cpp#L447)。

## Camera3D

- `clearPixelConfig()` → `void`；[绑定实现 L502](../../../../src/modules/graphics/Graphics.cpp#L502)。
- `getEyeY()` → `float`；[绑定实现 L485](../../../../src/modules/graphics/Graphics.cpp#L485)。
- `getEyeZ()` → `float`；[绑定实现 L486](../../../../src/modules/graphics/Graphics.cpp#L486)。
- `getOrthoHeight()` → `float`；[绑定实现 L497](../../../../src/modules/graphics/Graphics.cpp#L497)。
- `getPixelRefHeight()` → `int`；[绑定实现 L508](../../../../src/modules/graphics/Graphics.cpp#L508)。
- `getPixelRefWidth()` → `int`；[绑定实现 L507](../../../../src/modules/graphics/Graphics.cpp#L507)。
- `getPixelScale()` → `int`；[绑定实现 L509](../../../../src/modules/graphics/Graphics.cpp#L509)。
- `getPixelSnap()` → `bool`；[绑定实现 L505](../../../../src/modules/graphics/Graphics.cpp#L505)。
- `getPixelsPerUnit()` → `float`；[绑定实现 L506](../../../../src/modules/graphics/Graphics.cpp#L506)。
- `getScreenRayDirX()` → `float`；[绑定实现 L561](../../../../src/modules/graphics/Graphics.cpp#L561)。
- `getScreenRayDirY()` → `float`；[绑定实现 L562](../../../../src/modules/graphics/Graphics.cpp#L562)。
- `getScreenRayDirZ()` → `float`；[绑定实现 L563](../../../../src/modules/graphics/Graphics.cpp#L563)。
- `getScreenRayOriginX()` → `float`；[绑定实现 L558](../../../../src/modules/graphics/Graphics.cpp#L558)。
- `getScreenRayOriginY()` → `float`；[绑定实现 L559](../../../../src/modules/graphics/Graphics.cpp#L559)。
- `getScreenRayOriginZ()` → `float`；[绑定实现 L560](../../../../src/modules/graphics/Graphics.cpp#L560)。
- `getTargetY()` → `float`；[绑定实现 L489](../../../../src/modules/graphics/Graphics.cpp#L489)。
- `getTargetZ()` → `float`；[绑定实现 L490](../../../../src/modules/graphics/Graphics.cpp#L490)。
- `hasPixelConfig()` → `bool`；[绑定实现 L503](../../../../src/modules/graphics/Graphics.cpp#L503)。
- `isOrthographic()` → `bool`；[绑定实现 L496](../../../../src/modules/graphics/Graphics.cpp#L496)。
- `setActive(active: bool)` → `void`；[绑定实现 L529](../../../../src/modules/graphics/Graphics.cpp#L529)。
- `snapToPixelGrid(viewWidth: int, viewHeight: int)` → `void`；[绑定实现 L518](../../../../src/modules/graphics/Graphics.cpp#L518)。

## ContactShadow

- `getIntensity()` → `float`；[绑定实现 L1401](../../../../src/modules/graphics/Graphics.cpp#L1401)。
- `getLength()` → `float`；[绑定实现 L1399](../../../../src/modules/graphics/Graphics.cpp#L1399)。
- `getQuality()` → `string`；[绑定实现 L1392](../../../../src/modules/graphics/Graphics.cpp#L1392)。
- `getStartBias()` → `float`；[绑定实现 L1402](../../../../src/modules/graphics/Graphics.cpp#L1402)。
- `getStepCount()` → `int`；[绑定实现 L1403](../../../../src/modules/graphics/Graphics.cpp#L1403)。
- `setLength(length: float)` → `void`；[绑定实现 L1395](../../../../src/modules/graphics/Graphics.cpp#L1395)。
- `setStartBias(bias: float)` → `void`；[绑定实现 L1398](../../../../src/modules/graphics/Graphics.cpp#L1398)。
- `setThickness(thickness: float)` → `void`；[绑定实现 L1396](../../../../src/modules/graphics/Graphics.cpp#L1396)。

## GBuffer

- `getAlbedoTexture()` → `Texture`；[绑定实现 L806](../../../../src/modules/graphics/Graphics.cpp#L806)。
- `getBuffer(name: string)` → `Texture`；[绑定实现 L808](../../../../src/modules/graphics/Graphics.cpp#L808)。
- `hasBuffer(name: string)` → `bool`；[绑定实现 L807](../../../../src/modules/graphics/Graphics.cpp#L807)。

## GlobalIllumination

- `applyFromDepthTo(gfx: Graphics, packedAlbedo: Texture, dest: Canvas)` → `void`；[绑定实现 L1452](../../../../src/modules/graphics/Graphics.cpp#L1452)。
- `getIntensity()` → `float`；[绑定实现 L1444](../../../../src/modules/graphics/Graphics.cpp#L1444)。
- `getQuality()` → `string`；[绑定实现 L1435](../../../../src/modules/graphics/Graphics.cpp#L1435)。
- `getRadius()` → `float`；[绑定实现 L1443](../../../../src/modules/graphics/Graphics.cpp#L1443)。
- `hasParam(name: string)` → `bool`；[绑定实现 L1447](../../../../src/modules/graphics/Graphics.cpp#L1447)。
- `setThickness(thickness: float)` → `void`；[绑定实现 L1439](../../../../src/modules/graphics/Graphics.cpp#L1439)。

## GrassField

- `bakePlane(sizeX: float, sizeZ: float, segX: int, segZ: int, params: BakeParams)` → `void`；[绑定实现 L1052](../../../../src/modules/graphics/Graphics.cpp#L1052)。
- `getAtlas()` → `Texture`；[绑定实现 L1066](../../../../src/modules/graphics/Graphics.cpp#L1066)。
- `getDenseCount()` → `int`；[绑定实现 L1067](../../../../src/modules/graphics/Graphics.cpp#L1067)。
- `getDenseMesh()` → `Mesh`；[绑定实现 L1063](../../../../src/modules/graphics/Graphics.cpp#L1063)。
- `getFrameDuration()` → `float`；[绑定实现 L1057](../../../../src/modules/graphics/Graphics.cpp#L1057)。
- `getSparseCount()` → `int`；[绑定实现 L1068](../../../../src/modules/graphics/Graphics.cpp#L1068)。
- `getSparseMesh()` → `Mesh`；[绑定实现 L1064](../../../../src/modules/graphics/Graphics.cpp#L1064)。
- `setFrameDuration(seconds: float)` → `void`；[绑定实现 L1056](../../../../src/modules/graphics/Graphics.cpp#L1056)。

## Light2D

- `getDirX()` → `float`；[绑定实现 L457](../../../../src/modules/graphics/Graphics.cpp#L457)。
- `getDirY()` → `float`；[绑定实现 L458](../../../../src/modules/graphics/Graphics.cpp#L458)。
- `getRadius()` → `float`；[绑定实现 L461](../../../../src/modules/graphics/Graphics.cpp#L461)。
- `getType()` → `string`；[绑定实现 L452](../../../../src/modules/graphics/Graphics.cpp#L452)。
- `getVolumetric()` → `bool`；[绑定实现 L469](../../../../src/modules/graphics/Graphics.cpp#L469)。
- `getVolumetricIntensity()` → `float`；[绑定实现 L471](../../../../src/modules/graphics/Graphics.cpp#L471)。
- `getVolumetricOnly()` → `bool`；[绑定实现 L473](../../../../src/modules/graphics/Graphics.cpp#L473)。
- `setCanvas(canvas: Canvas)` → `void`；[绑定实现 L474](../../../../src/modules/graphics/Graphics.cpp#L474)。
- `setEnabled(enabled: bool)` → `void`；[绑定实现 L466](../../../../src/modules/graphics/Graphics.cpp#L466)。
- `setVolumetricIntensity(intensity: float)` → `void`；[绑定实现 L470](../../../../src/modules/graphics/Graphics.cpp#L470)。
- `setVolumetricOnly(enabled: bool)` → `void`；[绑定实现 L472](../../../../src/modules/graphics/Graphics.cpp#L472)。

## Light3D

- `getCastShadow()` → `bool`；[绑定实现 L587](../../../../src/modules/graphics/Graphics.cpp#L587)。
- `getDirX()` → `float`；[绑定实现 L574](../../../../src/modules/graphics/Graphics.cpp#L574)。
- `getDirY()` → `float`；[绑定实现 L575](../../../../src/modules/graphics/Graphics.cpp#L575)。
- `getDirZ()` → `float`；[绑定实现 L576](../../../../src/modules/graphics/Graphics.cpp#L576)。
- `getRadius()` → `float`；[绑定实现 L579](../../../../src/modules/graphics/Graphics.cpp#L579)。
- `getShadowBias()` → `float`；[绑定实现 L591](../../../../src/modules/graphics/Graphics.cpp#L591)。
- `getShadowStrength()` → `float`；[绑定实现 L593](../../../../src/modules/graphics/Graphics.cpp#L593)。
- `getType()` → `string`；[绑定实现 L568](../../../../src/modules/graphics/Graphics.cpp#L568)。
- `getVolumetric()` → `bool`；[绑定实现 L595](../../../../src/modules/graphics/Graphics.cpp#L595)。
- `getVolumetricIntensity()` → `float`；[绑定实现 L597](../../../../src/modules/graphics/Graphics.cpp#L597)。
- `getVolumetricOnly()` → `bool`；[绑定实现 L599](../../../../src/modules/graphics/Graphics.cpp#L599)。
- `getZ()` → `float`；[绑定实现 L572](../../../../src/modules/graphics/Graphics.cpp#L572)。
- `setEnabled(enabled: bool)` → `void`；[绑定实现 L584](../../../../src/modules/graphics/Graphics.cpp#L584)。
- `setShadowBias(bias: float)` → `void`；[绑定实现 L590](../../../../src/modules/graphics/Graphics.cpp#L590)。
- `setShadowStrength(strength: float)` → `void`；[绑定实现 L592](../../../../src/modules/graphics/Graphics.cpp#L592)。
- `setVolumetricIntensity(intensity: float)` → `void`；[绑定实现 L596](../../../../src/modules/graphics/Graphics.cpp#L596)。
- `setVolumetricOnly(enabled: bool)` → `void`；[绑定实现 L598](../../../../src/modules/graphics/Graphics.cpp#L598)。

## Material

- `getAlbedoTexture()` → `Texture`；[绑定实现 L666](../../../../src/modules/graphics/Graphics.cpp#L666)。
- `getAlbedoUvOffsetV()` → `float`；[绑定实现 L671](../../../../src/modules/graphics/Graphics.cpp#L671)。
- `getAlbedoUvScaleV()` → `float`；[绑定实现 L676](../../../../src/modules/graphics/Graphics.cpp#L676)。
- `getCastShadow()` → `bool`；[绑定实现 L771](../../../../src/modules/graphics/Graphics.cpp#L771)。
- `getHair()` → `bool`；[绑定实现 L777](../../../../src/modules/graphics/Graphics.cpp#L777)。
- `getHeightTexture()` → `Texture`；[绑定实现 L684](../../../../src/modules/graphics/Graphics.cpp#L684)。
- `getMetallic()` → `float`；[绑定实现 L763](../../../../src/modules/graphics/Graphics.cpp#L763)。
- `getReceiveShadow()` → `bool`；[绑定实现 L773](../../../../src/modules/graphics/Graphics.cpp#L773)。
- `getShadingModel()` → `string`；[绑定实现 L650](../../../../src/modules/graphics/Graphics.cpp#L650)。
- `hasParam(name: string)` → `bool`；[绑定实现 L794](../../../../src/modules/graphics/Graphics.cpp#L794)。
- `setAlbedoUvRotation(radians: float)` → `dynamic`；[绑定实现 L677](../../../../src/modules/graphics/Graphics.cpp#L677)。
- `setClearcoat(factor: float, roughness: float)` → `dynamic`；[绑定实现 L659](../../../../src/modules/graphics/Graphics.cpp#L659)。
- `setReceiveShadow(receive: bool)` → `void`；[绑定实现 L772](../../../../src/modules/graphics/Graphics.cpp#L772)。
- `setTint(r: float, g: float, b: float, a: float)` → `void`；[绑定实现 L761](../../../../src/modules/graphics/Graphics.cpp#L761)。

## Mesh

- `clearMorphWeights()` → `void`；[绑定实现 L21](../../../../src/modules/graphics/GraphicsMeshBindings.cpp#L21)。
- `getIndexCount()` → `dynamic`；[绑定实现 L15](../../../../src/modules/graphics/GraphicsMeshBindings.cpp#L15)。
- `getMorphCount()` → `int`；[绑定实现 L16](../../../../src/modules/graphics/GraphicsMeshBindings.cpp#L16)。
- `getMorphName(index: int)` → `string`；[绑定实现 L17](../../../../src/modules/graphics/GraphicsMeshBindings.cpp#L17)。
- `getMorphWeight(name: string)` → `float`；[绑定实现 L20](../../../../src/modules/graphics/GraphicsMeshBindings.cpp#L20)。
- `getVertexCount()` → `int`；[绑定实现 L14](../../../../src/modules/graphics/GraphicsMeshBindings.cpp#L14)。
- `hasMorph(name: string)` → `bool`；[绑定实现 L18](../../../../src/modules/graphics/GraphicsMeshBindings.cpp#L18)。
- `hasMorphData()` → `bool`；[绑定实现 L22](../../../../src/modules/graphics/GraphicsMeshBindings.cpp#L22)。
- `isMorphDirty()` → `bool`；[绑定实现 L23](../../../../src/modules/graphics/GraphicsMeshBindings.cpp#L23)。
- `setMorphWeight(name: string, weight: float)` → `bool`；[绑定实现 L19](../../../../src/modules/graphics/GraphicsMeshBindings.cpp#L19)。

## Outline

- `getColorB()` → `float`；[绑定实现 L1412](../../../../src/modules/graphics/Graphics.cpp#L1412)。
- `getColorG()` → `float`；[绑定实现 L1411](../../../../src/modules/graphics/Graphics.cpp#L1411)。
- `getColorR()` → `float`；[绑定实现 L1410](../../../../src/modules/graphics/Graphics.cpp#L1410)。
- `getDepthSensitivity()` → `float`；[绑定实现 L1418](../../../../src/modules/graphics/Graphics.cpp#L1418)。
- `getDepthThreshold()` → `float`；[绑定实现 L1416](../../../../src/modules/graphics/Graphics.cpp#L1416)。
- `getNormalThreshold()` → `float`；[绑定实现 L1420](../../../../src/modules/graphics/Graphics.cpp#L1420)。
- `hasParam(name: string)` → `bool`；[绑定实现 L1424](../../../../src/modules/graphics/Graphics.cpp#L1424)。
- `setDepthSensitivity(sensitivity: float)` → `void`；[绑定实现 L1417](../../../../src/modules/graphics/Graphics.cpp#L1417)。
- `setDepthThreshold(threshold: float)` → `void`；[绑定实现 L1415](../../../../src/modules/graphics/Graphics.cpp#L1415)。
- `setNormalThreshold(threshold: float)` → `void`；[绑定实现 L1419](../../../../src/modules/graphics/Graphics.cpp#L1419)。

## Quad

- `setViewport(x: int, y: int, w: int, h: int)` → `void`；[绑定实现 L386](../../../../src/modules/graphics/Graphics.cpp#L386)。

## RenderControl

- `getPassCount()` → `int`；[绑定实现 L868](../../../../src/modules/graphics/Graphics.cpp#L868)。
- `getPassName(index: int)` → `string`；[绑定实现 L869](../../../../src/modules/graphics/Graphics.cpp#L869)。
- `hasPass(name: string)` → `bool`；[绑定实现 L870](../../../../src/modules/graphics/Graphics.cpp#L870)。
- `isCompiled()` → `bool`；[绑定实现 L867](../../../../src/modules/graphics/Graphics.cpp#L867)。

## Renderable3D

- `clearMeshLod()` → `void`；[绑定实现 L103](../../../../src/modules/graphics/Renderable3DBindings.cpp#L103)。
- `clearParts()` → `void`；[绑定实现 L61](../../../../src/modules/graphics/Renderable3DBindings.cpp#L61)。
- `getDecalLayer()` → `int`；[绑定实现 L93](../../../../src/modules/graphics/Renderable3DBindings.cpp#L93)。
- `getHair()` → `bool`；[绑定实现 L67](../../../../src/modules/graphics/Renderable3DBindings.cpp#L67)。
- `getMaterial()` → `Material`；[绑定实现 L52](../../../../src/modules/graphics/Renderable3DBindings.cpp#L52)。
- `getMeshLodCount()` → `int`；[绑定实现 L104](../../../../src/modules/graphics/Renderable3DBindings.cpp#L104)。
- `getMeshLodLevelAtDistance(distance: float)` → `int`；[绑定实现 L105](../../../../src/modules/graphics/Renderable3DBindings.cpp#L105)。
- `getMetallic()` → `float`；[绑定实现 L73](../../../../src/modules/graphics/Renderable3DBindings.cpp#L73)。
- `getParallaxMaxLayers()` → `float`；[绑定实现 L83](../../../../src/modules/graphics/Renderable3DBindings.cpp#L83)。
- `getParallaxMinLayers()` → `float`；[绑定实现 L82](../../../../src/modules/graphics/Renderable3DBindings.cpp#L82)。
- `getParallaxScale()` → `float`；[绑定实现 L81](../../../../src/modules/graphics/Renderable3DBindings.cpp#L81)。
- `getPartCount()` → `int`；[绑定实现 L62](../../../../src/modules/graphics/Renderable3DBindings.cpp#L62)。
- `getPartMaterial(index: int)` → `Material`；[绑定实现 L65](../../../../src/modules/graphics/Renderable3DBindings.cpp#L65)。
- `getPartMesh(index: int)` → `Mesh`；[绑定实现 L64](../../../../src/modules/graphics/Renderable3DBindings.cpp#L64)。
- `getPartName(index: int)` → `string`；[绑定实现 L63](../../../../src/modules/graphics/Renderable3DBindings.cpp#L63)。
- `getReceivesDecals()` → `bool`；[绑定实现 L89](../../../../src/modules/graphics/Renderable3DBindings.cpp#L89)。
- `getTexCellBombRotation()` → `float`；[绑定实现 L79](../../../../src/modules/graphics/Renderable3DBindings.cpp#L79)。
- `getTexCellBombScale()` → `float`；[绑定实现 L77](../../../../src/modules/graphics/Renderable3DBindings.cpp#L77)。
- `getTexCellBombStrength()` → `float`；[绑定实现 L78](../../../../src/modules/graphics/Renderable3DBindings.cpp#L78)。
- `getXRayHighlight()` → `bool`；[绑定实现 L56](../../../../src/modules/graphics/Renderable3DBindings.cpp#L56)。
- `getXRayShader()` → `Shader`；[绑定实现 L54](../../../../src/modules/graphics/Renderable3DBindings.cpp#L54)。
- `getYaw()` → `float`；[绑定实现 L20](../../../../src/modules/graphics/Renderable3DBindings.cpp#L20)。
- `setDecalLayer(layer: int)` → `dynamic`；[绑定实现 L90](../../../../src/modules/graphics/Renderable3DBindings.cpp#L90)。
- `setPackedNormalMask(enabled: bool)` → `void`；[绑定实现 L48](../../../../src/modules/graphics/Renderable3DBindings.cpp#L48)。
- `setReceiveShadow(receive: bool)` → `void`；[绑定实现 L98](../../../../src/modules/graphics/Renderable3DBindings.cpp#L98)。
- `setReceivesDecals(receive: bool)` → `void`；[绑定实现 L88](../../../../src/modules/graphics/Renderable3DBindings.cpp#L88)。
- `setTint(r: float, g: float, b: float, a: float)` → `void`；[绑定实现 L68](../../../../src/modules/graphics/Renderable3DBindings.cpp#L68)。
- `setYaw(yaw: float)` → `void`；[绑定实现 L19](../../../../src/modules/graphics/Renderable3DBindings.cpp#L19)。

## ScreenSpaceReflection

- `applyFromSceneTo(gfx: Graphics, sceneColor: Texture, hwDepth: Texture, worldNormal: Texture, albedo: Texture, dest: Canvas)` → `void`；[绑定实现 L1478](../../../../src/modules/graphics/Graphics.cpp#L1478)。
- `getQuality()` → `string`；[绑定实现 L1463](../../../../src/modules/graphics/Graphics.cpp#L1463)。
- `getStrength()` → `float`；[绑定实现 L1471](../../../../src/modules/graphics/Graphics.cpp#L1471)。
- `hasParam(name: string)` → `bool`；[绑定实现 L1474](../../../../src/modules/graphics/Graphics.cpp#L1474)。
- `setEnabled(enabled: bool)` → `void`；[绑定实现 L1460](../../../../src/modules/graphics/Graphics.cpp#L1460)。
- `setMaxDistance(meters: float)` → `void`；[绑定实现 L1464](../../../../src/modules/graphics/Graphics.cpp#L1464)。
- `setMaxSteps(steps: int)` → `void`；[绑定实现 L1466](../../../../src/modules/graphics/Graphics.cpp#L1466)。
- `setStepLength(meters: float)` → `void`；[绑定实现 L1465](../../../../src/modules/graphics/Graphics.cpp#L1465)。
- `setStrength(strength: float)` → `void`；[绑定实现 L1468](../../../../src/modules/graphics/Graphics.cpp#L1468)。
- `setThickness(meters: float)` → `void`；[绑定实现 L1467](../../../../src/modules/graphics/Graphics.cpp#L1467)。

## Shader

- `declareFloat(name: string)` → `int`；[绑定实现 L400](../../../../src/modules/graphics/Graphics.cpp#L400)。
- `declareMatrix(name: string)` → `int`；[绑定实现 L404](../../../../src/modules/graphics/Graphics.cpp#L404)。
- `declareVec2(name: string)` → `int`；[绑定实现 L401](../../../../src/modules/graphics/Graphics.cpp#L401)。
- `declareVec3(name: string)` → `int`；[绑定实现 L402](../../../../src/modules/graphics/Graphics.cpp#L402)。
- `declareVec4(name: string)` → `int`；[绑定实现 L403](../../../../src/modules/graphics/Graphics.cpp#L403)。
- `getUniformIndex(name: string)` → `int`；[绑定实现 L415](../../../../src/modules/graphics/Graphics.cpp#L415)。
- `hasUniform(name: string)` → `bool`；[绑定实现 L414](../../../../src/modules/graphics/Graphics.cpp#L414)。
- `sendVec2(name: string, x: float, y: float)` → `void`；[绑定实现 L406](../../../../src/modules/graphics/Graphics.cpp#L406)。
- `sendVec3(name: string, x: float, y: float, z: float)` → `void`；[绑定实现 L407](../../../../src/modules/graphics/Graphics.cpp#L407)。
- `sendVec4(name: string, x: float, y: float, z: float, w: float)` → `void`；[绑定实现 L408](../../../../src/modules/graphics/Graphics.cpp#L408)。

## VegetationRuntime

- `restoreField(document: dynamic)` → `dynamic`；[绑定实现 L85](../../../../src/modules/graphics/VegetationRuntimeBindings.cpp#L85)。

## Volumetric

- `applyFogTo(gfx: Graphics, linearDepth: Texture, dest: Canvas)` → `void`；[绑定实现 L921](../../../../src/modules/graphics/Graphics.cpp#L921)。
- `applyFromSceneTo(gfx: Graphics, scene: Texture, dest: Canvas)` → `void`；[绑定实现 L906](../../../../src/modules/graphics/Graphics.cpp#L906)。
- `drawOccluderSolid(gfx: Graphics, x: float, y: float, w: float, h: float)` → `void`；[绑定实现 L900](../../../../src/modules/graphics/Graphics.cpp#L900)。
- `drawOccluderTexture(gfx: Graphics, texture: Texture, x: float, y: float, w: float, h: float)` → `void`；[绑定实现 L901](../../../../src/modules/graphics/Graphics.cpp#L901)。
- `getDownscale()` → `float`；[绑定实现 L896](../../../../src/modules/graphics/Graphics.cpp#L896)。
- `getFogShader()` → `Shader`；[绑定实现 L1005](../../../../src/modules/graphics/Graphics.cpp#L1005)。
- `getLightScreenU()` → `float`；[绑定实现 L880](../../../../src/modules/graphics/Graphics.cpp#L880)。
- `getLightScreenV()` → `float`；[绑定实现 L881](../../../../src/modules/graphics/Graphics.cpp#L881)。
- `getMode()` → `string`；[绑定实现 L878](../../../../src/modules/graphics/Graphics.cpp#L878)。
- `getQuality()` → `string`；[绑定实现 L876](../../../../src/modules/graphics/Graphics.cpp#L876)。
- `getRayMarchShader()` → `Shader`；[绑定实现 L1004](../../../../src/modules/graphics/Graphics.cpp#L1004)。
- `hasParam(name: string)` → `bool`；[绑定实现 L892](../../../../src/modules/graphics/Graphics.cpp#L892)。
- `rayMarchTo(gfx: Graphics, linearDepth: Texture, dest: Canvas)` → `void`；[绑定实现 L908](../../../../src/modules/graphics/Graphics.cpp#L908)。
- `scatterTo(gfx: Graphics, occlusion: Texture, dest: Canvas)` → `void`；[绑定实现 L904](../../../../src/modules/graphics/Graphics.cpp#L904)。
- `setFogHeightFalloff(falloff: float)` → `void`；[绑定实现 L910](../../../../src/modules/graphics/Graphics.cpp#L910)。
- `setFogNoise(amount: float)` → `void`；[绑定实现 L913](../../../../src/modules/graphics/Graphics.cpp#L913)。
- `setLightScreenPos(x: float, y: float, width: float, height: float)` → `void`；[绑定实现 L882](../../../../src/modules/graphics/Graphics.cpp#L882)。
- `setLightScreenUV(u: float, v: float)` → `void`；[绑定实现 L879](../../../../src/modules/graphics/Graphics.cpp#L879)。
- `setShaftColor(r: float, g: float, b: float)` → `void`；[绑定实现 L885](../../../../src/modules/graphics/Graphics.cpp#L885)。

## Water

- `bindParams()` → `void`；[绑定实现 L1341](../../../../src/modules/graphics/Graphics.cpp#L1341)。
- `getReflectionIntensity()` → `float`；[绑定实现 L1326](../../../../src/modules/graphics/Graphics.cpp#L1326)。
- `getRippleAmplitude()` → `float`；[绑定实现 L1307](../../../../src/modules/graphics/Graphics.cpp#L1307)。
- `getRippleCount()` → `int`；[绑定实现 L1311](../../../../src/modules/graphics/Graphics.cpp#L1311)。
- `getRippleInterval()` → `float`；[绑定实现 L1313](../../../../src/modules/graphics/Graphics.cpp#L1313)。
- `getScreenSpaceReflection()` → `bool`；[绑定实现 L1330](../../../../src/modules/graphics/Graphics.cpp#L1330)。
- `getScreenSpaceReflectionStrength()` → `float`；[绑定实现 L1331](../../../../src/modules/graphics/Graphics.cpp#L1331)。
- `getSunIntensity()` → `float`；[绑定实现 L1328](../../../../src/modules/graphics/Graphics.cpp#L1328)。
- `getViewportHeight()` → `float`；[绑定实现 L1340](../../../../src/modules/graphics/Graphics.cpp#L1340)。
- `getViewportWidth()` → `float`；[绑定实现 L1339](../../../../src/modules/graphics/Graphics.cpp#L1339)。
- `getWaveAmplitude()` → `float`；[绑定实现 L1305](../../../../src/modules/graphics/Graphics.cpp#L1305)。
- `getWaveScale()` → `float`；[绑定实现 L1315](../../../../src/modules/graphics/Graphics.cpp#L1315)。
- `getWaveSpeed()` → `float`；[绑定实现 L1303](../../../../src/modules/graphics/Graphics.cpp#L1303)。
- `setReflectionIntensity(intensity: float)` → `void`；[绑定实现 L1325](../../../../src/modules/graphics/Graphics.cpp#L1325)。
- `setReflectionTint(r: float, g: float, b: float)` → `void`；[绑定实现 L1324](../../../../src/modules/graphics/Graphics.cpp#L1324)。
- `setRippleAmplitude(amp: float)` → `void`；[绑定实现 L1306](../../../../src/modules/graphics/Graphics.cpp#L1306)。
- `setRippleCount(count: int)` → `void`；[绑定实现 L1310](../../../../src/modules/graphics/Graphics.cpp#L1310)。
- `setRippleInterval(seconds: float)` → `void`；[绑定实现 L1312](../../../../src/modules/graphics/Graphics.cpp#L1312)。
- `setScreenSpaceReflection(enabled: bool, strength: float)` → `void`；[绑定实现 L1329](../../../../src/modules/graphics/Graphics.cpp#L1329)。
- `setSunIntensity(intensity: float)` → `void`；[绑定实现 L1327](../../../../src/modules/graphics/Graphics.cpp#L1327)。
- `setViewport(width: float, height: float)` → `void`；[绑定实现 L1338](../../../../src/modules/graphics/Graphics.cpp#L1338)。
- `setWaterColor(r: float, g: float, b: float)` → `void`；[绑定实现 L1323](../../../../src/modules/graphics/Graphics.cpp#L1323)。
- `setWaveAmplitude(amp: float)` → `void`；[绑定实现 L1304](../../../../src/modules/graphics/Graphics.cpp#L1304)。
- `setWaveScale(scale: float)` → `void`；[绑定实现 L1314](../../../../src/modules/graphics/Graphics.cpp#L1314)。
- `setWaveSpeed(speed: float)` → `void`；[绑定实现 L1302](../../../../src/modules/graphics/Graphics.cpp#L1302)。

## Waterfall

- `bindParams()` → `void`；[绑定实现 L1146](../../../../src/modules/graphics/Graphics.cpp#L1146)。
- `getBottomFoam()` → `float`；[绑定实现 L1138](../../../../src/modules/graphics/Graphics.cpp#L1138)。
- `getFlowSpeed()` → `float`；[绑定实现 L1128](../../../../src/modules/graphics/Graphics.cpp#L1128)。
- `getFoamAmount()` → `float`；[绑定实现 L1140](../../../../src/modules/graphics/Graphics.cpp#L1140)。
- `getReflectionIntensity()` → `float`；[绑定实现 L1143](../../../../src/modules/graphics/Graphics.cpp#L1143)。
- `getStreakCount()` → `int`；[绑定实现 L1132](../../../../src/modules/graphics/Graphics.cpp#L1132)。
- `getStreakScale()` → `float`；[绑定实现 L1134](../../../../src/modules/graphics/Graphics.cpp#L1134)。
- `getSunIntensity()` → `float`；[绑定实现 L1145](../../../../src/modules/graphics/Graphics.cpp#L1145)。
- `getTopFoam()` → `float`；[绑定实现 L1136](../../../../src/modules/graphics/Graphics.cpp#L1136)。
- `getTurbulence()` → `float`；[绑定实现 L1130](../../../../src/modules/graphics/Graphics.cpp#L1130)。
- `setBottomFoam(v: float)` → `void`；[绑定实现 L1137](../../../../src/modules/graphics/Graphics.cpp#L1137)。
- `setFlowSpeed(speed: float)` → `void`；[绑定实现 L1127](../../../../src/modules/graphics/Graphics.cpp#L1127)。
- `setFoamAmount(v: float)` → `void`；[绑定实现 L1139](../../../../src/modules/graphics/Graphics.cpp#L1139)。
- `setReflectionIntensity(intensity: float)` → `void`；[绑定实现 L1142](../../../../src/modules/graphics/Graphics.cpp#L1142)。
- `setStreakCount(count: int)` → `void`；[绑定实现 L1131](../../../../src/modules/graphics/Graphics.cpp#L1131)。
- `setStreakScale(scale: float)` → `void`；[绑定实现 L1133](../../../../src/modules/graphics/Graphics.cpp#L1133)。
- `setSunIntensity(intensity: float)` → `void`；[绑定实现 L1144](../../../../src/modules/graphics/Graphics.cpp#L1144)。
- `setTopFoam(v: float)` → `void`；[绑定实现 L1135](../../../../src/modules/graphics/Graphics.cpp#L1135)。
- `setTurbulence(t: float)` → `void`；[绑定实现 L1129](../../../../src/modules/graphics/Graphics.cpp#L1129)。
- `setWaterColor(r: float, g: float, b: float)` → `void`；[绑定实现 L1141](../../../../src/modules/graphics/Graphics.cpp#L1141)。

## 接收者见绑定源码

- `bakeMeshMorph(mesh: Mesh)` → `bool`；[绑定实现 L1564](../../../../src/modules/graphics/Graphics.cpp#L1564)。
- `drawCanvas(canvas: Canvas, x: float, y: float, w: float, h: float)` → `void`；[绑定实现 L1603](../../../../src/modules/graphics/Graphics.cpp#L1603)。
- `drawOcclusionSolid(x: float, y: float, w: float, h: float)` → `void`；[绑定实现 L1681](../../../../src/modules/graphics/Graphics.cpp#L1681)。
- `drawOcclusionTexture(texture: Texture, x: float, y: float, w: float, h: float)` → `void`；[绑定实现 L1682](../../../../src/modules/graphics/Graphics.cpp#L1682)。
- `getCanvas()` → `Canvas`；[绑定实现 L1606](../../../../src/modules/graphics/Graphics.cpp#L1606)。
- `getMsaaSamples()` → `int`；[绑定实现 L1665](../../../../src/modules/graphics/Graphics.cpp#L1665)。
- `getName()` → `string`；[绑定实现 L1507](../../../../src/modules/graphics/Graphics.cpp#L1507)。
- `getOutline()` → `Outline`；[绑定实现 L1677](../../../../src/modules/graphics/Graphics.cpp#L1677)。
- `getSceneColorTexture()` → `Texture`；[绑定实现 L1668](../../../../src/modules/graphics/Graphics.cpp#L1668)。
- `getShadowSchemeAdaptiveCascadeResolution()` → `dynamic`；[绑定实现 L1659](../../../../src/modules/graphics/Graphics.cpp#L1659)。
- `getShadowSchemeDirectionalMapSize()` → `dynamic`；[绑定实现 L1641](../../../../src/modules/graphics/Graphics.cpp#L1641)。
- `getShadowSchemeLocalMapSize()` → `dynamic`；[绑定实现 L1649](../../../../src/modules/graphics/Graphics.cpp#L1649)。
- `newCanvas(width: int, height: int)` → `Canvas`；[绑定实现 L1604](../../../../src/modules/graphics/Graphics.cpp#L1604)。
- `newContactShadow()` → `ContactShadow`；[绑定实现 L1673](../../../../src/modules/graphics/Graphics.cpp#L1673)。
- `newGrassField()` → `GrassField`；[绑定实现 L1574](../../../../src/modules/graphics/Graphics.cpp#L1574)。
- `newGrassShader()` → `Shader`；[绑定实现 L1572](../../../../src/modules/graphics/Graphics.cpp#L1572)。
- `newMeshCube(size: float)` → `Mesh`；[绑定实现 L1557](../../../../src/modules/graphics/Graphics.cpp#L1557)。
- `newMeshCylinder(slices: int, stacks: int, caps: bool)` → `Mesh`；[绑定实现 L1556](../../../../src/modules/graphics/Graphics.cpp#L1556)。
- `newMeshFromArrays(posArr: Array<dynamic>, nrmArr: Array<dynamic>, uvArr: Array<dynamic>, vertexCount: int, idxArr: Array<dynamic>, indexCount: int)` → `Mesh`；[绑定实现 L1558](../../../../src/modules/graphics/Graphics.cpp#L1558)。
- `newMeshShaderVF(vertGlsl: string, fragGlsl: string)` → `Shader`；[绑定实现 L1568](../../../../src/modules/graphics/Graphics.cpp#L1568)。
- `newMeshSphere(slices: int, stacks: int)` → `Mesh`；[绑定实现 L1555](../../../../src/modules/graphics/Graphics.cpp#L1555)。
- `newOutline()` → `Outline`；[绑定实现 L1674](../../../../src/modules/graphics/Graphics.cpp#L1674)。
- `newQuad(x: int, y: int, w: int, h: int)` → `Quad`；[绑定实现 L1669](../../../../src/modules/graphics/Graphics.cpp#L1669)。
- `newScreenSpaceReflection()` → `ScreenSpaceReflection`；[绑定实现 L1679](../../../../src/modules/graphics/Graphics.cpp#L1679)。
- `newShaderFromWgsl(vertWgsl: string, fragWgsl: string)` → `Shader`；[绑定实现 L1566](../../../../src/modules/graphics/Graphics.cpp#L1566)。
- `newTextureFromFileRepeated(filename: string, repeatU: bool, repeatV: bool)` → `Texture`；[绑定实现 L1549](../../../../src/modules/graphics/Graphics.cpp#L1549)。
- `renderScene3DWithShadowsToCanvas(canvas: Canvas, camera: Camera3D)` → `void`；[绑定实现 L1599](../../../../src/modules/graphics/Graphics.cpp#L1599)。
- `saveFramePng(path: string)` → `bool`；[绑定实现 L1601](../../../../src/modules/graphics/Graphics.cpp#L1601)。
- `setCanvas(obj: dynamic)` → `void`；[绑定实现 L1605](../../../../src/modules/graphics/Graphics.cpp#L1605)。
- `setCloudShadows(strength: float, worldCell: float, time: float, windSpeed: float, windAngle: float, coverage: float, detail: float)` → `void`；[绑定实现 L1661](../../../../src/modules/graphics/Graphics.cpp#L1661)。
- `setDirectionalLight(dx: float, dy: float, dz: float, r: float, g: float, b: float)` → `void`；[绑定实现 L1609](../../../../src/modules/graphics/Graphics.cpp#L1609)。
- `setMesh3DCameraPos(x: float, y: float, z: float)` → `void`；[绑定实现 L1597](../../../../src/modules/graphics/Graphics.cpp#L1597)。
- `setMesh3DView(a: Array<dynamic>)` → `void`；[绑定实现 L1596](../../../../src/modules/graphics/Graphics.cpp#L1596)。
- `setMesh3DViewProj(a: Array<dynamic>)` → `void`；[绑定实现 L1595](../../../../src/modules/graphics/Graphics.cpp#L1595)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
