# rts：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## 接收者见绑定源码

- `addBuildingAmmoSupply(subjectText: string, rounds: float)` → `Table<string, dynamic>`；[绑定实现 L4991](../../../../src/modules/rts/RTS.cpp#L4991)。
- `addMatchParticipant(matchText: string, factionText: string, team: int)` → `Table<string, dynamic>`；[绑定实现 L3697](../../../../src/modules/rts/RTS.cpp#L3697)。
- `addUnitAmmoSupply(subjectText: string, rounds: float)` → `Table<string, dynamic>`；[绑定实现 L4980](../../../../src/modules/rts/RTS.cpp#L4980)。
- `addUnitReserveAmmo(subjectText: string, rounds: int)` → `Table<string, dynamic>`；[绑定实现 L4969](../../../../src/modules/rts/RTS.cpp#L4969)。
- `applyStatusEffect(sourceText: string, targetText: string, effect: string, durationOverride: float)` → `Table<string, dynamic>`；[绑定实现 L5022](../../../../src/modules/rts/RTS.cpp#L5022)。
- `assignBuilder(workerText: string, buildingText: string)` → `Table<string, dynamic>`；[绑定实现 L4954](../../../../src/modules/rts/RTS.cpp#L4954)。
- `assignWorker(workerText: string, nodeText: string, dropoffText: string)` → `Table<string, dynamic>`；[绑定实现 L4896](../../../../src/modules/rts/RTS.cpp#L4896)。
- `attackGroundUnits(subjectTexts: string, x: float, y: float, append: bool)` → `Table<string, dynamic>`；[绑定实现 L4857](../../../../src/modules/rts/RTS.cpp#L4857)。
- `attackMoveUnits(subjectTexts: Array<dynamic>, x: float, y: float, append: bool, spacing: float)` → `Table<string, dynamic>`；[绑定实现 L128](../../../../src/modules/rts/RTSFormationBindings.cpp#L128)。
- `attackUnits(subjectTexts: string, targetText: string, append: bool)` → `Table<string, dynamic>`；[绑定实现 L4837](../../../../src/modules/rts/RTS.cpp#L4837)。
- `boardTransportUnits(subjectTexts: string, transportText: string, append: bool)` → `Table<string, dynamic>`；[绑定实现 L5144](../../../../src/modules/rts/RTS.cpp#L5144)。
- `buildingCount()` → `dynamic`；[绑定实现 L3622](../../../../src/modules/rts/RTS.cpp#L3622)。
- `cancelFireSupport(requesterText: string)` → `Table<string, dynamic>`；[绑定实现 L5059](../../../../src/modules/rts/RTS.cpp#L5059)。
- `cancelScriptAbility(casterText: string)` → `Table<string, dynamic>`；[绑定实现 L4290](../../../../src/modules/rts/RTS.cpp#L4290)。
- `cancelScriptConstruction(buildingText: string)` → `Table<string, dynamic>`；[绑定实现 L4234](../../../../src/modules/rts/RTS.cpp#L4234)。
- `cancelScriptProduction(producerText: string, queueIndex: int)` → `Table<string, dynamic>`；[绑定实现 L4257](../../../../src/modules/rts/RTS.cpp#L4257)。
- `captureScriptCheckpoint(name: string)` → `Table<string, dynamic>`；[绑定实现 L4045](../../../../src/modules/rts/RTS.cpp#L4045)。
- `captureUnits(subjectTexts: string, buildingText: string, append: bool)` → `Table<string, dynamic>`；[绑定实现 L5104](../../../../src/modules/rts/RTS.cpp#L5104)。
- `castScriptAbility(casterText: string, ability: string, targetText: string, x: float, y: float)` → `Table<string, dynamic>`；[绑定实现 L4272](../../../../src/modules/rts/RTS.cpp#L4272)。
- `clearBuildingRally(producerText: string)` → `Table<string, dynamic>`；[绑定实现 L4330](../../../../src/modules/rts/RTS.cpp#L4330)。
- `configureAutoConstruction(factionText: string, enabled: bool, maxBuildersPerSite: int, reserveWorkers: int)` → `Table<string, dynamic>`；[绑定实现 L4922](../../../../src/modules/rts/RTS.cpp#L4922)。
- `configureAutoRepair(factionText: string, enabled: bool, maxRepairersPerBuilding: int, reserveWorkers: int)` → `Table<string, dynamic>`；[绑定实现 L4938](../../../../src/modules/rts/RTS.cpp#L4938)。
- `configureScriptAI(factionText: string, workerText: string, armyText: string, targetBuildingText: string, desiredWorkers: int, attackThreshold: int, thinkInterval: float, formationSpacing: float, enabled: bool)` → `Table<string, dynamic>`；[绑定实现 L4133](../../../../src/modules/rts/RTS.cpp#L4133)。
- `configureSettlementRulesJson(json: string)` → `Table<string, dynamic>`；[绑定实现 L3629](../../../../src/modules/rts/RTS.cpp#L3629)。
- `escortUnits(subjectTexts: string, targetText: string, guardRadius: float, spacing: float)` → `Table<string, dynamic>`；[绑定实现 L4878](../../../../src/modules/rts/RTS.cpp#L4878)。
- `evacuateBuilding(buildingText: string, x: float, y: float)` → `Table<string, dynamic>`；[绑定实现 L5175](../../../../src/modules/rts/RTS.cpp#L5175)。
- `exportScriptCommandLog()` → `Table<string, dynamic>`；[绑定实现 L4437](../../../../src/modules/rts/RTS.cpp#L4437)。
- `factionCount()` → `dynamic`；[绑定实现 L3625](../../../../src/modules/rts/RTS.cpp#L3625)。
- `garrisonUnits(subjectTexts: string, buildingText: string, append: bool)` → `Table<string, dynamic>`；[绑定实现 L5124](../../../../src/modules/rts/RTS.cpp#L5124)。
- `getName()` → `string`；[绑定实现 L3617](../../../../src/modules/rts/RTS.cpp#L3617)。
- `heal(sourceText: string, targetText: string, amount: float)` → `Table<string, dynamic>`；[绑定实现 L5012](../../../../src/modules/rts/RTS.cpp#L5012)。
- `holdUnits(subjectTexts: string)` → `Table<string, dynamic>`；[绑定实现 L5203](../../../../src/modules/rts/RTS.cpp#L5203)。
- `importScriptCommandLog(text: string, clearExisting: bool)` → `Table<string, dynamic>`；[绑定实现 L4441](../../../../src/modules/rts/RTS.cpp#L4441)。
- `inspectFrameEvents()` → `Table<string, dynamic>`；[绑定实现 L4033](../../../../src/modules/rts/RTS.cpp#L4033)。
- `inspectScriptEconomy(factionText: string)` → `Table<string, dynamic>`；[绑定实现 L28](../../../../src/modules/rts/RTSScriptEconomy.cpp#L28)。
- `linkBuildingRally(producerText: string, sourceText: string)` → `Table<string, dynamic>`；[绑定实现 L4315](../../../../src/modules/rts/RTS.cpp#L4315)。
- `matchCount()` → `dynamic`；[绑定实现 L3626](../../../../src/modules/rts/RTS.cpp#L3626)。
- `moveFormationUnits(texts: Array<dynamic>, x: float, y: float, append: bool, kind: string, spacing: float, columns: int, rotation: float)` → `Table<string, dynamic>`；[绑定实现 L143](../../../../src/modules/rts/RTSFormationBindings.cpp#L143)。
- `moveUnits(subjectTexts: Array<dynamic>, x: float, y: float, append: bool, spacing: float)` → `Table<string, dynamic>`；[绑定实现 L114](../../../../src/modules/rts/RTSFormationBindings.cpp#L114)。
- `patrolUnits(subjectTexts: string, x: float, y: float, spacing: float)` → `Table<string, dynamic>`；[绑定实现 L5070](../../../../src/modules/rts/RTS.cpp#L5070)。
- `playerCount()` → `dynamic`；[绑定实现 L3624](../../../../src/modules/rts/RTS.cpp#L3624)。
- `queueScriptAbilityCommand(tick: int, casterText: string, ability: string, targetText: string, x: float, y: float)` → `Table<string, dynamic>`；[绑定实现 L4531](../../../../src/modules/rts/RTS.cpp#L4531)。
- `queueScriptAppendAttackMoveCommand(tick: int, subjects: string, x: float, y: float, spacing: float)` → `Table<string, dynamic>`；[绑定实现 L4796](../../../../src/modules/rts/RTS.cpp#L4796)。
- `queueScriptAppendMoveCommand(tick: int, subjects: string, x: float, y: float, spacing: float)` → `Table<string, dynamic>`；[绑定实现 L4786](../../../../src/modules/rts/RTS.cpp#L4786)。
- `queueScriptAttack(tick: int, subjectTexts: string, targetText: string)` → `Table<string, dynamic>`；[绑定实现 L4676](../../../../src/modules/rts/RTS.cpp#L4676)。
- `queueScriptAttackGroundCommand(tick: int, subjects: string, x: float, y: float, append: bool)` → `Table<string, dynamic>`；[绑定实现 L4781](../../../../src/modules/rts/RTS.cpp#L4781)。
- `queueScriptAttackMove(tick: int, subjectTexts: string, x: float, y: float)` → `Table<string, dynamic>`；[绑定实现 L4658](../../../../src/modules/rts/RTS.cpp#L4658)。
- `queueScriptBoardTransportCommand(tick: int, subjects: string, target: string)` → `Table<string, dynamic>`；[绑定实现 L4828](../../../../src/modules/rts/RTS.cpp#L4828)。
- `queueScriptCancelAbilityCommand(tick: int, subjectTexts: string)` → `Table<string, dynamic>`；[绑定实现 L4570](../../../../src/modules/rts/RTS.cpp#L4570)。
- `queueScriptCancelConstructionCommand(tick: int, buildingText: string)` → `Table<string, dynamic>`；[绑定实现 L4632](../../../../src/modules/rts/RTS.cpp#L4632)。
- `queueScriptCancelFireSupportCommand(tick: int, requesterText: string)` → `Table<string, dynamic>`；[绑定实现 L4604](../../../../src/modules/rts/RTS.cpp#L4604)。
- `queueScriptCancelProductionCommand(tick: int, producerText: string, queueIndex: int)` → `Table<string, dynamic>`；[绑定实现 L4555](../../../../src/modules/rts/RTS.cpp#L4555)。
- `queueScriptCaptureCommand(tick: int, subjects: string, target: string)` → `Table<string, dynamic>`；[绑定实现 L4818](../../../../src/modules/rts/RTS.cpp#L4818)。
- `queueScriptConstructionCommand(tick: int, factionText: string, builderText: string, buildingSubjectText: string, definitionText: string, x: float, y: float)` → `Table<string, dynamic>`；[绑定实现 L4444](../../../../src/modules/rts/RTS.cpp#L4444)。
- `queueScriptEscortCommand(tick: int, subjectTexts: string, targetText: string, guardRadius: float, spacing: float)` → `Table<string, dynamic>`；[绑定实现 L4721](../../../../src/modules/rts/RTS.cpp#L4721)。
- `queueScriptFireSupportCommand(tick: int, requesterText: string, x: float, y: float, radius: float, shotsPerResponder: int, maxResponders: int)` → `Table<string, dynamic>`；[绑定实现 L4584](../../../../src/modules/rts/RTS.cpp#L4584)。
- `queueScriptFormationMove(tick: int, texts: Array<dynamic>, x: float, y: float, append: bool, kind: string, spacing: float, columns: int, rotation: float)` → `Table<string, dynamic>`；[绑定实现 L158](../../../../src/modules/rts/RTSFormationBindings.cpp#L158)。
- `queueScriptGarrisonCommand(tick: int, subjects: string, target: string)` → `Table<string, dynamic>`；[绑定实现 L4823](../../../../src/modules/rts/RTS.cpp#L4823)。
- `queueScriptGroupMove(tick: int, texts: Array<dynamic>, x: float, y: float, kind: string, spacing: float, columns: int, rotation: float, leadDistance: float)` → `Table<string, dynamic>`；[绑定实现 L94](../../../../src/modules/rts/RTSFormationBindings.cpp#L94)。
- `queueScriptHoldCommand(tick: int, subjects: string)` → `Table<string, dynamic>`；[绑定实现 L4772](../../../../src/modules/rts/RTS.cpp#L4772)。
- `queueScriptMove(tick: int, subjectTexts: string, x: float, y: float)` → `Table<string, dynamic>`；[绑定实现 L4640](../../../../src/modules/rts/RTS.cpp#L4640)。
- `queueScriptPatrolCommand(tick: int, subjects: string, x: float, y: float)` → `Table<string, dynamic>`；[绑定实现 L4776](../../../../src/modules/rts/RTS.cpp#L4776)。
- `queueScriptProductionCommand(tick: int, producerText: string, unitSubjectText: string, definitionText: string, priority: int)` → `Table<string, dynamic>`；[绑定实现 L4470](../../../../src/modules/rts/RTS.cpp#L4470)。
- `queueScriptReinforcement(producerText: string, unitSubjectText: string, definitionText: string, priority: int)` → `Table<string, dynamic>`；[绑定实现 L4176](../../../../src/modules/rts/RTS.cpp#L4176)。
- `queueScriptReinforcementCommand(tick: int, producerText: string, unitSubjectText: string, definitionText: string, priority: int)` → `Table<string, dynamic>`；[绑定实现 L4492](../../../../src/modules/rts/RTS.cpp#L4492)。
- `queueScriptRepairCommand(tick: int, subjects: string, target: string)` → `Table<string, dynamic>`；[绑定实现 L4813](../../../../src/modules/rts/RTS.cpp#L4813)。
- `queueScriptResearch(producerText: string, upgrade: string, priority: int)` → `Table<string, dynamic>`；[绑定实现 L4241](../../../../src/modules/rts/RTS.cpp#L4241)。
- `queueScriptResearchCommand(tick: int, producerText: string, upgrade: string, priority: int)` → `Table<string, dynamic>`；[绑定实现 L4514](../../../../src/modules/rts/RTS.cpp#L4514)。
- `queueScriptSellBuildingCommand(tick: int, buildingText: string)` → `Table<string, dynamic>`；[绑定实现 L4636](../../../../src/modules/rts/RTS.cpp#L4636)。
- `queueScriptStopCommand(tick: int, subjects: string)` → `Table<string, dynamic>`；[绑定实现 L4768](../../../../src/modules/rts/RTS.cpp#L4768)。
- `queueScriptSuppressAreaCommand(tick: int, subjectTexts: string, startX: float, startY: float, endX: float, endY: float, width: float, shotsPerUnit: int)` → `Table<string, dynamic>`；[绑定实现 L4701](../../../../src/modules/rts/RTS.cpp#L4701)。
- `queueScriptUnit(producerText: string, unitSubjectText: string, definitionText: string, priority: int)` → `Table<string, dynamic>`；[绑定实现 L4155](../../../../src/modules/rts/RTS.cpp#L4155)。
- `removeScriptCheckpoint(name: string)` → `Table<string, dynamic>`；[绑定实现 L4051](../../../../src/modules/rts/RTS.cpp#L4051)。
- `removeSubject(subjectText: string)` → `Table<string, dynamic>`；[绑定实现 L3638](../../../../src/modules/rts/RTS.cpp#L3638)。
- `repairUnits(subjectTexts: string, buildingText: string, append: bool)` → `Table<string, dynamic>`；[绑定实现 L5084](../../../../src/modules/rts/RTS.cpp#L5084)。
- `requestFireSupport(requesterText: string, x: float, y: float, radius: float, shotsPerResponder: int, maxResponders: int)` → `Table<string, dynamic>`；[绑定实现 L5038](../../../../src/modules/rts/RTS.cpp#L5038)。
- `resourceNodeCount()` → `dynamic`；[绑定实现 L3623](../../../../src/modules/rts/RTS.cpp#L3623)。
- `restoreScriptCheckpoint(name: string)` → `Table<string, dynamic>`；[绑定实现 L4048](../../../../src/modules/rts/RTS.cpp#L4048)。
- `scriptContact(factionText: string, targetText: string)` → `Table<string, dynamic>`；[绑定实现 L4095](../../../../src/modules/rts/RTS.cpp#L4095)。
- `scriptResource(factionText: string, resource: string)` → `Table<string, dynamic>`；[绑定实现 L4121](../../../../src/modules/rts/RTS.cpp#L4121)。
- `scriptTerrainElevation(x: int, y: int)` → `Table<string, dynamic>`；[绑定实现 L4069](../../../../src/modules/rts/RTS.cpp#L4069)。
- `scriptTick()` → `dynamic`；[绑定实现 L3627](../../../../src/modules/rts/RTS.cpp#L3627)。
- `sellScriptBuilding(buildingText: string)` → `Table<string, dynamic>`；[绑定实现 L4238](../../../../src/modules/rts/RTS.cpp#L4238)。
- `setBuildingRally(producerText: string, x: float, y: float, attackMove: bool, groupedReinforcements: bool)` → `Table<string, dynamic>`；[绑定实现 L4300](../../../../src/modules/rts/RTS.cpp#L4300)。
- `setReinforcementAutoCancel(producerText: string, seconds: float)` → `Table<string, dynamic>`；[绑定实现 L4397](../../../../src/modules/rts/RTS.cpp#L4397)。
- `setReinforcementFallback(producerText: string, preferred: string, fallback: string)` → `Table<string, dynamic>`；[绑定实现 L4385](../../../../src/modules/rts/RTS.cpp#L4385)。
- `setReinforcementLimit(producerText: string, maximum: int)` → `Table<string, dynamic>`；[绑定实现 L4340](../../../../src/modules/rts/RTS.cpp#L4340)。
- `setReinforcementTransport(producerText: string, transportText: string, minimumLoad: int)` → `Table<string, dynamic>`；[绑定实现 L4408](../../../../src/modules/rts/RTS.cpp#L4408)。
- `setReinforcementTypeLimit(producerText: string, unitType: string, maximum: int)` → `Table<string, dynamic>`；[绑定实现 L4355](../../../../src/modules/rts/RTS.cpp#L4355)。
- `setReinforcementTypePriority(producerText: string, unitType: string, priority: int)` → `Table<string, dynamic>`；[绑定实现 L4373](../../../../src/modules/rts/RTS.cpp#L4373)。
- `setScriptNavigationBlocked(x: int, y: int, blocked: bool)` → `Table<string, dynamic>`；[绑定实现 L4060](../../../../src/modules/rts/RTS.cpp#L4060)。
- `setScriptNavigationCost(x: int, y: int, cost: float)` → `Table<string, dynamic>`；[绑定实现 L4063](../../../../src/modules/rts/RTS.cpp#L4063)。
- `setScriptTerrainElevation(x: int, y: int, elevation: float)` → `Table<string, dynamic>`；[绑定实现 L4066](../../../../src/modules/rts/RTS.cpp#L4066)。
- `setUnitAutoResupply(subjectText: string, enabled: bool)` → `Table<string, dynamic>`；[绑定实现 L5002](../../../../src/modules/rts/RTS.cpp#L5002)。
- `setUnitCloaked(unitText: string, cloaked: bool)` → `Table<string, dynamic>`；[绑定实现 L5186](../../../../src/modules/rts/RTS.cpp#L5186)。
- `setUnitMovementPriority(subjectTexts: string, priority: int)` → `Table<string, dynamic>`；[绑定实现 L4889](../../../../src/modules/rts/RTS.cpp#L4889)。
- `setUnitStance(subjectTexts: Array<dynamic>, stanceText: string, leashRange: float)` → `Table<string, dynamic>`；[绑定实现 L54](../../../../src/modules/rts/RTSFormationBindings.cpp#L54)。
- `setWorkerAutoAssignment(subjectTexts: string, enabled: bool)` → `Table<string, dynamic>`；[绑定实现 L4915](../../../../src/modules/rts/RTS.cpp#L4915)。
- `stageAbility(batch: AtomicBatch, casterText: string, ability: string, targetText: string, x: float, y: float)` → `dynamic`；[绑定实现 L43](../../../../src/modules/rts/RTSStageBindings.cpp#L43)。
- `stagePayment(batch: AtomicBatch, factionText: string, json: string)` → `dynamic`；[绑定实现 L112](../../../../src/modules/rts/RTSStageBindings.cpp#L112)。
- `stageProduction(batch: AtomicBatch, producerText: string, unitText: string, definitionText: string)` → `dynamic`；[绑定实现 L75](../../../../src/modules/rts/RTSStageBindings.cpp#L75)。
- `startScriptConstruction(factionText: string, buildingSubjectText: string, definitionText: string, x: float, y: float, builderText: string)` → `Table<string, dynamic>`；[绑定实现 L4199](../../../../src/modules/rts/RTS.cpp#L4199)。
- `stopUnits(subjectTexts: string)` → `Table<string, dynamic>`；[绑定实现 L5196](../../../../src/modules/rts/RTS.cpp#L5196)。
- `suppressAreaUnits(subjectTexts: string, startX: float, startY: float, endX: float, endY: float, width: float, shotsPerUnit: int)` → `Table<string, dynamic>`；[绑定实现 L4868](../../../../src/modules/rts/RTS.cpp#L4868)。
- `surrenderMatch(matchText: string, factionText: string)` → `Table<string, dynamic>`；[绑定实现 L3933](../../../../src/modules/rts/RTS.cpp#L3933)。
- `unitCount()` → `dynamic`；[绑定实现 L3621](../../../../src/modules/rts/RTS.cpp#L3621)。
- `unloadTransport(transportText: string, x: float, y: float)` → `Table<string, dynamic>`；[绑定实现 L5164](../../../../src/modules/rts/RTS.cpp#L5164)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
