# rts：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## 接收者见绑定源码

- `addBuildingAmmoSupply(subjectText: string, rounds: float)` → `Table<string, dynamic>`；[绑定实现 L5099](../../../../src/modules/rts/RTS.cpp#L5099)。
- `addMatchParticipant(matchText: string, factionText: string, team: int)` → `Table<string, dynamic>`；[绑定实现 L3805](../../../../src/modules/rts/RTS.cpp#L3805)。
- `addUnitAmmoSupply(subjectText: string, rounds: float)` → `Table<string, dynamic>`；[绑定实现 L5088](../../../../src/modules/rts/RTS.cpp#L5088)。
- `addUnitReserveAmmo(subjectText: string, rounds: int)` → `Table<string, dynamic>`；[绑定实现 L5077](../../../../src/modules/rts/RTS.cpp#L5077)。
- `applyStatusEffect(sourceText: string, targetText: string, effect: string, durationOverride: float)` → `Table<string, dynamic>`；[绑定实现 L5130](../../../../src/modules/rts/RTS.cpp#L5130)。
- `assignBuilder(workerText: string, buildingText: string)` → `Table<string, dynamic>`；[绑定实现 L5062](../../../../src/modules/rts/RTS.cpp#L5062)。
- `assignWorker(workerText: string, nodeText: string, dropoffText: string)` → `Table<string, dynamic>`；[绑定实现 L5004](../../../../src/modules/rts/RTS.cpp#L5004)。
- `attackGroundUnits(subjectTexts: string, x: float, y: float, append: bool)` → `Table<string, dynamic>`；[绑定实现 L4965](../../../../src/modules/rts/RTS.cpp#L4965)。
- `attackMoveUnits(subjectTexts: Array<dynamic>, x: float, y: float, append: bool, spacing: float)` → `Table<string, dynamic>`；[绑定实现 L128](../../../../src/modules/rts/RTSFormationBindings.cpp#L128)。
- `attackUnits(subjectTexts: string, targetText: string, append: bool)` → `Table<string, dynamic>`；[绑定实现 L4945](../../../../src/modules/rts/RTS.cpp#L4945)。
- `boardTransportUnits(subjectTexts: string, transportText: string, append: bool)` → `Table<string, dynamic>`；[绑定实现 L5252](../../../../src/modules/rts/RTS.cpp#L5252)。
- `buildingCount()` → `dynamic`；[绑定实现 L3730](../../../../src/modules/rts/RTS.cpp#L3730)。
- `cancelFireSupport(requesterText: string)` → `Table<string, dynamic>`；[绑定实现 L5167](../../../../src/modules/rts/RTS.cpp#L5167)。
- `cancelScriptAbility(casterText: string)` → `Table<string, dynamic>`；[绑定实现 L4398](../../../../src/modules/rts/RTS.cpp#L4398)。
- `cancelScriptConstruction(buildingText: string)` → `Table<string, dynamic>`；[绑定实现 L4342](../../../../src/modules/rts/RTS.cpp#L4342)。
- `cancelScriptProduction(producerText: string, queueIndex: int)` → `Table<string, dynamic>`；[绑定实现 L4365](../../../../src/modules/rts/RTS.cpp#L4365)。
- `captureScriptCheckpoint(name: string)` → `Table<string, dynamic>`；[绑定实现 L4153](../../../../src/modules/rts/RTS.cpp#L4153)。
- `captureUnits(subjectTexts: string, buildingText: string, append: bool)` → `Table<string, dynamic>`；[绑定实现 L5212](../../../../src/modules/rts/RTS.cpp#L5212)。
- `castScriptAbility(casterText: string, ability: string, targetText: string, x: float, y: float)` → `Table<string, dynamic>`；[绑定实现 L4380](../../../../src/modules/rts/RTS.cpp#L4380)。
- `clearBuildingRally(producerText: string)` → `Table<string, dynamic>`；[绑定实现 L4438](../../../../src/modules/rts/RTS.cpp#L4438)。
- `configureAutoConstruction(factionText: string, enabled: bool, maxBuildersPerSite: int, reserveWorkers: int)` → `Table<string, dynamic>`；[绑定实现 L5030](../../../../src/modules/rts/RTS.cpp#L5030)。
- `configureAutoRepair(factionText: string, enabled: bool, maxRepairersPerBuilding: int, reserveWorkers: int)` → `Table<string, dynamic>`；[绑定实现 L5046](../../../../src/modules/rts/RTS.cpp#L5046)。
- `configureScriptAI(factionText: string, workerText: string, armyText: string, targetBuildingText: string, desiredWorkers: int, attackThreshold: int, thinkInterval: float, formationSpacing: float, enabled: bool)` → `Table<string, dynamic>`；[绑定实现 L4241](../../../../src/modules/rts/RTS.cpp#L4241)。
- `configureSettlementRulesJson(json: string)` → `Table<string, dynamic>`；[绑定实现 L3737](../../../../src/modules/rts/RTS.cpp#L3737)。
- `escortUnits(subjectTexts: string, targetText: string, guardRadius: float, spacing: float)` → `Table<string, dynamic>`；[绑定实现 L4986](../../../../src/modules/rts/RTS.cpp#L4986)。
- `evacuateBuilding(buildingText: string, x: float, y: float)` → `Table<string, dynamic>`；[绑定实现 L5283](../../../../src/modules/rts/RTS.cpp#L5283)。
- `exportScriptCommandLog()` → `Table<string, dynamic>`；[绑定实现 L4545](../../../../src/modules/rts/RTS.cpp#L4545)。
- `factionCount()` → `dynamic`；[绑定实现 L3733](../../../../src/modules/rts/RTS.cpp#L3733)。
- `garrisonUnits(subjectTexts: string, buildingText: string, append: bool)` → `Table<string, dynamic>`；[绑定实现 L5232](../../../../src/modules/rts/RTS.cpp#L5232)。
- `getName()` → `string`；[绑定实现 L3725](../../../../src/modules/rts/RTS.cpp#L3725)。
- `heal(sourceText: string, targetText: string, amount: float)` → `Table<string, dynamic>`；[绑定实现 L5120](../../../../src/modules/rts/RTS.cpp#L5120)。
- `holdUnits(subjectTexts: string)` → `Table<string, dynamic>`；[绑定实现 L5311](../../../../src/modules/rts/RTS.cpp#L5311)。
- `importScriptCommandLog(text: string, clearExisting: bool)` → `Table<string, dynamic>`；[绑定实现 L4549](../../../../src/modules/rts/RTS.cpp#L4549)。
- `inspectFrameEvents()` → `Table<string, dynamic>`；[绑定实现 L4141](../../../../src/modules/rts/RTS.cpp#L4141)。
- `inspectScriptEconomy(factionText: string)` → `Table<string, dynamic>`；[绑定实现 L28](../../../../src/modules/rts/RTSScriptEconomy.cpp#L28)。
- `linkBuildingRally(producerText: string, sourceText: string)` → `Table<string, dynamic>`；[绑定实现 L4423](../../../../src/modules/rts/RTS.cpp#L4423)。
- `matchCount()` → `dynamic`；[绑定实现 L3734](../../../../src/modules/rts/RTS.cpp#L3734)。
- `moveFormationUnits(texts: Array<dynamic>, x: float, y: float, append: bool, kind: string, spacing: float, columns: int, rotation: float)` → `Table<string, dynamic>`；[绑定实现 L143](../../../../src/modules/rts/RTSFormationBindings.cpp#L143)。
- `moveUnits(subjectTexts: Array<dynamic>, x: float, y: float, append: bool, spacing: float)` → `Table<string, dynamic>`；[绑定实现 L114](../../../../src/modules/rts/RTSFormationBindings.cpp#L114)。
- `patrolUnits(subjectTexts: string, x: float, y: float, spacing: float)` → `Table<string, dynamic>`；[绑定实现 L5178](../../../../src/modules/rts/RTS.cpp#L5178)。
- `playerCount()` → `dynamic`；[绑定实现 L3732](../../../../src/modules/rts/RTS.cpp#L3732)。
- `queueScriptAbilityCommand(tick: int, casterText: string, ability: string, targetText: string, x: float, y: float)` → `Table<string, dynamic>`；[绑定实现 L4639](../../../../src/modules/rts/RTS.cpp#L4639)。
- `queueScriptAppendAttackMoveCommand(tick: int, subjects: string, x: float, y: float, spacing: float)` → `Table<string, dynamic>`；[绑定实现 L4904](../../../../src/modules/rts/RTS.cpp#L4904)。
- `queueScriptAppendMoveCommand(tick: int, subjects: string, x: float, y: float, spacing: float)` → `Table<string, dynamic>`；[绑定实现 L4894](../../../../src/modules/rts/RTS.cpp#L4894)。
- `queueScriptAttack(tick: int, subjectTexts: string, targetText: string)` → `Table<string, dynamic>`；[绑定实现 L4784](../../../../src/modules/rts/RTS.cpp#L4784)。
- `queueScriptAttackGroundCommand(tick: int, subjects: string, x: float, y: float, append: bool)` → `Table<string, dynamic>`；[绑定实现 L4889](../../../../src/modules/rts/RTS.cpp#L4889)。
- `queueScriptAttackMove(tick: int, subjectTexts: string, x: float, y: float)` → `Table<string, dynamic>`；[绑定实现 L4766](../../../../src/modules/rts/RTS.cpp#L4766)。
- `queueScriptBoardTransportCommand(tick: int, subjects: string, target: string)` → `Table<string, dynamic>`；[绑定实现 L4936](../../../../src/modules/rts/RTS.cpp#L4936)。
- `queueScriptCancelAbilityCommand(tick: int, subjectTexts: string)` → `Table<string, dynamic>`；[绑定实现 L4678](../../../../src/modules/rts/RTS.cpp#L4678)。
- `queueScriptCancelConstructionCommand(tick: int, buildingText: string)` → `Table<string, dynamic>`；[绑定实现 L4740](../../../../src/modules/rts/RTS.cpp#L4740)。
- `queueScriptCancelFireSupportCommand(tick: int, requesterText: string)` → `Table<string, dynamic>`；[绑定实现 L4712](../../../../src/modules/rts/RTS.cpp#L4712)。
- `queueScriptCancelProductionCommand(tick: int, producerText: string, queueIndex: int)` → `Table<string, dynamic>`；[绑定实现 L4663](../../../../src/modules/rts/RTS.cpp#L4663)。
- `queueScriptCaptureCommand(tick: int, subjects: string, target: string)` → `Table<string, dynamic>`；[绑定实现 L4926](../../../../src/modules/rts/RTS.cpp#L4926)。
- `queueScriptConstructionCommand(tick: int, factionText: string, builderText: string, buildingSubjectText: string, definitionText: string, x: float, y: float)` → `Table<string, dynamic>`；[绑定实现 L4552](../../../../src/modules/rts/RTS.cpp#L4552)。
- `queueScriptEscortCommand(tick: int, subjectTexts: string, targetText: string, guardRadius: float, spacing: float)` → `Table<string, dynamic>`；[绑定实现 L4829](../../../../src/modules/rts/RTS.cpp#L4829)。
- `queueScriptFireSupportCommand(tick: int, requesterText: string, x: float, y: float, radius: float, shotsPerResponder: int, maxResponders: int)` → `Table<string, dynamic>`；[绑定实现 L4692](../../../../src/modules/rts/RTS.cpp#L4692)。
- `queueScriptFormationMove(tick: int, texts: Array<dynamic>, x: float, y: float, append: bool, kind: string, spacing: float, columns: int, rotation: float)` → `Table<string, dynamic>`；[绑定实现 L158](../../../../src/modules/rts/RTSFormationBindings.cpp#L158)。
- `queueScriptGarrisonCommand(tick: int, subjects: string, target: string)` → `Table<string, dynamic>`；[绑定实现 L4931](../../../../src/modules/rts/RTS.cpp#L4931)。
- `queueScriptGroupMove(tick: int, texts: Array<dynamic>, x: float, y: float, kind: string, spacing: float, columns: int, rotation: float, leadDistance: float)` → `Table<string, dynamic>`；[绑定实现 L94](../../../../src/modules/rts/RTSFormationBindings.cpp#L94)。
- `queueScriptHoldCommand(tick: int, subjects: string)` → `Table<string, dynamic>`；[绑定实现 L4880](../../../../src/modules/rts/RTS.cpp#L4880)。
- `queueScriptMove(tick: int, subjectTexts: string, x: float, y: float)` → `Table<string, dynamic>`；[绑定实现 L4748](../../../../src/modules/rts/RTS.cpp#L4748)。
- `queueScriptPatrolCommand(tick: int, subjects: string, x: float, y: float)` → `Table<string, dynamic>`；[绑定实现 L4884](../../../../src/modules/rts/RTS.cpp#L4884)。
- `queueScriptProductionCommand(tick: int, producerText: string, unitSubjectText: string, definitionText: string, priority: int)` → `Table<string, dynamic>`；[绑定实现 L4578](../../../../src/modules/rts/RTS.cpp#L4578)。
- `queueScriptReinforcement(producerText: string, unitSubjectText: string, definitionText: string, priority: int)` → `Table<string, dynamic>`；[绑定实现 L4284](../../../../src/modules/rts/RTS.cpp#L4284)。
- `queueScriptReinforcementCommand(tick: int, producerText: string, unitSubjectText: string, definitionText: string, priority: int)` → `Table<string, dynamic>`；[绑定实现 L4600](../../../../src/modules/rts/RTS.cpp#L4600)。
- `queueScriptRepairCommand(tick: int, subjects: string, target: string)` → `Table<string, dynamic>`；[绑定实现 L4921](../../../../src/modules/rts/RTS.cpp#L4921)。
- `queueScriptResearch(producerText: string, upgrade: string, priority: int)` → `Table<string, dynamic>`；[绑定实现 L4349](../../../../src/modules/rts/RTS.cpp#L4349)。
- `queueScriptResearchCommand(tick: int, producerText: string, upgrade: string, priority: int)` → `Table<string, dynamic>`；[绑定实现 L4622](../../../../src/modules/rts/RTS.cpp#L4622)。
- `queueScriptSellBuildingCommand(tick: int, buildingText: string)` → `Table<string, dynamic>`；[绑定实现 L4744](../../../../src/modules/rts/RTS.cpp#L4744)。
- `queueScriptStopCommand(tick: int, subjects: string)` → `Table<string, dynamic>`；[绑定实现 L4876](../../../../src/modules/rts/RTS.cpp#L4876)。
- `queueScriptSuppressAreaCommand(tick: int, subjectTexts: string, startX: float, startY: float, endX: float, endY: float, width: float, shotsPerUnit: int)` → `Table<string, dynamic>`；[绑定实现 L4809](../../../../src/modules/rts/RTS.cpp#L4809)。
- `queueScriptUnit(producerText: string, unitSubjectText: string, definitionText: string, priority: int)` → `Table<string, dynamic>`；[绑定实现 L4263](../../../../src/modules/rts/RTS.cpp#L4263)。
- `removeScriptCheckpoint(name: string)` → `Table<string, dynamic>`；[绑定实现 L4159](../../../../src/modules/rts/RTS.cpp#L4159)。
- `removeSubject(subjectText: string)` → `Table<string, dynamic>`；[绑定实现 L3746](../../../../src/modules/rts/RTS.cpp#L3746)。
- `repairUnits(subjectTexts: string, buildingText: string, append: bool)` → `Table<string, dynamic>`；[绑定实现 L5192](../../../../src/modules/rts/RTS.cpp#L5192)。
- `requestFireSupport(requesterText: string, x: float, y: float, radius: float, shotsPerResponder: int, maxResponders: int)` → `Table<string, dynamic>`；[绑定实现 L5146](../../../../src/modules/rts/RTS.cpp#L5146)。
- `resourceNodeCount()` → `dynamic`；[绑定实现 L3731](../../../../src/modules/rts/RTS.cpp#L3731)。
- `restoreScriptCheckpoint(name: string)` → `Table<string, dynamic>`；[绑定实现 L4156](../../../../src/modules/rts/RTS.cpp#L4156)。
- `scriptContact(factionText: string, targetText: string)` → `Table<string, dynamic>`；[绑定实现 L4203](../../../../src/modules/rts/RTS.cpp#L4203)。
- `scriptResource(factionText: string, resource: string)` → `Table<string, dynamic>`；[绑定实现 L4229](../../../../src/modules/rts/RTS.cpp#L4229)。
- `scriptTerrainElevation(x: int, y: int)` → `Table<string, dynamic>`；[绑定实现 L4177](../../../../src/modules/rts/RTS.cpp#L4177)。
- `scriptTick()` → `dynamic`；[绑定实现 L3735](../../../../src/modules/rts/RTS.cpp#L3735)。
- `sellScriptBuilding(buildingText: string)` → `Table<string, dynamic>`；[绑定实现 L4346](../../../../src/modules/rts/RTS.cpp#L4346)。
- `setBuildingRally(producerText: string, x: float, y: float, attackMove: bool, groupedReinforcements: bool)` → `Table<string, dynamic>`；[绑定实现 L4408](../../../../src/modules/rts/RTS.cpp#L4408)。
- `setReinforcementAutoCancel(producerText: string, seconds: float)` → `Table<string, dynamic>`；[绑定实现 L4505](../../../../src/modules/rts/RTS.cpp#L4505)。
- `setReinforcementFallback(producerText: string, preferred: string, fallback: string)` → `Table<string, dynamic>`；[绑定实现 L4493](../../../../src/modules/rts/RTS.cpp#L4493)。
- `setReinforcementLimit(producerText: string, maximum: int)` → `Table<string, dynamic>`；[绑定实现 L4448](../../../../src/modules/rts/RTS.cpp#L4448)。
- `setReinforcementTransport(producerText: string, transportText: string, minimumLoad: int)` → `Table<string, dynamic>`；[绑定实现 L4516](../../../../src/modules/rts/RTS.cpp#L4516)。
- `setReinforcementTypeLimit(producerText: string, unitType: string, maximum: int)` → `Table<string, dynamic>`；[绑定实现 L4463](../../../../src/modules/rts/RTS.cpp#L4463)。
- `setReinforcementTypePriority(producerText: string, unitType: string, priority: int)` → `Table<string, dynamic>`；[绑定实现 L4481](../../../../src/modules/rts/RTS.cpp#L4481)。
- `setScriptNavigationBlocked(x: int, y: int, blocked: bool)` → `Table<string, dynamic>`；[绑定实现 L4168](../../../../src/modules/rts/RTS.cpp#L4168)。
- `setScriptNavigationCost(x: int, y: int, cost: float)` → `Table<string, dynamic>`；[绑定实现 L4171](../../../../src/modules/rts/RTS.cpp#L4171)。
- `setScriptTerrainElevation(x: int, y: int, elevation: float)` → `Table<string, dynamic>`；[绑定实现 L4174](../../../../src/modules/rts/RTS.cpp#L4174)。
- `setUnitAutoResupply(subjectText: string, enabled: bool)` → `Table<string, dynamic>`；[绑定实现 L5110](../../../../src/modules/rts/RTS.cpp#L5110)。
- `setUnitCloaked(unitText: string, cloaked: bool)` → `Table<string, dynamic>`；[绑定实现 L5294](../../../../src/modules/rts/RTS.cpp#L5294)。
- `setUnitMovementPriority(subjectTexts: string, priority: int)` → `Table<string, dynamic>`；[绑定实现 L4997](../../../../src/modules/rts/RTS.cpp#L4997)。
- `setUnitStance(subjectTexts: Array<dynamic>, stanceText: string, leashRange: float)` → `Table<string, dynamic>`；[绑定实现 L54](../../../../src/modules/rts/RTSFormationBindings.cpp#L54)。
- `setWorkerAutoAssignment(subjectTexts: string, enabled: bool)` → `Table<string, dynamic>`；[绑定实现 L5023](../../../../src/modules/rts/RTS.cpp#L5023)。
- `stageAbility(batch: AtomicBatch, casterText: string, ability: string, targetText: string, x: float, y: float)` → `dynamic`；[绑定实现 L43](../../../../src/modules/rts/RTSStageBindings.cpp#L43)。
- `stagePayment(batch: AtomicBatch, factionText: string, json: string)` → `dynamic`；[绑定实现 L112](../../../../src/modules/rts/RTSStageBindings.cpp#L112)。
- `stageProduction(batch: AtomicBatch, producerText: string, unitText: string, definitionText: string)` → `dynamic`；[绑定实现 L75](../../../../src/modules/rts/RTSStageBindings.cpp#L75)。
- `startScriptConstruction(factionText: string, buildingSubjectText: string, definitionText: string, x: float, y: float, builderText: string)` → `Table<string, dynamic>`；[绑定实现 L4307](../../../../src/modules/rts/RTS.cpp#L4307)。
- `stopUnits(subjectTexts: string)` → `Table<string, dynamic>`；[绑定实现 L5304](../../../../src/modules/rts/RTS.cpp#L5304)。
- `suppressAreaUnits(subjectTexts: string, startX: float, startY: float, endX: float, endY: float, width: float, shotsPerUnit: int)` → `Table<string, dynamic>`；[绑定实现 L4976](../../../../src/modules/rts/RTS.cpp#L4976)。
- `surrenderMatch(matchText: string, factionText: string)` → `Table<string, dynamic>`；[绑定实现 L4041](../../../../src/modules/rts/RTS.cpp#L4041)。
- `unitCount()` → `dynamic`；[绑定实现 L3729](../../../../src/modules/rts/RTS.cpp#L3729)。
- `unloadTransport(transportText: string, x: float, y: float)` → `Table<string, dynamic>`；[绑定实现 L5272](../../../../src/modules/rts/RTS.cpp#L5272)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
