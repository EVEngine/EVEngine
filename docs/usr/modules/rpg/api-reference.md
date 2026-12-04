# rpg：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## RPGActor

- `addAttributeModifier(attribute: string, source: string, op: string, value: float, priority: int)` → `string`；[绑定实现 L712](../../../../src/modules/rpg/RPG.cpp#L712)。
- `canCastSkillReason(skillId: string)` → `string`；[绑定实现 L767](../../../../src/modules/rpg/RPG.cpp#L767)。
- `cancelCastSkill()` → `void`；[绑定实现 L771](../../../../src/modules/rpg/RPG.cpp#L771)。
- `getBaseAttribute(attribute: string)` → `float`；[绑定实现 L705](../../../../src/modules/rpg/RPG.cpp#L705)。
- `getBuffCount()` → `int`；[绑定实现 L752](../../../../src/modules/rpg/RPG.cpp#L752)。
- `getBuffEffectId(index: int)` → `string`；[绑定实现 L753](../../../../src/modules/rpg/RPG.cpp#L753)。
- `getBuffInstanceId(index: int)` → `int`；[绑定实现 L756](../../../../src/modules/rpg/RPG.cpp#L756)。
- `getBuffProp(instanceId: int, key: string, fallback: string)` → `string`；[绑定实现 L758](../../../../src/modules/rpg/RPG.cpp#L758)。
- `getBuffRemaining(index: int)` → `float`；[绑定实现 L755](../../../../src/modules/rpg/RPG.cpp#L755)。
- `getBuffSource(index: int)` → `string`；[绑定实现 L757](../../../../src/modules/rpg/RPG.cpp#L757)。
- `getBuffStacks(index: int)` → `int`；[绑定实现 L754](../../../../src/modules/rpg/RPG.cpp#L754)。
- `getCastProgress()` → `float`；[绑定实现 L774](../../../../src/modules/rpg/RPG.cpp#L774)。
- `getCastingSkillId()` → `string`；[绑定实现 L773](../../../../src/modules/rpg/RPG.cpp#L773)。
- `getCurrent(r: string)` → `float`；[绑定实现 L789](../../../../src/modules/rpg/RPG.cpp#L789)。
- `getMax(r: string)` → `float`；[绑定实现 L792](../../../../src/modules/rpg/RPG.cpp#L792)。
- `getSkillCooldown(skillId: string)` → `float`；[绑定实现 L764](../../../../src/modules/rpg/RPG.cpp#L764)。
- `getStatusCount()` → `int`；[绑定实现 L736](../../../../src/modules/rpg/RPG.cpp#L736)。
- `getStatusEffectId(index: int)` → `string`；[绑定实现 L737](../../../../src/modules/rpg/RPG.cpp#L737)。
- `getStatusInstanceId(index: int)` → `int`；[绑定实现 L740](../../../../src/modules/rpg/RPG.cpp#L740)。
- `getStatusProp(instanceId: int, key: string, fallback: string)` → `string`；[绑定实现 L742](../../../../src/modules/rpg/RPG.cpp#L742)。
- `getStatusRemaining(index: int)` → `float`；[绑定实现 L739](../../../../src/modules/rpg/RPG.cpp#L739)。
- `getStatusSource(index: int)` → `string`；[绑定实现 L741](../../../../src/modules/rpg/RPG.cpp#L741)。
- `getStatusStacks(index: int)` → `int`；[绑定实现 L738](../../../../src/modules/rpg/RPG.cpp#L738)。
- `getXp()` → `float`；[绑定实现 L778](../../../../src/modules/rpg/RPG.cpp#L778)。
- `getXpToNext()` → `float`；[绑定实现 L779](../../../../src/modules/rpg/RPG.cpp#L779)。
- `hasAttribute(attribute: string)` → `bool`；[绑定实现 L711](../../../../src/modules/rpg/RPG.cpp#L711)。
- `hasBuffTag(tag: string)` → `bool`；[绑定实现 L751](../../../../src/modules/rpg/RPG.cpp#L751)。
- `hasStatusTag(tag: string)` → `bool`；[绑定实现 L735](../../../../src/modules/rpg/RPG.cpp#L735)。
- `isCastingSkill()` → `bool`；[绑定实现 L772](../../../../src/modules/rpg/RPG.cpp#L772)。
- `knowsSkill(skillId: string)` → `bool`；[绑定实现 L762](../../../../src/modules/rpg/RPG.cpp#L762)。
- `modifyBaseAttribute(attribute: string, delta: float)` → `dynamic`；[绑定实现 L708](../../../../src/modules/rpg/RPG.cpp#L708)。
- `removeAllAttributeModifiersBySource(source: string)` → `int`；[绑定实现 L723](../../../../src/modules/rpg/RPG.cpp#L723)。
- `removeAttributeModifier(attribute: string, modifierId: string)` → `dynamic`；[绑定实现 L718](../../../../src/modules/rpg/RPG.cpp#L718)。
- `removeAttributeModifiersBySource(attribute: string, source: string)` → `int`；[绑定实现 L722](../../../../src/modules/rpg/RPG.cpp#L722)。
- `removeBuffByEffect(effectId: string)` → `int`；[绑定实现 L747](../../../../src/modules/rpg/RPG.cpp#L747)。
- `removeBuffBySource(source: string)` → `int`；[绑定实现 L748](../../../../src/modules/rpg/RPG.cpp#L748)。
- `removeBuffByTag(tag: string)` → `int`；[绑定实现 L749](../../../../src/modules/rpg/RPG.cpp#L749)。
- `removeStatusByEffect(effectId: string)` → `int`；[绑定实现 L731](../../../../src/modules/rpg/RPG.cpp#L731)。
- `removeStatusBySource(source: string)` → `int`；[绑定实现 L732](../../../../src/modules/rpg/RPG.cpp#L732)。
- `removeStatusByTag(tag: string)` → `int`；[绑定实现 L733](../../../../src/modules/rpg/RPG.cpp#L733)。
- `setSkillCooldown(skillId: string, seconds: float)` → `void`；[绑定实现 L765](../../../../src/modules/rpg/RPG.cpp#L765)。
- `setStatusProp(instanceId: int, key: string, value: string)` → `bool`；[绑定实现 L743](../../../../src/modules/rpg/RPG.cpp#L743)。
- `setXpToNext(value: float)` → `dynamic`；[绑定实现 L780](../../../../src/modules/rpg/RPG.cpp#L780)。

## RPGForge

- `bindBag(bag: Bag)` → `dynamic`；[绑定实现 L1221](../../../../src/modules/rpg/RPG.cpp#L1221)。
- `queueHandle()` → `int`；[绑定实现 L1300](../../../../src/modules/rpg/RPG.cpp#L1300)。
- `settleReady()` → `dynamic`；[绑定实现 L1291](../../../../src/modules/rpg/RPG.cpp#L1291)。
- `syncEquipment()` → `int`；[绑定实现 L1309](../../../../src/modules/rpg/RPG.cpp#L1309)。
- `taskCount()` → `int`；[绑定实现 L1303](../../../../src/modules/rpg/RPG.cpp#L1303)。
- `taskDurationAt(index: int)` → `float`；[绑定实现 L1308](../../../../src/modules/rpg/RPG.cpp#L1308)。
- `taskIdAt(index: int)` → `string`；[绑定实现 L1304](../../../../src/modules/rpg/RPG.cpp#L1304)。
- `taskKindAt(index: int)` → `string`；[绑定实现 L1306](../../../../src/modules/rpg/RPG.cpp#L1306)。
- `taskProgressAt(index: int)` → `float`；[绑定实现 L1307](../../../../src/modules/rpg/RPG.cpp#L1307)。
- `taskStateAt(index: int)` → `string`；[绑定实现 L1305](../../../../src/modules/rpg/RPG.cpp#L1305)。
- `unbind()` → `void`；[绑定实现 L1239](../../../../src/modules/rpg/RPG.cpp#L1239)。

## RPGStoryEventSession

- `getEventId()` → `string`；[绑定实现 L1137](../../../../src/modules/rpg/RPG.cpp#L1137)。
- `getStepCount()` → `int`；[绑定实现 L1136](../../../../src/modules/rpg/RPG.cpp#L1136)。
- `getStepIndex()` → `int`；[绑定实现 L1135](../../../../src/modules/rpg/RPG.cpp#L1135)。

## SettlementContext

- `addTag(tag: string)` → `void`；[绑定实现 L870](../../../../src/modules/rpg/RPG.cpp#L870)。

## 接收者见绑定源码

- `clearAllItemStats()` → `void`；[绑定实现 L1697](../../../../src/modules/rpg/RPG.cpp#L1697)。
- `clearClassDefinitions()` → `void`；[绑定实现 L1708](../../../../src/modules/rpg/RPG.cpp#L1708)。
- `clearEffectDefinitions()` → `void`；[绑定实现 L1403](../../../../src/modules/rpg/RPG.cpp#L1403)。
- `clearGameplayControls()` → `void`；[绑定实现 L1751](../../../../src/modules/rpg/RPG.cpp#L1751)。
- `clearItemStats(itemId: string)` → `void`；[绑定实现 L1696](../../../../src/modules/rpg/RPG.cpp#L1696)。
- `clearLootTables()` → `void`；[绑定实现 L1701](../../../../src/modules/rpg/RPG.cpp#L1701)。
- `clearQuestDefinitions()` → `void`；[绑定实现 L1676](../../../../src/modules/rpg/RPG.cpp#L1676)。
- `clearQuestGenerationArchetypes()` → `void`；[绑定实现 L1429](../../../../src/modules/rpg/RPG.cpp#L1429)。
- `clearSettlementPipeline(pipeline: string)` → `void`；[绑定实现 L1783](../../../../src/modules/rpg/RPG.cpp#L1783)。
- `clearSkillDamage()` → `void`；[绑定实现 L1719](../../../../src/modules/rpg/RPG.cpp#L1719)。
- `clearSkillDefinitions()` → `void`；[绑定实现 L1406](../../../../src/modules/rpg/RPG.cpp#L1406)。
- `clearTraitDefinitions()` → `void`；[绑定实现 L1705](../../../../src/modules/rpg/RPG.cpp#L1705)。
- `generateQuestsJson(json: string)` → `dynamic`；[绑定实现 L1431](../../../../src/modules/rpg/RPG.cpp#L1431)。
- `getCastEventCaster(index: int)` → `RPGActor`；[绑定实现 L1773](../../../../src/modules/rpg/RPG.cpp#L1773)。
- `getCastEventCount()` → `int`；[绑定实现 L1772](../../../../src/modules/rpg/RPG.cpp#L1772)。
- `getCastEventSkillId(index: int)` → `string`；[绑定实现 L1775](../../../../src/modules/rpg/RPG.cpp#L1775)。
- `getCastEventTarget(index: int)` → `RPGActor`；[绑定实现 L1774](../../../../src/modules/rpg/RPG.cpp#L1774)。
- `getClassDefinitionCount()` → `int`；[绑定实现 L1709](../../../../src/modules/rpg/RPG.cpp#L1709)。
- `getEffectDefinitionCount()` → `int`；[绑定实现 L1404](../../../../src/modules/rpg/RPG.cpp#L1404)。
- `getGameplayControlCount()` → `int`；[绑定实现 L1752](../../../../src/modules/rpg/RPG.cpp#L1752)。
- `getItemStatCount()` → `int`；[绑定实现 L1698](../../../../src/modules/rpg/RPG.cpp#L1698)。
- `getLevelUpEventActor(index: int)` → `RPGActor`；[绑定实现 L1681](../../../../src/modules/rpg/RPG.cpp#L1681)。
- `getLevelUpEventCount()` → `int`；[绑定实现 L1680](../../../../src/modules/rpg/RPG.cpp#L1680)。
- `getLevelUpEventNewLevel(index: int)` → `int`；[绑定实现 L1683](../../../../src/modules/rpg/RPG.cpp#L1683)。
- `getLevelUpEventPreviousLevel(index: int)` → `int`；[绑定实现 L1682](../../../../src/modules/rpg/RPG.cpp#L1682)。
- `getLootTableCount()` → `int`；[绑定实现 L1702](../../../../src/modules/rpg/RPG.cpp#L1702)。
- `getName()` → `string`；[绑定实现 L1399](../../../../src/modules/rpg/RPG.cpp#L1399)。
- `getQuestDefinitionCount()` → `int`；[绑定实现 L1677](../../../../src/modules/rpg/RPG.cpp#L1677)。
- `getQuestGenerationArchetypeCount()` → `int`；[绑定实现 L1430](../../../../src/modules/rpg/RPG.cpp#L1430)。
- `getSettlementStageCount(pipeline: string)` → `int`；[绑定实现 L1778](../../../../src/modules/rpg/RPG.cpp#L1778)。
- `getSkillDefinitionCount()` → `int`；[绑定实现 L1407](../../../../src/modules/rpg/RPG.cpp#L1407)。
- `getStatusChangeEventAction(index: int)` → `string`；[绑定实现 L1769](../../../../src/modules/rpg/RPG.cpp#L1769)。
- `getStatusChangeEventActor(index: int)` → `RPGActor`；[绑定实现 L1765](../../../../src/modules/rpg/RPG.cpp#L1765)。
- `getStatusChangeEventCount()` → `int`；[绑定实现 L1764](../../../../src/modules/rpg/RPG.cpp#L1764)。
- `getStatusChangeEventEffectId(index: int)` → `string`；[绑定实现 L1767](../../../../src/modules/rpg/RPG.cpp#L1767)。
- `getStatusChangeEventInstanceId(index: int)` → `int`；[绑定实现 L1766](../../../../src/modules/rpg/RPG.cpp#L1766)。
- `getStatusChangeEventReason(index: int)` → `string`；[绑定实现 L1771](../../../../src/modules/rpg/RPG.cpp#L1771)。
- `getStatusChangeEventSource(index: int)` → `string`；[绑定实现 L1768](../../../../src/modules/rpg/RPG.cpp#L1768)。
- `getStatusChangeEventStacks(index: int)` → `int`；[绑定实现 L1770](../../../../src/modules/rpg/RPG.cpp#L1770)。
- `getTickEventActor(index: int)` → `RPGActor`；[绑定实现 L1759](../../../../src/modules/rpg/RPG.cpp#L1759)。
- `getTickEventCount()` → `int`；[绑定实现 L1758](../../../../src/modules/rpg/RPG.cpp#L1758)。
- `getTickEventEffectId(index: int)` → `string`；[绑定实现 L1761](../../../../src/modules/rpg/RPG.cpp#L1761)。
- `getTickEventInstanceId(index: int)` → `int`；[绑定实现 L1760](../../../../src/modules/rpg/RPG.cpp#L1760)。
- `getTickEventSource(index: int)` → `string`；[绑定实现 L1762](../../../../src/modules/rpg/RPG.cpp#L1762)。
- `getTickEventStacks(index: int)` → `int`；[绑定实现 L1763](../../../../src/modules/rpg/RPG.cpp#L1763)。
- `getTraitDefinitionCount()` → `int`；[绑定实现 L1706](../../../../src/modules/rpg/RPG.cpp#L1706)。
- `getVitalsEventAction(index: int)` → `string`；[绑定实现 L1687](../../../../src/modules/rpg/RPG.cpp#L1687)。
- `getVitalsEventActor(index: int)` → `RPGActor`；[绑定实现 L1685](../../../../src/modules/rpg/RPG.cpp#L1685)。
- `getVitalsEventAmount(index: int)` → `float`；[绑定实现 L1688](../../../../src/modules/rpg/RPG.cpp#L1688)。
- `getVitalsEventCount()` → `int`；[绑定实现 L1684](../../../../src/modules/rpg/RPG.cpp#L1684)。
- `getVitalsEventCurrent(index: int)` → `float`；[绑定实现 L1691](../../../../src/modules/rpg/RPG.cpp#L1691)。
- `getVitalsEventMax(index: int)` → `float`；[绑定实现 L1693](../../../../src/modules/rpg/RPG.cpp#L1693)。
- `getVitalsEventResource(index: int)` → `string`；[绑定实现 L1686](../../../../src/modules/rpg/RPG.cpp#L1686)。
- `getVitalsEventSource(index: int)` → `string`；[绑定实现 L1690](../../../../src/modules/rpg/RPG.cpp#L1690)。
- `globalGameState()` → `GameState`；[绑定实现 L1756](../../../../src/modules/rpg/RPG.cpp#L1756)。
- `hasQuestDefinition(id: string)` → `bool`；[绑定实现 L1678](../../../../src/modules/rpg/RPG.cpp#L1678)。
- `hasSettlementStage(pipeline: string, stage: string)` → `bool`；[绑定实现 L1779](../../../../src/modules/rpg/RPG.cpp#L1779)。
- `publishBattleGameplay(battle: Battle, instanceId: string)` → `dynamic`；[绑定实现 L1720](../../../../src/modules/rpg/RPG.cpp#L1720)。
- `publishProductGameplay(instanceId: string, gameState: GameState, tracker: Tracker, bag: Bag)` → `dynamic`；[绑定实现 L1728](../../../../src/modules/rpg/RPG.cpp#L1728)。
- `registerSkillsFromJson(json: string)` → `int`；[绑定实现 L1405](../../../../src/modules/rpg/RPG.cpp#L1405)。
- `removeSettlementStage(pipeline: string, stage: string)` → `bool`；[绑定实现 L1782](../../../../src/modules/rpg/RPG.cpp#L1782)。
- `unpublishBattleGameplay(instanceId: string)` → `dynamic`；[绑定实现 L1737](../../../../src/modules/rpg/RPG.cpp#L1737)。
- `unpublishProductGameplay(instanceId: string)` → `dynamic`；[绑定实现 L1744](../../../../src/modules/rpg/RPG.cpp#L1744)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
