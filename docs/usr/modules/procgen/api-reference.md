# procgen：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## CaveGeneration

- `getChamberCount()` → `dynamic`；[绑定实现 L70](../../../../src/modules/procgen/GenerationStageScript.cpp#L70)。

## HouseGeneration

- `getFloorCount()` → `dynamic`；[绑定实现 L112](../../../../src/modules/procgen/GenerationStageScript.cpp#L112)。

## ProcgenCloudField

- `coverageAt(x: float, z: float, time: float)` → `float`；[绑定实现 L1509](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1509)。
- `setCoverage(coverage: float)` → `void`；[绑定实现 L1502](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1502)。
- `setDetail(detail: float)` → `void`；[绑定实现 L1504](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1504)。
- `setOctaves(octaves: int)` → `void`；[绑定实现 L1506](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1506)。
- `setSeamless(seamless: bool)` → `void`；[绑定实现 L1508](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1508)。
- `setSoftness(softness: float)` → `void`；[绑定实现 L1503](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1503)。
- `setWarp(warp: float)` → `void`；[绑定实现 L1507](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1507)。
- `setWind(speed: float, angleRad: float)` → `void`；[绑定实现 L1505](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1505)。
- `setWorldScale(worldScale: float)` → `void`；[绑定实现 L1501](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1501)。

## ProcgenCloudShadow

- `coverageAt(x: float, z: float, time: float)` → `float`；[绑定实现 L1516](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1516)。
- `setCloudAltitude(altitude: float)` → `void`；[绑定实现 L1514](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1514)。
- `setStrength(strength: float)` → `void`；[绑定实现 L1515](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1515)。
- `setSunDirection(x: float, y: float, z: float)` → `void`；[绑定实现 L1513](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1513)。
- `shadowFactorAt(x: float, z: float, time: float)` → `float`；[绑定实现 L1517](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1517)。

## ProcgenContext

- `getName()` → `string`；[绑定实现 L350](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L350)。
- `getOutput(outputName: string)` → `ProcgenPointSet`；[绑定实现 L362](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L362)。
- `getOutputCount()` → `int`；[绑定实现 L360](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L360)。
- `getOutputName(index: int)` → `string`；[绑定实现 L361](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L361)。
- `getTraceCount()` → `int`；[绑定实现 L375](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L375)。
- `getTraceInputCount(index: int)` → `int`；[绑定实现 L377](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L377)。
- `getTraceMilliseconds(index: int)` → `float`；[绑定实现 L379](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L379)。
- `getTraceName(index: int)` → `string`；[绑定实现 L376](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L376)。
- `getTraceOutputCount(index: int)` → `int`；[绑定实现 L378](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L378)。
- `hasFailed()` → `bool`；[绑定实现 L354](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L354)。
- `hasOutput(outputName: string)` → `bool`；[绑定实现 L359](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L359)。

## ProcgenGrid2D

- `addObjectAt(name: string, type: string, x: float, y: float)` → `void`；[绑定实现 L201](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L201)。
- `clearObjects()` → `void`；[绑定实现 L200](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L200)。
- `getObjectCount()` → `int`；[绑定实现 L204](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L204)。
- `getObjectGid(i: int)` → `int`；[绑定实现 L211](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L211)。
- `getObjectHeight(i: int)` → `float`；[绑定实现 L210](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L210)。
- `getObjectWidth(i: int)` → `float`；[绑定实现 L209](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L209)。
- `getObjectX(i: int)` → `float`；[绑定实现 L207](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L207)。
- `getObjectY(i: int)` → `float`；[绑定实现 L208](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L208)。
- `resize(width: int, height: int)` → `dynamic`；[绑定实现 L175](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L175)。
- `setDetail(x: int, y: int, detail: int)` → `dynamic`；[绑定实现 L186](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L186)。
- `setMeta(key: string, data: string)` → `dynamic`；[绑定实现 L195](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L195)。

## ProcgenHeightmap

- `resize(width: int, height: int)` → `void`；[绑定实现 L1423](../../../../src/modules/procgen/heightmap/TerrainStampScript.cpp#L1423)。
- `sampleBilinearSeamless(x: float, y: float)` → `float`；[绑定实现 L1723](../../../../src/modules/procgen/heightmap/TerrainStampScript.cpp#L1723)。

## ProcgenMeshBuild

- `getGroupCount()` → `int`；[绑定实现 L801](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L801)。
- `getGroupName(groupIndex: int)` → `string`；[绑定实现 L802](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L802)。
- `getIndex(i: int)` → `int`；[绑定实现 L836](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L836)。
- `getIndexCount()` → `int`；[绑定实现 L814](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L814)。
- `getNormalX(i: int)` → `float`；[绑定实现 L819](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L819)。
- `getNormalY(i: int)` → `float`；[绑定实现 L820](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L820)。
- `getNormalZ(i: int)` → `float`；[绑定实现 L821](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L821)。
- `getPositionX(i: int)` → `float`；[绑定实现 L816](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L816)。
- `getPositionY(i: int)` → `float`；[绑定实现 L817](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L817)。
- `getPositionZ(i: int)` → `float`；[绑定实现 L818](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L818)。
- `getTriangleGroup(triangleIndex: int)` → `int`；[绑定实现 L803](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L803)。
- `getUvU(i: int)` → `float`；[绑定实现 L822](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L822)。
- `getUvV(i: int)` → `float`；[绑定实现 L823](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L823)。
- `getVertexCount()` → `int`；[绑定实现 L813](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L813)。
- `setActiveGroup(name: string)` → `int`；[绑定实现 L800](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L800)。
- `setMeta(key: string, value: string)` → `void`；[绑定实现 L837](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L837)。

## ProcgenOutput

- `getPalette()` → `string`；[绑定实现 L143](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L143)。
- `getPath()` → `string`；[绑定实现 L145](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L145)。
- `setPalette(paletteName: string)` → `void`；[绑定实现 L142](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L142)。
- `setPath(path: string)` → `void`；[绑定实现 L144](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L144)。

## ProcgenOwnedContext

- `getName()` → `dynamic`；[绑定实现 L716](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L716)。
- `hasFailed()` → `dynamic`；[绑定实现 L724](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L724)。

## ProcgenOwnedGrid2D

- `getObjectCount()` → `dynamic`；[绑定实现 L633](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L633)。
- `getObjectGid(index: int)` → `dynamic`；[绑定实现 L661](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L661)。
- `getObjectHeight(index: int)` → `dynamic`；[绑定实现 L657](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L657)。
- `getObjectWidth(index: int)` → `dynamic`；[绑定实现 L653](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L653)。
- `getObjectX(index: int)` → `dynamic`；[绑定实现 L645](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L645)。
- `getObjectY(index: int)` → `dynamic`；[绑定实现 L649](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L649)。
- `resize(width: int, height: int)` → `dynamic`；[绑定实现 L554](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L554)。
- `setDetail(x: int, y: int, detail: int)` → `dynamic`；[绑定实现 L614](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L614)。
- `setMeta(key: string, data: string)` → `dynamic`；[绑定实现 L681](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L681)。

## ProcgenOwnedParams

- `getString(key: string, fallback: string)` → `dynamic`；[绑定实现 L526](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L526)。

## ProcgenParams

- `getString(key: string, defaultValue: string)` → `string`；[绑定实现 L134](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L134)。

## ProcgenPbrMaterial

- `getAlbedoHeight()` → `dynamic`；[绑定实现 L20](../../../../src/modules/procgen/texture/PbrMaterialScript.cpp#L20)。
- `getAlbedoWidth()` → `dynamic`；[绑定实现 L19](../../../../src/modules/procgen/texture/PbrMaterialScript.cpp#L19)。
- `getAoWidth()` → `dynamic`；[绑定实现 L25](../../../../src/modules/procgen/texture/PbrMaterialScript.cpp#L25)。
- `getHeightWidth()` → `dynamic`；[绑定实现 L24](../../../../src/modules/procgen/texture/PbrMaterialScript.cpp#L24)。
- `getMetallicWidth()` → `dynamic`；[绑定实现 L23](../../../../src/modules/procgen/texture/PbrMaterialScript.cpp#L23)。
- `getNormalWidth()` → `dynamic`；[绑定实现 L21](../../../../src/modules/procgen/texture/PbrMaterialScript.cpp#L21)。
- `getRoughnessWidth()` → `dynamic`；[绑定实现 L22](../../../../src/modules/procgen/texture/PbrMaterialScript.cpp#L22)。
- `hasAllMaps()` → `dynamic`；[绑定实现 L26](../../../../src/modules/procgen/texture/PbrMaterialScript.cpp#L26)。

## ProcgenPointSet

- `getDensity(index: int)` → `float`；[绑定实现 L254](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L254)。
- `getFloatAttribute(index: int, name: string, fallback: float)` → `float`；[绑定实现 L268](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L268)。
- `getNormalX(index: int)` → `float`；[绑定实现 L227](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L227)。
- `getNormalY(index: int)` → `float`；[绑定实现 L228](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L228)。
- `getNormalZ(index: int)` → `float`；[绑定实现 L229](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L229)。
- `getPointSeed(index: int)` → `int`；[绑定实现 L256](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L256)。
- `getScaleZ(index: int)` → `float`；[绑定实现 L238](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L238)。
- `getStringAttribute(index: int, name: string, fallback: string)` → `string`；[绑定实现 L282](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L282)。
- `hasFloatAttribute(index: int, name: string)` → `bool`；[绑定实现 L269](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L269)。
- `hasStringAttribute(index: int, name: string)` → `bool`；[绑定实现 L283](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L283)。
- `setDensity(index: int, density: float)` → `void`；[绑定实现 L253](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L253)。
- `setFloatAttribute(index: int, name: string, value: float)` → `void`；[绑定实现 L267](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L267)。
- `setPointSeed(index: int, seed: int)` → `void`；[绑定实现 L255](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L255)。
- `setStringAttribute(index: int, name: string, value: string)` → `void`；[绑定实现 L281](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L281)。

## ProcgenTerrainMeshChunk

- `getIndex(i: int)` → `dynamic`；[绑定实现 L1496](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1496)。
- `getIndexCount()` → `int`；[绑定实现 L1474](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1474)。
- `getNormalX(i: int)` → `dynamic`；[绑定实现 L1490](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1490)。
- `getNormalY(i: int)` → `dynamic`；[绑定实现 L1492](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1492)。
- `getNormalZ(i: int)` → `dynamic`；[绑定实现 L1494](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1494)。
- `getPositionX(i: int)` → `dynamic`；[绑定实现 L1484](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1484)。
- `getPositionY(i: int)` → `dynamic`；[绑定实现 L1486](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1486)。
- `getPositionZ(i: int)` → `dynamic`；[绑定实现 L1488](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1488)。
- `getVertexCount()` → `int`；[绑定实现 L1473](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1473)。

## ProcgenTerrainSampler

- `getAmplitude()` → `float`；[绑定实现 L1433](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1433)。
- `getClampMax()` → `float`；[绑定实现 L1437](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1437)。
- `getClampMin()` → `float`；[绑定实现 L1436](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1436)。
- `getCoastSoftness()` → `float`；[绑定实现 L1426](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1426)。
- `getContinent()` → `float`；[绑定实现 L1422](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1422)。
- `getExponent()` → `float`；[绑定实现 L1420](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1420)。
- `getFrequency()` → `float`；[绑定实现 L1406](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1406)。
- `getGain()` → `float`；[绑定实现 L1414](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1414)。
- `getIsland()` → `float`；[绑定实现 L1424](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1424)。
- `getLacunarity()` → `float`；[绑定实现 L1412](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1412)。
- `getOctaves()` → `int`；[绑定实现 L1410](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1410)。
- `getRidge()` → `float`；[绑定实现 L1416](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1416)。
- `getWarp()` → `float`；[绑定实现 L1418](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1418)。
- `getWavelength()` → `float`；[绑定实现 L1408](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1408)。
- `getWorldHeight()` → `int`；[绑定实现 L1429](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1429)。
- `getWorldWidth()` → `int`；[绑定实现 L1428](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1428)。
- `isClamped()` → `bool`；[绑定实现 L1435](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1435)。
- `sampleTile(tileX: int, tileY: int)` → `float`；[绑定实现 L1400](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1400)。
- `setAmplitude(amplitude: float)` → `void`；[绑定实现 L1432](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1432)。
- `setBase(base: float)` → `void`；[绑定实现 L1430](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1430)。
- `setClamp(enabled: bool, minHeight: float, maxHeight: float)` → `void`；[绑定实现 L1434](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1434)。
- `setCoastSoftness(softness: float)` → `void`；[绑定实现 L1425](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1425)。
- `setContinent(continent: float)` → `void`；[绑定实现 L1421](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1421)。
- `setExponent(exponent: float)` → `void`；[绑定实现 L1419](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1419)。
- `setFrequency(frequency: float)` → `void`；[绑定实现 L1405](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1405)。
- `setGain(gain: float)` → `void`；[绑定实现 L1413](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1413)。
- `setIsland(island: float)` → `void`；[绑定实现 L1423](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1423)。
- `setLacunarity(lacunarity: float)` → `void`；[绑定实现 L1411](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1411)。
- `setOctaves(octaves: int)` → `void`；[绑定实现 L1409](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1409)。
- `setRidge(ridge: float)` → `void`；[绑定实现 L1415](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1415)。
- `setWarp(warp: float)` → `void`；[绑定实现 L1417](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1417)。
- `setWavelength(wavelength: float)` → `void`；[绑定实现 L1407](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1407)。
- `setWorldSize(width: int, height: int)` → `void`；[绑定实现 L1427](../../../../src/modules/procgen/ProcgenBindingsTable.cpp#L1427)。

## ScalarField3D

- `getDepth()` → `dynamic`；[绑定实现 L44](../../../../src/modules/procgen/GenerationStageScript.cpp#L44)。
- `resize(x: int, y: int, z: int, value: float)` → `dynamic`；[绑定实现 L39](../../../../src/modules/procgen/GenerationStageScript.cpp#L39)。

## 接收者见绑定源码

- `generateNormalImage(recipe: string, params: ProcgenOwnedParams)` → `Table<string, dynamic>`；[绑定实现 L460](../../../../src/modules/procgen/ProcgenBindingsClass.cpp#L460)。
- `generateTo(algorithm: string, params: ProcgenOwnedParams, output: ProcgenOutput)` → `dynamic`；[绑定实现 L1276](../../../../src/modules/procgen/ProcgenBindingsClass.cpp#L1276)。
- `getMeshRecipeCount()` → `int`；[绑定实现 L1416](../../../../src/modules/procgen/ProcgenBindingsClass.cpp#L1416)。
- `getMeshRecipeId(index: int)` → `string`；[绑定实现 L1417](../../../../src/modules/procgen/ProcgenBindingsClass.cpp#L1417)。
- `getName()` → `string`；[绑定实现 L88](../../../../src/modules/procgen/ProcgenBindingsClass.cpp#L88)。
- `getPaletteGid(palette: string, semantic: string)` → `int`；[绑定实现 L1236](../../../../src/modules/procgen/ProcgenBindingsClass.cpp#L1236)。
- `getPbrRecipeCount()` → `int`；[绑定实现 L1330](../../../../src/modules/procgen/ProcgenBindingsClass.cpp#L1330)。
- `getPbrRecipeId(index: int)` → `string`；[绑定实现 L1331](../../../../src/modules/procgen/ProcgenBindingsClass.cpp#L1331)。
- `getSystemOutputCount(name: string)` → `int`；[绑定实现 L1228](../../../../src/modules/procgen/ProcgenBindingsClass.cpp#L1228)。
- `getSystemOutputName(name: string, index: int)` → `string`；[绑定实现 L1229](../../../../src/modules/procgen/ProcgenBindingsClass.cpp#L1229)。
- `getSystemSeed(name: string)` → `int`；[绑定实现 L1226](../../../../src/modules/procgen/ProcgenBindingsClass.cpp#L1226)。
- `getTextureRecipeCount()` → `int`；[绑定实现 L1308](../../../../src/modules/procgen/ProcgenBindingsClass.cpp#L1308)。
- `getTextureRecipeId(index: int)` → `string`；[绑定实现 L1309](../../../../src/modules/procgen/ProcgenBindingsClass.cpp#L1309)。
- `gridToJson(grid: ProcgenGrid2D)` → `dynamic`；[绑定实现 L1296](../../../../src/modules/procgen/ProcgenBindingsClass.cpp#L1296)。
- `hasMeshRecipe(recipeId: string)` → `bool`；[绑定实现 L1418](../../../../src/modules/procgen/ProcgenBindingsClass.cpp#L1418)。
- `hasPbrRecipe(recipeId: string)` → `bool`；[绑定实现 L1332](../../../../src/modules/procgen/ProcgenBindingsClass.cpp#L1332)。
- `hasSystem(name: string)` → `bool`；[绑定实现 L1224](../../../../src/modules/procgen/ProcgenBindingsClass.cpp#L1224)。
- `hasTextureRecipe(recipeId: string)` → `bool`；[绑定实现 L1310](../../../../src/modules/procgen/ProcgenBindingsClass.cpp#L1310)。
- `newCloudField()` → `Table<string, dynamic>`；[绑定实现 L405](../../../../src/modules/procgen/ProcgenBindingsClass.cpp#L405)。
- `newCloudShadow()` → `Table<string, dynamic>`；[绑定实现 L418](../../../../src/modules/procgen/ProcgenBindingsClass.cpp#L418)。
- `newOutput()` → `Table<string, dynamic>`；[绑定实现 L98](../../../../src/modules/procgen/ProcgenBindingsClass.cpp#L98)。
- `newTerrainSampler()` → `Table<string, dynamic>`；[绑定实现 L370](../../../../src/modules/procgen/ProcgenBindingsClass.cpp#L370)。
- `removeSystem(name: string)` → `dynamic`；[绑定实现 L1216](../../../../src/modules/procgen/ProcgenBindingsClass.cpp#L1216)。
- `setPaletteGid(palette: string, semantic: string, gid: int)` → `void`；[绑定实现 L1235](../../../../src/modules/procgen/ProcgenBindingsClass.cpp#L1235)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
