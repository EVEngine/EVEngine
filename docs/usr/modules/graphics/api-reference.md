# graphics：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## AmbientOcclusion

- `applyFromDepthTo(gfx: Graphics, linearDepth: Texture, dest: Canvas)` → `void`；[绑定实现 L1372](../../../../src/modules/graphics/Graphics.cpp#L1372)。
- `applyOverlayTo(gfx: Graphics, aoMap: Texture, dest: Canvas)` → `void`；[绑定实现 L1370](../../../../src/modules/graphics/Graphics.cpp#L1370)。
- `getBias()` → `float`；[绑定实现 L1356](../../../../src/modules/graphics/Graphics.cpp#L1356)。
- `getBlurShader()` → `Shader`；[绑定实现 L1378](../../../../src/modules/graphics/Graphics.cpp#L1378)。
- `getDownscale()` → `float`；[绑定实现 L1363](../../../../src/modules/graphics/Graphics.cpp#L1363)。
- `getFromDepthShader()` → `Shader`；[绑定实现 L1380](../../../../src/modules/graphics/Graphics.cpp#L1380)。
- `getGtaoShader()` → `Shader`；[绑定实现 L1377](../../../../src/modules/graphics/Graphics.cpp#L1377)。
- `getHbaoShader()` → `Shader`；[绑定实现 L1376](../../../../src/modules/graphics/Graphics.cpp#L1376)。
- `getIntensity()` → `float`；[绑定实现 L1357](../../../../src/modules/graphics/Graphics.cpp#L1357)。
- `getMode()` → `string`；[绑定实现 L1348](../../../../src/modules/graphics/Graphics.cpp#L1348)。
- `getOverlayShader()` → `Shader`；[绑定实现 L1379](../../../../src/modules/graphics/Graphics.cpp#L1379)。
- `getPower()` → `float`；[绑定实现 L1358](../../../../src/modules/graphics/Graphics.cpp#L1358)。
- `getQuality()` → `string`；[绑定实现 L1346](../../../../src/modules/graphics/Graphics.cpp#L1346)。
- `getRadius()` → `float`；[绑定实现 L1355](../../../../src/modules/graphics/Graphics.cpp#L1355)。
- `getSsaoShader()` → `Shader`；[绑定实现 L1375](../../../../src/modules/graphics/Graphics.cpp#L1375)。
- `hasParam(name: string)` → `bool`；[绑定实现 L1359](../../../../src/modules/graphics/Graphics.cpp#L1359)。
- `setThickness(thickness: float)` → `void`；[绑定实现 L1354](../../../../src/modules/graphics/Graphics.cpp#L1354)。

## AntiAliasing

- `getFxaaShader()` → `Shader`；[绑定实现 L1493](../../../../src/modules/graphics/Graphics.cpp#L1493)。
- `getMode()` → `string`；[绑定实现 L1482](../../../../src/modules/graphics/Graphics.cpp#L1482)。
- `getNfaaShader()` → `Shader`；[绑定实现 L1496](../../../../src/modules/graphics/Graphics.cpp#L1496)。
- `getQuality()` → `string`；[绑定实现 L1480](../../../../src/modules/graphics/Graphics.cpp#L1480)。
- `getSmaaShader()` → `Shader`；[绑定实现 L1494](../../../../src/modules/graphics/Graphics.cpp#L1494)。
- `getSsaaShader()` → `Shader`；[绑定实现 L1495](../../../../src/modules/graphics/Graphics.cpp#L1495)。
- `hasParam(name: string)` → `bool`；[绑定实现 L1483](../../../../src/modules/graphics/Graphics.cpp#L1483)。

## Camera2D

- `clearPixelConfig()` → `void`；[绑定实现 L425](../../../../src/modules/graphics/Graphics.cpp#L425)。
- `getPixelPerfect()` → `bool`；[绑定实现 L427](../../../../src/modules/graphics/Graphics.cpp#L427)。
- `getPixelRefHeight()` → `int`；[绑定实现 L435](../../../../src/modules/graphics/Graphics.cpp#L435)。
- `getPixelRefWidth()` → `int`；[绑定实现 L434](../../../../src/modules/graphics/Graphics.cpp#L434)。
- `getPixelScale()` → `int`；[绑定实现 L436](../../../../src/modules/graphics/Graphics.cpp#L436)。
- `getPixelSnap()` → `bool`；[绑定实现 L429](../../../../src/modules/graphics/Graphics.cpp#L429)。
- `getPixelsPerUnit()` → `float`；[绑定实现 L433](../../../../src/modules/graphics/Graphics.cpp#L433)。
- `getZoom()` → `float`；[绑定实现 L420](../../../../src/modules/graphics/Graphics.cpp#L420)。
- `screenToWorldY(screenX: float, screenY: float, viewW: float, viewH: float)` → `float`；[绑定实现 L438](../../../../src/modules/graphics/Graphics.cpp#L438)。
- `worldToScreenX(worldX: float, worldY: float, viewW: float, viewH: float)` → `float`；[绑定实现 L439](../../../../src/modules/graphics/Graphics.cpp#L439)。
- `worldToScreenY(worldX: float, worldY: float, viewW: float, viewH: float)` → `float`；[绑定实现 L440](../../../../src/modules/graphics/Graphics.cpp#L440)。

## Camera3D

- `clearPixelConfig()` → `void`；[绑定实现 L495](../../../../src/modules/graphics/Graphics.cpp#L495)。
- `getEyeY()` → `float`；[绑定实现 L478](../../../../src/modules/graphics/Graphics.cpp#L478)。
- `getEyeZ()` → `float`；[绑定实现 L479](../../../../src/modules/graphics/Graphics.cpp#L479)。
- `getOrthoHeight()` → `float`；[绑定实现 L490](../../../../src/modules/graphics/Graphics.cpp#L490)。
- `getPixelRefHeight()` → `int`；[绑定实现 L501](../../../../src/modules/graphics/Graphics.cpp#L501)。
- `getPixelRefWidth()` → `int`；[绑定实现 L500](../../../../src/modules/graphics/Graphics.cpp#L500)。
- `getPixelScale()` → `int`；[绑定实现 L502](../../../../src/modules/graphics/Graphics.cpp#L502)。
- `getPixelSnap()` → `bool`；[绑定实现 L498](../../../../src/modules/graphics/Graphics.cpp#L498)。
- `getPixelsPerUnit()` → `float`；[绑定实现 L499](../../../../src/modules/graphics/Graphics.cpp#L499)。
- `getScreenRayDirX()` → `float`；[绑定实现 L554](../../../../src/modules/graphics/Graphics.cpp#L554)。
- `getScreenRayDirY()` → `float`；[绑定实现 L555](../../../../src/modules/graphics/Graphics.cpp#L555)。
- `getScreenRayDirZ()` → `float`；[绑定实现 L556](../../../../src/modules/graphics/Graphics.cpp#L556)。
- `getScreenRayOriginX()` → `float`；[绑定实现 L551](../../../../src/modules/graphics/Graphics.cpp#L551)。
- `getScreenRayOriginY()` → `float`；[绑定实现 L552](../../../../src/modules/graphics/Graphics.cpp#L552)。
- `getScreenRayOriginZ()` → `float`；[绑定实现 L553](../../../../src/modules/graphics/Graphics.cpp#L553)。
- `getTargetY()` → `float`；[绑定实现 L482](../../../../src/modules/graphics/Graphics.cpp#L482)。
- `getTargetZ()` → `float`；[绑定实现 L483](../../../../src/modules/graphics/Graphics.cpp#L483)。
- `hasPixelConfig()` → `bool`；[绑定实现 L496](../../../../src/modules/graphics/Graphics.cpp#L496)。
- `isOrthographic()` → `bool`；[绑定实现 L489](../../../../src/modules/graphics/Graphics.cpp#L489)。
- `setActive(active: bool)` → `void`；[绑定实现 L522](../../../../src/modules/graphics/Graphics.cpp#L522)。
- `snapToPixelGrid(viewWidth: int, viewHeight: int)` → `void`；[绑定实现 L511](../../../../src/modules/graphics/Graphics.cpp#L511)。

## ContactShadow

- `getIntensity()` → `float`；[绑定实现 L1394](../../../../src/modules/graphics/Graphics.cpp#L1394)。
- `getLength()` → `float`；[绑定实现 L1392](../../../../src/modules/graphics/Graphics.cpp#L1392)。
- `getQuality()` → `string`；[绑定实现 L1385](../../../../src/modules/graphics/Graphics.cpp#L1385)。
- `getStartBias()` → `float`；[绑定实现 L1395](../../../../src/modules/graphics/Graphics.cpp#L1395)。
- `getStepCount()` → `int`；[绑定实现 L1396](../../../../src/modules/graphics/Graphics.cpp#L1396)。
- `setLength(length: float)` → `void`；[绑定实现 L1388](../../../../src/modules/graphics/Graphics.cpp#L1388)。
- `setStartBias(bias: float)` → `void`；[绑定实现 L1391](../../../../src/modules/graphics/Graphics.cpp#L1391)。
- `setThickness(thickness: float)` → `void`；[绑定实现 L1389](../../../../src/modules/graphics/Graphics.cpp#L1389)。

## GBuffer

- `getAlbedoTexture()` → `Texture`；[绑定实现 L799](../../../../src/modules/graphics/Graphics.cpp#L799)。
- `getBuffer(name: string)` → `Texture`；[绑定实现 L801](../../../../src/modules/graphics/Graphics.cpp#L801)。
- `hasBuffer(name: string)` → `bool`；[绑定实现 L800](../../../../src/modules/graphics/Graphics.cpp#L800)。

## GlobalIllumination

- `applyFromDepthTo(gfx: Graphics, packedAlbedo: Texture, dest: Canvas)` → `void`；[绑定实现 L1445](../../../../src/modules/graphics/Graphics.cpp#L1445)。
- `getIntensity()` → `float`；[绑定实现 L1437](../../../../src/modules/graphics/Graphics.cpp#L1437)。
- `getQuality()` → `string`；[绑定实现 L1428](../../../../src/modules/graphics/Graphics.cpp#L1428)。
- `getRadius()` → `float`；[绑定实现 L1436](../../../../src/modules/graphics/Graphics.cpp#L1436)。
- `hasParam(name: string)` → `bool`；[绑定实现 L1440](../../../../src/modules/graphics/Graphics.cpp#L1440)。
- `setThickness(thickness: float)` → `void`；[绑定实现 L1432](../../../../src/modules/graphics/Graphics.cpp#L1432)。

## GrassField

- `bakePlane(sizeX: float, sizeZ: float, segX: int, segZ: int, params: BakeParams)` → `void`；[绑定实现 L1045](../../../../src/modules/graphics/Graphics.cpp#L1045)。
- `getAtlas()` → `Texture`；[绑定实现 L1059](../../../../src/modules/graphics/Graphics.cpp#L1059)。
- `getDenseCount()` → `int`；[绑定实现 L1060](../../../../src/modules/graphics/Graphics.cpp#L1060)。
- `getDenseMesh()` → `Mesh`；[绑定实现 L1056](../../../../src/modules/graphics/Graphics.cpp#L1056)。
- `getFrameDuration()` → `float`；[绑定实现 L1050](../../../../src/modules/graphics/Graphics.cpp#L1050)。
- `getSparseCount()` → `int`；[绑定实现 L1061](../../../../src/modules/graphics/Graphics.cpp#L1061)。
- `getSparseMesh()` → `Mesh`；[绑定实现 L1057](../../../../src/modules/graphics/Graphics.cpp#L1057)。
- `setFrameDuration(seconds: float)` → `void`；[绑定实现 L1049](../../../../src/modules/graphics/Graphics.cpp#L1049)。

## Light2D

- `getDirX()` → `float`；[绑定实现 L450](../../../../src/modules/graphics/Graphics.cpp#L450)。
- `getDirY()` → `float`；[绑定实现 L451](../../../../src/modules/graphics/Graphics.cpp#L451)。
- `getRadius()` → `float`；[绑定实现 L454](../../../../src/modules/graphics/Graphics.cpp#L454)。
- `getType()` → `string`；[绑定实现 L445](../../../../src/modules/graphics/Graphics.cpp#L445)。
- `getVolumetric()` → `bool`；[绑定实现 L462](../../../../src/modules/graphics/Graphics.cpp#L462)。
- `getVolumetricIntensity()` → `float`；[绑定实现 L464](../../../../src/modules/graphics/Graphics.cpp#L464)。
- `getVolumetricOnly()` → `bool`；[绑定实现 L466](../../../../src/modules/graphics/Graphics.cpp#L466)。
- `setCanvas(canvas: Canvas)` → `void`；[绑定实现 L467](../../../../src/modules/graphics/Graphics.cpp#L467)。
- `setEnabled(enabled: bool)` → `void`；[绑定实现 L459](../../../../src/modules/graphics/Graphics.cpp#L459)。
- `setVolumetricIntensity(intensity: float)` → `void`；[绑定实现 L463](../../../../src/modules/graphics/Graphics.cpp#L463)。
- `setVolumetricOnly(enabled: bool)` → `void`；[绑定实现 L465](../../../../src/modules/graphics/Graphics.cpp#L465)。

## Light3D

- `getCastShadow()` → `bool`；[绑定实现 L580](../../../../src/modules/graphics/Graphics.cpp#L580)。
- `getDirX()` → `float`；[绑定实现 L567](../../../../src/modules/graphics/Graphics.cpp#L567)。
- `getDirY()` → `float`；[绑定实现 L568](../../../../src/modules/graphics/Graphics.cpp#L568)。
- `getDirZ()` → `float`；[绑定实现 L569](../../../../src/modules/graphics/Graphics.cpp#L569)。
- `getRadius()` → `float`；[绑定实现 L572](../../../../src/modules/graphics/Graphics.cpp#L572)。
- `getShadowBias()` → `float`；[绑定实现 L584](../../../../src/modules/graphics/Graphics.cpp#L584)。
- `getShadowStrength()` → `float`；[绑定实现 L586](../../../../src/modules/graphics/Graphics.cpp#L586)。
- `getType()` → `string`；[绑定实现 L561](../../../../src/modules/graphics/Graphics.cpp#L561)。
- `getVolumetric()` → `bool`；[绑定实现 L588](../../../../src/modules/graphics/Graphics.cpp#L588)。
- `getVolumetricIntensity()` → `float`；[绑定实现 L590](../../../../src/modules/graphics/Graphics.cpp#L590)。
- `getVolumetricOnly()` → `bool`；[绑定实现 L592](../../../../src/modules/graphics/Graphics.cpp#L592)。
- `getZ()` → `float`；[绑定实现 L565](../../../../src/modules/graphics/Graphics.cpp#L565)。
- `setEnabled(enabled: bool)` → `void`；[绑定实现 L577](../../../../src/modules/graphics/Graphics.cpp#L577)。
- `setShadowBias(bias: float)` → `void`；[绑定实现 L583](../../../../src/modules/graphics/Graphics.cpp#L583)。
- `setShadowStrength(strength: float)` → `void`；[绑定实现 L585](../../../../src/modules/graphics/Graphics.cpp#L585)。
- `setVolumetricIntensity(intensity: float)` → `void`；[绑定实现 L589](../../../../src/modules/graphics/Graphics.cpp#L589)。
- `setVolumetricOnly(enabled: bool)` → `void`；[绑定实现 L591](../../../../src/modules/graphics/Graphics.cpp#L591)。

## Material

- `getAlbedoTexture()` → `Texture`；[绑定实现 L659](../../../../src/modules/graphics/Graphics.cpp#L659)。
- `getAlbedoUvOffsetV()` → `float`；[绑定实现 L664](../../../../src/modules/graphics/Graphics.cpp#L664)。
- `getAlbedoUvScaleV()` → `float`；[绑定实现 L669](../../../../src/modules/graphics/Graphics.cpp#L669)。
- `getCastShadow()` → `bool`；[绑定实现 L764](../../../../src/modules/graphics/Graphics.cpp#L764)。
- `getHair()` → `bool`；[绑定实现 L770](../../../../src/modules/graphics/Graphics.cpp#L770)。
- `getHeightTexture()` → `Texture`；[绑定实现 L677](../../../../src/modules/graphics/Graphics.cpp#L677)。
- `getMetallic()` → `float`；[绑定实现 L756](../../../../src/modules/graphics/Graphics.cpp#L756)。
- `getReceiveShadow()` → `bool`；[绑定实现 L766](../../../../src/modules/graphics/Graphics.cpp#L766)。
- `getShadingModel()` → `string`；[绑定实现 L643](../../../../src/modules/graphics/Graphics.cpp#L643)。
- `hasParam(name: string)` → `bool`；[绑定实现 L787](../../../../src/modules/graphics/Graphics.cpp#L787)。
- `setAlbedoUvRotation(radians: float)` → `dynamic`；[绑定实现 L670](../../../../src/modules/graphics/Graphics.cpp#L670)。
- `setClearcoat(factor: float, roughness: float)` → `dynamic`；[绑定实现 L652](../../../../src/modules/graphics/Graphics.cpp#L652)。
- `setReceiveShadow(receive: bool)` → `void`；[绑定实现 L765](../../../../src/modules/graphics/Graphics.cpp#L765)。
- `setTint(r: float, g: float, b: float, a: float)` → `void`；[绑定实现 L754](../../../../src/modules/graphics/Graphics.cpp#L754)。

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

- `getColorB()` → `float`；[绑定实现 L1405](../../../../src/modules/graphics/Graphics.cpp#L1405)。
- `getColorG()` → `float`；[绑定实现 L1404](../../../../src/modules/graphics/Graphics.cpp#L1404)。
- `getColorR()` → `float`；[绑定实现 L1403](../../../../src/modules/graphics/Graphics.cpp#L1403)。
- `getDepthSensitivity()` → `float`；[绑定实现 L1411](../../../../src/modules/graphics/Graphics.cpp#L1411)。
- `getDepthThreshold()` → `float`；[绑定实现 L1409](../../../../src/modules/graphics/Graphics.cpp#L1409)。
- `getNormalThreshold()` → `float`；[绑定实现 L1413](../../../../src/modules/graphics/Graphics.cpp#L1413)。
- `hasParam(name: string)` → `bool`；[绑定实现 L1417](../../../../src/modules/graphics/Graphics.cpp#L1417)。
- `setDepthSensitivity(sensitivity: float)` → `void`；[绑定实现 L1410](../../../../src/modules/graphics/Graphics.cpp#L1410)。
- `setDepthThreshold(threshold: float)` → `void`；[绑定实现 L1408](../../../../src/modules/graphics/Graphics.cpp#L1408)。
- `setNormalThreshold(threshold: float)` → `void`；[绑定实现 L1412](../../../../src/modules/graphics/Graphics.cpp#L1412)。

## Quad

- `setViewport(x: int, y: int, w: int, h: int)` → `void`；[绑定实现 L386](../../../../src/modules/graphics/Graphics.cpp#L386)。

## RenderControl

- `getPassCount()` → `int`；[绑定实现 L861](../../../../src/modules/graphics/Graphics.cpp#L861)。
- `getPassName(index: int)` → `string`；[绑定实现 L862](../../../../src/modules/graphics/Graphics.cpp#L862)。
- `hasPass(name: string)` → `bool`；[绑定实现 L863](../../../../src/modules/graphics/Graphics.cpp#L863)。
- `isCompiled()` → `bool`；[绑定实现 L860](../../../../src/modules/graphics/Graphics.cpp#L860)。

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

- `applyFromSceneTo(gfx: Graphics, sceneColor: Texture, hwDepth: Texture, worldNormal: Texture, albedo: Texture, dest: Canvas)` → `void`；[绑定实现 L1471](../../../../src/modules/graphics/Graphics.cpp#L1471)。
- `getQuality()` → `string`；[绑定实现 L1456](../../../../src/modules/graphics/Graphics.cpp#L1456)。
- `getStrength()` → `float`；[绑定实现 L1464](../../../../src/modules/graphics/Graphics.cpp#L1464)。
- `hasParam(name: string)` → `bool`；[绑定实现 L1467](../../../../src/modules/graphics/Graphics.cpp#L1467)。
- `setEnabled(enabled: bool)` → `void`；[绑定实现 L1453](../../../../src/modules/graphics/Graphics.cpp#L1453)。
- `setMaxDistance(meters: float)` → `void`；[绑定实现 L1457](../../../../src/modules/graphics/Graphics.cpp#L1457)。
- `setMaxSteps(steps: int)` → `void`；[绑定实现 L1459](../../../../src/modules/graphics/Graphics.cpp#L1459)。
- `setStepLength(meters: float)` → `void`；[绑定实现 L1458](../../../../src/modules/graphics/Graphics.cpp#L1458)。
- `setStrength(strength: float)` → `void`；[绑定实现 L1461](../../../../src/modules/graphics/Graphics.cpp#L1461)。
- `setThickness(meters: float)` → `void`；[绑定实现 L1460](../../../../src/modules/graphics/Graphics.cpp#L1460)。

## Shader

- `declareFloat(name: string)` → `int`；[绑定实现 L393](../../../../src/modules/graphics/Graphics.cpp#L393)。
- `declareMatrix(name: string)` → `int`；[绑定实现 L397](../../../../src/modules/graphics/Graphics.cpp#L397)。
- `declareVec2(name: string)` → `int`；[绑定实现 L394](../../../../src/modules/graphics/Graphics.cpp#L394)。
- `declareVec3(name: string)` → `int`；[绑定实现 L395](../../../../src/modules/graphics/Graphics.cpp#L395)。
- `declareVec4(name: string)` → `int`；[绑定实现 L396](../../../../src/modules/graphics/Graphics.cpp#L396)。
- `getUniformIndex(name: string)` → `int`；[绑定实现 L408](../../../../src/modules/graphics/Graphics.cpp#L408)。
- `hasUniform(name: string)` → `bool`；[绑定实现 L407](../../../../src/modules/graphics/Graphics.cpp#L407)。
- `sendVec2(name: string, x: float, y: float)` → `void`；[绑定实现 L399](../../../../src/modules/graphics/Graphics.cpp#L399)。
- `sendVec3(name: string, x: float, y: float, z: float)` → `void`；[绑定实现 L400](../../../../src/modules/graphics/Graphics.cpp#L400)。
- `sendVec4(name: string, x: float, y: float, z: float, w: float)` → `void`；[绑定实现 L401](../../../../src/modules/graphics/Graphics.cpp#L401)。

## VegetationRuntime

- `restoreField(document: dynamic)` → `dynamic`；[绑定实现 L85](../../../../src/modules/graphics/VegetationRuntimeBindings.cpp#L85)。

## Volumetric

- `applyFogTo(gfx: Graphics, linearDepth: Texture, dest: Canvas)` → `void`；[绑定实现 L914](../../../../src/modules/graphics/Graphics.cpp#L914)。
- `applyFromSceneTo(gfx: Graphics, scene: Texture, dest: Canvas)` → `void`；[绑定实现 L899](../../../../src/modules/graphics/Graphics.cpp#L899)。
- `drawOccluderSolid(gfx: Graphics, x: float, y: float, w: float, h: float)` → `void`；[绑定实现 L893](../../../../src/modules/graphics/Graphics.cpp#L893)。
- `drawOccluderTexture(gfx: Graphics, texture: Texture, x: float, y: float, w: float, h: float)` → `void`；[绑定实现 L894](../../../../src/modules/graphics/Graphics.cpp#L894)。
- `getDownscale()` → `float`；[绑定实现 L889](../../../../src/modules/graphics/Graphics.cpp#L889)。
- `getFogShader()` → `Shader`；[绑定实现 L998](../../../../src/modules/graphics/Graphics.cpp#L998)。
- `getLightScreenU()` → `float`；[绑定实现 L873](../../../../src/modules/graphics/Graphics.cpp#L873)。
- `getLightScreenV()` → `float`；[绑定实现 L874](../../../../src/modules/graphics/Graphics.cpp#L874)。
- `getMode()` → `string`；[绑定实现 L871](../../../../src/modules/graphics/Graphics.cpp#L871)。
- `getQuality()` → `string`；[绑定实现 L869](../../../../src/modules/graphics/Graphics.cpp#L869)。
- `getRayMarchShader()` → `Shader`；[绑定实现 L997](../../../../src/modules/graphics/Graphics.cpp#L997)。
- `hasParam(name: string)` → `bool`；[绑定实现 L885](../../../../src/modules/graphics/Graphics.cpp#L885)。
- `rayMarchTo(gfx: Graphics, linearDepth: Texture, dest: Canvas)` → `void`；[绑定实现 L901](../../../../src/modules/graphics/Graphics.cpp#L901)。
- `scatterTo(gfx: Graphics, occlusion: Texture, dest: Canvas)` → `void`；[绑定实现 L897](../../../../src/modules/graphics/Graphics.cpp#L897)。
- `setFogHeightFalloff(falloff: float)` → `void`；[绑定实现 L903](../../../../src/modules/graphics/Graphics.cpp#L903)。
- `setFogNoise(amount: float)` → `void`；[绑定实现 L906](../../../../src/modules/graphics/Graphics.cpp#L906)。
- `setLightScreenPos(x: float, y: float, width: float, height: float)` → `void`；[绑定实现 L875](../../../../src/modules/graphics/Graphics.cpp#L875)。
- `setLightScreenUV(u: float, v: float)` → `void`；[绑定实现 L872](../../../../src/modules/graphics/Graphics.cpp#L872)。
- `setShaftColor(r: float, g: float, b: float)` → `void`；[绑定实现 L878](../../../../src/modules/graphics/Graphics.cpp#L878)。

## Water

- `bindParams()` → `void`；[绑定实现 L1334](../../../../src/modules/graphics/Graphics.cpp#L1334)。
- `getReflectionIntensity()` → `float`；[绑定实现 L1319](../../../../src/modules/graphics/Graphics.cpp#L1319)。
- `getRippleAmplitude()` → `float`；[绑定实现 L1300](../../../../src/modules/graphics/Graphics.cpp#L1300)。
- `getRippleCount()` → `int`；[绑定实现 L1304](../../../../src/modules/graphics/Graphics.cpp#L1304)。
- `getRippleInterval()` → `float`；[绑定实现 L1306](../../../../src/modules/graphics/Graphics.cpp#L1306)。
- `getScreenSpaceReflection()` → `bool`；[绑定实现 L1323](../../../../src/modules/graphics/Graphics.cpp#L1323)。
- `getScreenSpaceReflectionStrength()` → `float`；[绑定实现 L1324](../../../../src/modules/graphics/Graphics.cpp#L1324)。
- `getSunIntensity()` → `float`；[绑定实现 L1321](../../../../src/modules/graphics/Graphics.cpp#L1321)。
- `getViewportHeight()` → `float`；[绑定实现 L1333](../../../../src/modules/graphics/Graphics.cpp#L1333)。
- `getViewportWidth()` → `float`；[绑定实现 L1332](../../../../src/modules/graphics/Graphics.cpp#L1332)。
- `getWaveAmplitude()` → `float`；[绑定实现 L1298](../../../../src/modules/graphics/Graphics.cpp#L1298)。
- `getWaveScale()` → `float`；[绑定实现 L1308](../../../../src/modules/graphics/Graphics.cpp#L1308)。
- `getWaveSpeed()` → `float`；[绑定实现 L1296](../../../../src/modules/graphics/Graphics.cpp#L1296)。
- `setReflectionIntensity(intensity: float)` → `void`；[绑定实现 L1318](../../../../src/modules/graphics/Graphics.cpp#L1318)。
- `setReflectionTint(r: float, g: float, b: float)` → `void`；[绑定实现 L1317](../../../../src/modules/graphics/Graphics.cpp#L1317)。
- `setRippleAmplitude(amp: float)` → `void`；[绑定实现 L1299](../../../../src/modules/graphics/Graphics.cpp#L1299)。
- `setRippleCount(count: int)` → `void`；[绑定实现 L1303](../../../../src/modules/graphics/Graphics.cpp#L1303)。
- `setRippleInterval(seconds: float)` → `void`；[绑定实现 L1305](../../../../src/modules/graphics/Graphics.cpp#L1305)。
- `setScreenSpaceReflection(enabled: bool, strength: float)` → `void`；[绑定实现 L1322](../../../../src/modules/graphics/Graphics.cpp#L1322)。
- `setSunIntensity(intensity: float)` → `void`；[绑定实现 L1320](../../../../src/modules/graphics/Graphics.cpp#L1320)。
- `setViewport(width: float, height: float)` → `void`；[绑定实现 L1331](../../../../src/modules/graphics/Graphics.cpp#L1331)。
- `setWaterColor(r: float, g: float, b: float)` → `void`；[绑定实现 L1316](../../../../src/modules/graphics/Graphics.cpp#L1316)。
- `setWaveAmplitude(amp: float)` → `void`；[绑定实现 L1297](../../../../src/modules/graphics/Graphics.cpp#L1297)。
- `setWaveScale(scale: float)` → `void`；[绑定实现 L1307](../../../../src/modules/graphics/Graphics.cpp#L1307)。
- `setWaveSpeed(speed: float)` → `void`；[绑定实现 L1295](../../../../src/modules/graphics/Graphics.cpp#L1295)。

## Waterfall

- `bindParams()` → `void`；[绑定实现 L1139](../../../../src/modules/graphics/Graphics.cpp#L1139)。
- `getBottomFoam()` → `float`；[绑定实现 L1131](../../../../src/modules/graphics/Graphics.cpp#L1131)。
- `getFlowSpeed()` → `float`；[绑定实现 L1121](../../../../src/modules/graphics/Graphics.cpp#L1121)。
- `getFoamAmount()` → `float`；[绑定实现 L1133](../../../../src/modules/graphics/Graphics.cpp#L1133)。
- `getReflectionIntensity()` → `float`；[绑定实现 L1136](../../../../src/modules/graphics/Graphics.cpp#L1136)。
- `getStreakCount()` → `int`；[绑定实现 L1125](../../../../src/modules/graphics/Graphics.cpp#L1125)。
- `getStreakScale()` → `float`；[绑定实现 L1127](../../../../src/modules/graphics/Graphics.cpp#L1127)。
- `getSunIntensity()` → `float`；[绑定实现 L1138](../../../../src/modules/graphics/Graphics.cpp#L1138)。
- `getTopFoam()` → `float`；[绑定实现 L1129](../../../../src/modules/graphics/Graphics.cpp#L1129)。
- `getTurbulence()` → `float`；[绑定实现 L1123](../../../../src/modules/graphics/Graphics.cpp#L1123)。
- `setBottomFoam(v: float)` → `void`；[绑定实现 L1130](../../../../src/modules/graphics/Graphics.cpp#L1130)。
- `setFlowSpeed(speed: float)` → `void`；[绑定实现 L1120](../../../../src/modules/graphics/Graphics.cpp#L1120)。
- `setFoamAmount(v: float)` → `void`；[绑定实现 L1132](../../../../src/modules/graphics/Graphics.cpp#L1132)。
- `setReflectionIntensity(intensity: float)` → `void`；[绑定实现 L1135](../../../../src/modules/graphics/Graphics.cpp#L1135)。
- `setStreakCount(count: int)` → `void`；[绑定实现 L1124](../../../../src/modules/graphics/Graphics.cpp#L1124)。
- `setStreakScale(scale: float)` → `void`；[绑定实现 L1126](../../../../src/modules/graphics/Graphics.cpp#L1126)。
- `setSunIntensity(intensity: float)` → `void`；[绑定实现 L1137](../../../../src/modules/graphics/Graphics.cpp#L1137)。
- `setTopFoam(v: float)` → `void`；[绑定实现 L1128](../../../../src/modules/graphics/Graphics.cpp#L1128)。
- `setTurbulence(t: float)` → `void`；[绑定实现 L1122](../../../../src/modules/graphics/Graphics.cpp#L1122)。
- `setWaterColor(r: float, g: float, b: float)` → `void`；[绑定实现 L1134](../../../../src/modules/graphics/Graphics.cpp#L1134)。

## 接收者见绑定源码

- `bakeMeshMorph(mesh: Mesh)` → `bool`；[绑定实现 L1557](../../../../src/modules/graphics/Graphics.cpp#L1557)。
- `drawCanvas(canvas: Canvas, x: float, y: float, w: float, h: float)` → `void`；[绑定实现 L1596](../../../../src/modules/graphics/Graphics.cpp#L1596)。
- `drawOcclusionSolid(x: float, y: float, w: float, h: float)` → `void`；[绑定实现 L1674](../../../../src/modules/graphics/Graphics.cpp#L1674)。
- `drawOcclusionTexture(texture: Texture, x: float, y: float, w: float, h: float)` → `void`；[绑定实现 L1675](../../../../src/modules/graphics/Graphics.cpp#L1675)。
- `getCanvas()` → `Canvas`；[绑定实现 L1599](../../../../src/modules/graphics/Graphics.cpp#L1599)。
- `getMsaaSamples()` → `int`；[绑定实现 L1658](../../../../src/modules/graphics/Graphics.cpp#L1658)。
- `getName()` → `string`；[绑定实现 L1500](../../../../src/modules/graphics/Graphics.cpp#L1500)。
- `getOutline()` → `Outline`；[绑定实现 L1670](../../../../src/modules/graphics/Graphics.cpp#L1670)。
- `getSceneColorTexture()` → `Texture`；[绑定实现 L1661](../../../../src/modules/graphics/Graphics.cpp#L1661)。
- `getShadowSchemeAdaptiveCascadeResolution()` → `dynamic`；[绑定实现 L1652](../../../../src/modules/graphics/Graphics.cpp#L1652)。
- `getShadowSchemeDirectionalMapSize()` → `dynamic`；[绑定实现 L1634](../../../../src/modules/graphics/Graphics.cpp#L1634)。
- `getShadowSchemeLocalMapSize()` → `dynamic`；[绑定实现 L1642](../../../../src/modules/graphics/Graphics.cpp#L1642)。
- `newCanvas(width: int, height: int)` → `Canvas`；[绑定实现 L1597](../../../../src/modules/graphics/Graphics.cpp#L1597)。
- `newContactShadow()` → `ContactShadow`；[绑定实现 L1666](../../../../src/modules/graphics/Graphics.cpp#L1666)。
- `newGrassField()` → `GrassField`；[绑定实现 L1567](../../../../src/modules/graphics/Graphics.cpp#L1567)。
- `newGrassShader()` → `Shader`；[绑定实现 L1565](../../../../src/modules/graphics/Graphics.cpp#L1565)。
- `newMeshCube(size: float)` → `Mesh`；[绑定实现 L1550](../../../../src/modules/graphics/Graphics.cpp#L1550)。
- `newMeshCylinder(slices: int, stacks: int, caps: bool)` → `Mesh`；[绑定实现 L1549](../../../../src/modules/graphics/Graphics.cpp#L1549)。
- `newMeshFromArrays(posArr: Array<dynamic>, nrmArr: Array<dynamic>, uvArr: Array<dynamic>, vertexCount: int, idxArr: Array<dynamic>, indexCount: int)` → `Mesh`；[绑定实现 L1551](../../../../src/modules/graphics/Graphics.cpp#L1551)。
- `newMeshShaderVF(vertGlsl: string, fragGlsl: string)` → `Shader`；[绑定实现 L1561](../../../../src/modules/graphics/Graphics.cpp#L1561)。
- `newMeshSphere(slices: int, stacks: int)` → `Mesh`；[绑定实现 L1548](../../../../src/modules/graphics/Graphics.cpp#L1548)。
- `newOutline()` → `Outline`；[绑定实现 L1667](../../../../src/modules/graphics/Graphics.cpp#L1667)。
- `newQuad(x: int, y: int, w: int, h: int)` → `Quad`；[绑定实现 L1662](../../../../src/modules/graphics/Graphics.cpp#L1662)。
- `newScreenSpaceReflection()` → `ScreenSpaceReflection`；[绑定实现 L1672](../../../../src/modules/graphics/Graphics.cpp#L1672)。
- `newShaderFromWgsl(vertWgsl: string, fragWgsl: string)` → `Shader`；[绑定实现 L1559](../../../../src/modules/graphics/Graphics.cpp#L1559)。
- `newTextureFromFileRepeated(filename: string, repeatU: bool, repeatV: bool)` → `Texture`；[绑定实现 L1542](../../../../src/modules/graphics/Graphics.cpp#L1542)。
- `renderScene3DWithShadowsToCanvas(canvas: Canvas, camera: Camera3D)` → `void`；[绑定实现 L1592](../../../../src/modules/graphics/Graphics.cpp#L1592)。
- `saveFramePng(path: string)` → `bool`；[绑定实现 L1594](../../../../src/modules/graphics/Graphics.cpp#L1594)。
- `setCanvas(obj: dynamic)` → `void`；[绑定实现 L1598](../../../../src/modules/graphics/Graphics.cpp#L1598)。
- `setCloudShadows(strength: float, worldCell: float, time: float, windSpeed: float, windAngle: float, coverage: float, detail: float)` → `void`；[绑定实现 L1654](../../../../src/modules/graphics/Graphics.cpp#L1654)。
- `setDirectionalLight(dx: float, dy: float, dz: float, r: float, g: float, b: float)` → `void`；[绑定实现 L1602](../../../../src/modules/graphics/Graphics.cpp#L1602)。
- `setMesh3DCameraPos(x: float, y: float, z: float)` → `void`；[绑定实现 L1590](../../../../src/modules/graphics/Graphics.cpp#L1590)。
- `setMesh3DView(a: Array<dynamic>)` → `void`；[绑定实现 L1589](../../../../src/modules/graphics/Graphics.cpp#L1589)。
- `setMesh3DViewProj(a: Array<dynamic>)` → `void`；[绑定实现 L1588](../../../../src/modules/graphics/Graphics.cpp#L1588)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
