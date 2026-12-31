# rts：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## 接收者见绑定源码

- `addBuildingAmmoSupply(subjectText: string, rounds: float)` → `Table<string, dynamic>`；[绑定实现 L1375](../../../../src/modules/rts/RTSScriptBindings.cpp#L1375)。
- `addMatchParticipant(matchText: string, factionText: string, team: int)` → `Table<string, dynamic>`；[绑定实现 L118](../../../../src/modules/rts/RTSScriptBindings.cpp#L118)。
- `addUnitAmmoSupply(subjectText: string, rounds: float)` → `Table<string, dynamic>`；[绑定实现 L1364](../../../../src/modules/rts/RTSScriptBindings.cpp#L1364)。
- `addUnitReserveAmmo(subjectText: string, rounds: int)` → `Table<string, dynamic>`；[绑定实现 L1353](../../../../src/modules/rts/RTSScriptBindings.cpp#L1353)。
- `applyStatusEffect(sourceText: string, targetText: string, effect: string, durationOverride: float)` → `Table<string, dynamic>`；[绑定实现 L1406](../../../../src/modules/rts/RTSScriptBindings.cpp#L1406)。
- `assignBuilder(workerText: string, buildingText: string)` → `Table<string, dynamic>`；[绑定实现 L1338](../../../../src/modules/rts/RTSScriptBindings.cpp#L1338)。
- `assignWorker(workerText: string, nodeText: string, dropoffText: string)` → `Table<string, dynamic>`；[绑定实现 L1280](../../../../src/modules/rts/RTSScriptBindings.cpp#L1280)。
- `attackGroundUnits(subjectTexts: string, x: float, y: float, append: bool)` → `Table<string, dynamic>`；[绑定实现 L1241](../../../../src/modules/rts/RTSScriptBindings.cpp#L1241)。
- `attackMoveUnits(subjectTexts: Array<dynamic>, x: float, y: float, append: bool, spacing: float)` → `Table<string, dynamic>`；[绑定实现 L128](../../../../src/modules/rts/RTSFormationBindings.cpp#L128)。
- `attackUnits(subjectTexts: string, targetText: string, append: bool)` → `Table<string, dynamic>`；[绑定实现 L1221](../../../../src/modules/rts/RTSScriptBindings.cpp#L1221)。
- `boardTransportUnits(subjectTexts: string, transportText: string, append: bool)` → `Table<string, dynamic>`；[绑定实现 L1528](../../../../src/modules/rts/RTSScriptBindings.cpp#L1528)。
- `buildingCount()` → `dynamic`；[绑定实现 L51](../../../../src/modules/rts/RTSScriptBindings.cpp#L51)。
- `cancelFireSupport(requesterText: string)` → `Table<string, dynamic>`；[绑定实现 L1443](../../../../src/modules/rts/RTSScriptBindings.cpp#L1443)。
- `cancelScriptAbility(casterText: string)` → `Table<string, dynamic>`；[绑定实现 L674](../../../../src/modules/rts/RTSScriptBindings.cpp#L674)。
- `cancelScriptConstruction(buildingText: string)` → `Table<string, dynamic>`；[绑定实现 L618](../../../../src/modules/rts/RTSScriptBindings.cpp#L618)。
- `cancelScriptProduction(producerText: string, queueIndex: int)` → `Table<string, dynamic>`；[绑定实现 L641](../../../../src/modules/rts/RTSScriptBindings.cpp#L641)。
- `captureScriptCheckpoint(name: string)` → `Table<string, dynamic>`；[绑定实现 L429](../../../../src/modules/rts/RTSScriptBindings.cpp#L429)。
- `captureUnits(subjectTexts: string, buildingText: string, append: bool)` → `Table<string, dynamic>`；[绑定实现 L1488](../../../../src/modules/rts/RTSScriptBindings.cpp#L1488)。
- `castScriptAbility(casterText: string, ability: string, targetText: string, x: float, y: float)` → `Table<string, dynamic>`；[绑定实现 L656](../../../../src/modules/rts/RTSScriptBindings.cpp#L656)。
- `clearBuildingRally(producerText: string)` → `Table<string, dynamic>`；[绑定实现 L714](../../../../src/modules/rts/RTSScriptBindings.cpp#L714)。
- `configureAutoConstruction(factionText: string, enabled: bool, maxBuildersPerSite: int, reserveWorkers: int)` → `Table<string, dynamic>`；[绑定实现 L1306](../../../../src/modules/rts/RTSScriptBindings.cpp#L1306)。
- `configureAutoRepair(factionText: string, enabled: bool, maxRepairersPerBuilding: int, reserveWorkers: int)` → `Table<string, dynamic>`；[绑定实现 L1322](../../../../src/modules/rts/RTSScriptBindings.cpp#L1322)。
- `configureScriptAI(factionText: string, workerText: string, armyText: string, targetBuildingText: string, desiredWorkers: int, attackThreshold: int, thinkInterval: float, formationSpacing: float, enabled: bool)` → `Table<string, dynamic>`；[绑定实现 L517](../../../../src/modules/rts/RTSScriptBindings.cpp#L517)。
- `configureSettlementRulesJson(json: string)` → `Table<string, dynamic>`；[绑定实现 L58](../../../../src/modules/rts/RTSScriptBindings.cpp#L58)。
- `escortUnits(subjectTexts: string, targetText: string, guardRadius: float, spacing: float)` → `Table<string, dynamic>`；[绑定实现 L1262](../../../../src/modules/rts/RTSScriptBindings.cpp#L1262)。
- `evacuateBuilding(buildingText: string, x: float, y: float)` → `Table<string, dynamic>`；[绑定实现 L1559](../../../../src/modules/rts/RTSScriptBindings.cpp#L1559)。
- `exportScriptCommandLog()` → `Table<string, dynamic>`；[绑定实现 L821](../../../../src/modules/rts/RTSScriptBindings.cpp#L821)。
- `factionCount()` → `dynamic`；[绑定实现 L54](../../../../src/modules/rts/RTSScriptBindings.cpp#L54)。
- `garrisonUnits(subjectTexts: string, buildingText: string, append: bool)` → `Table<string, dynamic>`；[绑定实现 L1508](../../../../src/modules/rts/RTSScriptBindings.cpp#L1508)。
- `getName()` → `string`；[绑定实现 L46](../../../../src/modules/rts/RTSScriptBindings.cpp#L46)。
- `heal(sourceText: string, targetText: string, amount: float)` → `Table<string, dynamic>`；[绑定实现 L1396](../../../../src/modules/rts/RTSScriptBindings.cpp#L1396)。
- `holdUnits(subjectTexts: string)` → `Table<string, dynamic>`；[绑定实现 L1587](../../../../src/modules/rts/RTSScriptBindings.cpp#L1587)。
- `importScriptCommandLog(text: string, clearExisting: bool)` → `Table<string, dynamic>`；[绑定实现 L825](../../../../src/modules/rts/RTSScriptBindings.cpp#L825)。
- `inspectFrameEvents()` → `Table<string, dynamic>`；[绑定实现 L417](../../../../src/modules/rts/RTSScriptBindings.cpp#L417)。
- `inspectScriptEconomy(factionText: string)` → `Table<string, dynamic>`；[绑定实现 L28](../../../../src/modules/rts/RTSScriptEconomy.cpp#L28)。
- `linkBuildingRally(producerText: string, sourceText: string)` → `Table<string, dynamic>`；[绑定实现 L699](../../../../src/modules/rts/RTSScriptBindings.cpp#L699)。
- `matchCount()` → `dynamic`；[绑定实现 L55](../../../../src/modules/rts/RTSScriptBindings.cpp#L55)。
- `moveFormationUnits(texts: Array<dynamic>, x: float, y: float, append: bool, kind: string, spacing: float, columns: int, rotation: float)` → `Table<string, dynamic>`；[绑定实现 L143](../../../../src/modules/rts/RTSFormationBindings.cpp#L143)。
- `moveUnits(subjectTexts: Array<dynamic>, x: float, y: float, append: bool, spacing: float)` → `Table<string, dynamic>`；[绑定实现 L114](../../../../src/modules/rts/RTSFormationBindings.cpp#L114)。
- `patrolUnits(subjectTexts: string, x: float, y: float, spacing: float)` → `Table<string, dynamic>`；[绑定实现 L1454](../../../../src/modules/rts/RTSScriptBindings.cpp#L1454)。
- `playerCount()` → `dynamic`；[绑定实现 L53](../../../../src/modules/rts/RTSScriptBindings.cpp#L53)。
- `queueScriptAbilityCommand(tick: int, casterText: string, ability: string, targetText: string, x: float, y: float)` → `Table<string, dynamic>`；[绑定实现 L915](../../../../src/modules/rts/RTSScriptBindings.cpp#L915)。
- `queueScriptAppendAttackMoveCommand(tick: int, subjects: string, x: float, y: float, spacing: float)` → `Table<string, dynamic>`；[绑定实现 L1180](../../../../src/modules/rts/RTSScriptBindings.cpp#L1180)。
- `queueScriptAppendMoveCommand(tick: int, subjects: string, x: float, y: float, spacing: float)` → `Table<string, dynamic>`；[绑定实现 L1170](../../../../src/modules/rts/RTSScriptBindings.cpp#L1170)。
- `queueScriptAttack(tick: int, subjectTexts: string, targetText: string)` → `Table<string, dynamic>`；[绑定实现 L1060](../../../../src/modules/rts/RTSScriptBindings.cpp#L1060)。
- `queueScriptAttackGroundCommand(tick: int, subjects: string, x: float, y: float, append: bool)` → `Table<string, dynamic>`；[绑定实现 L1165](../../../../src/modules/rts/RTSScriptBindings.cpp#L1165)。
- `queueScriptAttackMove(tick: int, subjectTexts: string, x: float, y: float)` → `Table<string, dynamic>`；[绑定实现 L1042](../../../../src/modules/rts/RTSScriptBindings.cpp#L1042)。
- `queueScriptBoardTransportCommand(tick: int, subjects: string, target: string)` → `Table<string, dynamic>`；[绑定实现 L1212](../../../../src/modules/rts/RTSScriptBindings.cpp#L1212)。
- `queueScriptCancelAbilityCommand(tick: int, subjectTexts: string)` → `Table<string, dynamic>`；[绑定实现 L954](../../../../src/modules/rts/RTSScriptBindings.cpp#L954)。
- `queueScriptCancelConstructionCommand(tick: int, buildingText: string)` → `Table<string, dynamic>`；[绑定实现 L1016](../../../../src/modules/rts/RTSScriptBindings.cpp#L1016)。
- `queueScriptCancelFireSupportCommand(tick: int, requesterText: string)` → `Table<string, dynamic>`；[绑定实现 L988](../../../../src/modules/rts/RTSScriptBindings.cpp#L988)。
- `queueScriptCancelProductionCommand(tick: int, producerText: string, queueIndex: int)` → `Table<string, dynamic>`；[绑定实现 L939](../../../../src/modules/rts/RTSScriptBindings.cpp#L939)。
- `queueScriptCaptureCommand(tick: int, subjects: string, target: string)` → `Table<string, dynamic>`；[绑定实现 L1202](../../../../src/modules/rts/RTSScriptBindings.cpp#L1202)。
- `queueScriptConstructionCommand(tick: int, factionText: string, builderText: string, buildingSubjectText: string, definitionText: string, x: float, y: float)` → `Table<string, dynamic>`；[绑定实现 L828](../../../../src/modules/rts/RTSScriptBindings.cpp#L828)。
- `queueScriptEscortCommand(tick: int, subjectTexts: string, targetText: string, guardRadius: float, spacing: float)` → `Table<string, dynamic>`；[绑定实现 L1105](../../../../src/modules/rts/RTSScriptBindings.cpp#L1105)。
- `queueScriptFireSupportCommand(tick: int, requesterText: string, x: float, y: float, radius: float, shotsPerResponder: int, maxResponders: int)` → `Table<string, dynamic>`；[绑定实现 L968](../../../../src/modules/rts/RTSScriptBindings.cpp#L968)。
- `queueScriptFormationMove(tick: int, texts: Array<dynamic>, x: float, y: float, append: bool, kind: string, spacing: float, columns: int, rotation: float)` → `Table<string, dynamic>`；[绑定实现 L158](../../../../src/modules/rts/RTSFormationBindings.cpp#L158)。
- `queueScriptGarrisonCommand(tick: int, subjects: string, target: string)` → `Table<string, dynamic>`；[绑定实现 L1207](../../../../src/modules/rts/RTSScriptBindings.cpp#L1207)。
- `queueScriptGroupMove(tick: int, texts: Array<dynamic>, x: float, y: float, kind: string, spacing: float, columns: int, rotation: float, leadDistance: float)` → `Table<string, dynamic>`；[绑定实现 L94](../../../../src/modules/rts/RTSFormationBindings.cpp#L94)。
- `queueScriptHoldCommand(tick: int, subjects: string)` → `Table<string, dynamic>`；[绑定实现 L1156](../../../../src/modules/rts/RTSScriptBindings.cpp#L1156)。
- `queueScriptMove(tick: int, subjectTexts: string, x: float, y: float)` → `Table<string, dynamic>`；[绑定实现 L1024](../../../../src/modules/rts/RTSScriptBindings.cpp#L1024)。
- `queueScriptPatrolCommand(tick: int, subjects: string, x: float, y: float)` → `Table<string, dynamic>`；[绑定实现 L1160](../../../../src/modules/rts/RTSScriptBindings.cpp#L1160)。
- `queueScriptProductionCommand(tick: int, producerText: string, unitSubjectText: string, definitionText: string, priority: int)` → `Table<string, dynamic>`；[绑定实现 L854](../../../../src/modules/rts/RTSScriptBindings.cpp#L854)。
- `queueScriptReinforcement(producerText: string, unitSubjectText: string, definitionText: string, priority: int)` → `Table<string, dynamic>`；[绑定实现 L560](../../../../src/modules/rts/RTSScriptBindings.cpp#L560)。
- `queueScriptReinforcementCommand(tick: int, producerText: string, unitSubjectText: string, definitionText: string, priority: int)` → `Table<string, dynamic>`；[绑定实现 L876](../../../../src/modules/rts/RTSScriptBindings.cpp#L876)。
- `queueScriptRepairCommand(tick: int, subjects: string, target: string)` → `Table<string, dynamic>`；[绑定实现 L1197](../../../../src/modules/rts/RTSScriptBindings.cpp#L1197)。
- `queueScriptResearch(producerText: string, upgrade: string, priority: int)` → `Table<string, dynamic>`；[绑定实现 L625](../../../../src/modules/rts/RTSScriptBindings.cpp#L625)。
- `queueScriptResearchCommand(tick: int, producerText: string, upgrade: string, priority: int)` → `Table<string, dynamic>`；[绑定实现 L898](../../../../src/modules/rts/RTSScriptBindings.cpp#L898)。
- `queueScriptSellBuildingCommand(tick: int, buildingText: string)` → `Table<string, dynamic>`；[绑定实现 L1020](../../../../src/modules/rts/RTSScriptBindings.cpp#L1020)。
- `queueScriptStopCommand(tick: int, subjects: string)` → `Table<string, dynamic>`；[绑定实现 L1152](../../../../src/modules/rts/RTSScriptBindings.cpp#L1152)。
- `queueScriptSuppressAreaCommand(tick: int, subjectTexts: string, startX: float, startY: float, endX: float, endY: float, width: float, shotsPerUnit: int)` → `Table<string, dynamic>`；[绑定实现 L1085](../../../../src/modules/rts/RTSScriptBindings.cpp#L1085)。
- `queueScriptUnit(producerText: string, unitSubjectText: string, definitionText: string, priority: int)` → `Table<string, dynamic>`；[绑定实现 L539](../../../../src/modules/rts/RTSScriptBindings.cpp#L539)。
- `removeScriptCheckpoint(name: string)` → `Table<string, dynamic>`；[绑定实现 L435](../../../../src/modules/rts/RTSScriptBindings.cpp#L435)。
- `removeSubject(subjectText: string)` → `Table<string, dynamic>`；[绑定实现 L67](../../../../src/modules/rts/RTSScriptBindings.cpp#L67)。
- `repairUnits(subjectTexts: string, buildingText: string, append: bool)` → `Table<string, dynamic>`；[绑定实现 L1468](../../../../src/modules/rts/RTSScriptBindings.cpp#L1468)。
- `requestFireSupport(requesterText: string, x: float, y: float, radius: float, shotsPerResponder: int, maxResponders: int)` → `Table<string, dynamic>`；[绑定实现 L1422](../../../../src/modules/rts/RTSScriptBindings.cpp#L1422)。
- `resourceNodeCount()` → `dynamic`；[绑定实现 L52](../../../../src/modules/rts/RTSScriptBindings.cpp#L52)。
- `restoreScriptCheckpoint(name: string)` → `Table<string, dynamic>`；[绑定实现 L432](../../../../src/modules/rts/RTSScriptBindings.cpp#L432)。
- `scriptContact(factionText: string, targetText: string)` → `Table<string, dynamic>`；[绑定实现 L479](../../../../src/modules/rts/RTSScriptBindings.cpp#L479)。
- `scriptResource(factionText: string, resource: string)` → `Table<string, dynamic>`；[绑定实现 L505](../../../../src/modules/rts/RTSScriptBindings.cpp#L505)。
- `scriptTerrainElevation(x: int, y: int)` → `Table<string, dynamic>`；[绑定实现 L453](../../../../src/modules/rts/RTSScriptBindings.cpp#L453)。
- `scriptTick()` → `dynamic`；[绑定实现 L56](../../../../src/modules/rts/RTSScriptBindings.cpp#L56)。
- `sellScriptBuilding(buildingText: string)` → `Table<string, dynamic>`；[绑定实现 L622](../../../../src/modules/rts/RTSScriptBindings.cpp#L622)。
- `setBuildingRally(producerText: string, x: float, y: float, attackMove: bool, groupedReinforcements: bool)` → `Table<string, dynamic>`；[绑定实现 L684](../../../../src/modules/rts/RTSScriptBindings.cpp#L684)。
- `setReinforcementAutoCancel(producerText: string, seconds: float)` → `Table<string, dynamic>`；[绑定实现 L781](../../../../src/modules/rts/RTSScriptBindings.cpp#L781)。
- `setReinforcementFallback(producerText: string, preferred: string, fallback: string)` → `Table<string, dynamic>`；[绑定实现 L769](../../../../src/modules/rts/RTSScriptBindings.cpp#L769)。
- `setReinforcementLimit(producerText: string, maximum: int)` → `Table<string, dynamic>`；[绑定实现 L724](../../../../src/modules/rts/RTSScriptBindings.cpp#L724)。
- `setReinforcementTransport(producerText: string, transportText: string, minimumLoad: int)` → `Table<string, dynamic>`；[绑定实现 L792](../../../../src/modules/rts/RTSScriptBindings.cpp#L792)。
- `setReinforcementTypeLimit(producerText: string, unitType: string, maximum: int)` → `Table<string, dynamic>`；[绑定实现 L739](../../../../src/modules/rts/RTSScriptBindings.cpp#L739)。
- `setReinforcementTypePriority(producerText: string, unitType: string, priority: int)` → `Table<string, dynamic>`；[绑定实现 L757](../../../../src/modules/rts/RTSScriptBindings.cpp#L757)。
- `setScriptNavigationBlocked(x: int, y: int, blocked: bool)` → `Table<string, dynamic>`；[绑定实现 L444](../../../../src/modules/rts/RTSScriptBindings.cpp#L444)。
- `setScriptNavigationCost(x: int, y: int, cost: float)` → `Table<string, dynamic>`；[绑定实现 L447](../../../../src/modules/rts/RTSScriptBindings.cpp#L447)。
- `setScriptTerrainElevation(x: int, y: int, elevation: float)` → `Table<string, dynamic>`；[绑定实现 L450](../../../../src/modules/rts/RTSScriptBindings.cpp#L450)。
- `setUnitAutoResupply(subjectText: string, enabled: bool)` → `Table<string, dynamic>`；[绑定实现 L1386](../../../../src/modules/rts/RTSScriptBindings.cpp#L1386)。
- `setUnitCloaked(unitText: string, cloaked: bool)` → `Table<string, dynamic>`；[绑定实现 L1570](../../../../src/modules/rts/RTSScriptBindings.cpp#L1570)。
- `setUnitMovementPriority(subjectTexts: string, priority: int)` → `Table<string, dynamic>`；[绑定实现 L1273](../../../../src/modules/rts/RTSScriptBindings.cpp#L1273)。
- `setUnitStance(subjectTexts: Array<dynamic>, stanceText: string, leashRange: float)` → `Table<string, dynamic>`；[绑定实现 L54](../../../../src/modules/rts/RTSFormationBindings.cpp#L54)。
- `setWorkerAutoAssignment(subjectTexts: string, enabled: bool)` → `Table<string, dynamic>`；[绑定实现 L1299](../../../../src/modules/rts/RTSScriptBindings.cpp#L1299)。
- `stageAbility(batch: AtomicBatch, casterText: string, ability: string, targetText: string, x: float, y: float)` → `dynamic`；[绑定实现 L43](../../../../src/modules/rts/RTSStageBindings.cpp#L43)。
- `stagePayment(batch: AtomicBatch, factionText: string, json: string)` → `dynamic`；[绑定实现 L112](../../../../src/modules/rts/RTSStageBindings.cpp#L112)。
- `stageProduction(batch: AtomicBatch, producerText: string, unitText: string, definitionText: string)` → `dynamic`；[绑定实现 L75](../../../../src/modules/rts/RTSStageBindings.cpp#L75)。
- `startScriptConstruction(factionText: string, buildingSubjectText: string, definitionText: string, x: float, y: float, builderText: string)` → `Table<string, dynamic>`；[绑定实现 L583](../../../../src/modules/rts/RTSScriptBindings.cpp#L583)。
- `stopUnits(subjectTexts: string)` → `Table<string, dynamic>`；[绑定实现 L1580](../../../../src/modules/rts/RTSScriptBindings.cpp#L1580)。
- `suppressAreaUnits(subjectTexts: string, startX: float, startY: float, endX: float, endY: float, width: float, shotsPerUnit: int)` → `Table<string, dynamic>`；[绑定实现 L1252](../../../../src/modules/rts/RTSScriptBindings.cpp#L1252)。
- `surrenderMatch(matchText: string, factionText: string)` → `Table<string, dynamic>`；[绑定实现 L325](../../../../src/modules/rts/RTSScriptBindings.cpp#L325)。
- `unitCount()` → `dynamic`；[绑定实现 L50](../../../../src/modules/rts/RTSScriptBindings.cpp#L50)。
- `unloadTransport(transportText: string, x: float, y: float)` → `Table<string, dynamic>`；[绑定实现 L1548](../../../../src/modules/rts/RTSScriptBindings.cpp#L1548)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
