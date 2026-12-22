# rpg：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## RPGActor

- `addAttributeModifier(attribute: string, source: string, op: string, value: float, priority: int)` → `string`；[绑定实现 L719](../../../../src/modules/rpg/RPG.cpp#L719)。
- `canCastSkillReason(skillId: string)` → `string`；[绑定实现 L774](../../../../src/modules/rpg/RPG.cpp#L774)。
- `cancelCastSkill()` → `void`；[绑定实现 L778](../../../../src/modules/rpg/RPG.cpp#L778)。
- `getBaseAttribute(attribute: string)` → `float`；[绑定实现 L712](../../../../src/modules/rpg/RPG.cpp#L712)。
- `getBuffCount()` → `int`；[绑定实现 L759](../../../../src/modules/rpg/RPG.cpp#L759)。
- `getBuffEffectId(index: int)` → `string`；[绑定实现 L760](../../../../src/modules/rpg/RPG.cpp#L760)。
- `getBuffInstanceId(index: int)` → `int`；[绑定实现 L763](../../../../src/modules/rpg/RPG.cpp#L763)。
- `getBuffProp(instanceId: int, key: string, fallback: string)` → `string`；[绑定实现 L765](../../../../src/modules/rpg/RPG.cpp#L765)。
- `getBuffRemaining(index: int)` → `float`；[绑定实现 L762](../../../../src/modules/rpg/RPG.cpp#L762)。
- `getBuffSource(index: int)` → `string`；[绑定实现 L764](../../../../src/modules/rpg/RPG.cpp#L764)。
- `getBuffStacks(index: int)` → `int`；[绑定实现 L761](../../../../src/modules/rpg/RPG.cpp#L761)。
- `getCastProgress()` → `float`；[绑定实现 L781](../../../../src/modules/rpg/RPG.cpp#L781)。
- `getCastingSkillId()` → `string`；[绑定实现 L780](../../../../src/modules/rpg/RPG.cpp#L780)。
- `getCurrent(r: string)` → `float`；[绑定实现 L796](../../../../src/modules/rpg/RPG.cpp#L796)。
- `getMax(r: string)` → `float`；[绑定实现 L799](../../../../src/modules/rpg/RPG.cpp#L799)。
- `getSkillCooldown(skillId: string)` → `float`；[绑定实现 L771](../../../../src/modules/rpg/RPG.cpp#L771)。
- `getStatusCount()` → `int`；[绑定实现 L743](../../../../src/modules/rpg/RPG.cpp#L743)。
- `getStatusEffectId(index: int)` → `string`；[绑定实现 L744](../../../../src/modules/rpg/RPG.cpp#L744)。
- `getStatusInstanceId(index: int)` → `int`；[绑定实现 L747](../../../../src/modules/rpg/RPG.cpp#L747)。
- `getStatusProp(instanceId: int, key: string, fallback: string)` → `string`；[绑定实现 L749](../../../../src/modules/rpg/RPG.cpp#L749)。
- `getStatusRemaining(index: int)` → `float`；[绑定实现 L746](../../../../src/modules/rpg/RPG.cpp#L746)。
- `getStatusSource(index: int)` → `string`；[绑定实现 L748](../../../../src/modules/rpg/RPG.cpp#L748)。
- `getStatusStacks(index: int)` → `int`；[绑定实现 L745](../../../../src/modules/rpg/RPG.cpp#L745)。
- `getXp()` → `float`；[绑定实现 L785](../../../../src/modules/rpg/RPG.cpp#L785)。
- `getXpToNext()` → `float`；[绑定实现 L786](../../../../src/modules/rpg/RPG.cpp#L786)。
- `hasAttribute(attribute: string)` → `bool`；[绑定实现 L718](../../../../src/modules/rpg/RPG.cpp#L718)。
- `hasBuffTag(tag: string)` → `bool`；[绑定实现 L758](../../../../src/modules/rpg/RPG.cpp#L758)。
- `hasStatusTag(tag: string)` → `bool`；[绑定实现 L742](../../../../src/modules/rpg/RPG.cpp#L742)。
- `isCastingSkill()` → `bool`；[绑定实现 L779](../../../../src/modules/rpg/RPG.cpp#L779)。
- `knowsSkill(skillId: string)` → `bool`；[绑定实现 L769](../../../../src/modules/rpg/RPG.cpp#L769)。
- `modifyBaseAttribute(attribute: string, delta: float)` → `dynamic`；[绑定实现 L715](../../../../src/modules/rpg/RPG.cpp#L715)。
- `removeAllAttributeModifiersBySource(source: string)` → `int`；[绑定实现 L730](../../../../src/modules/rpg/RPG.cpp#L730)。
- `removeAttributeModifier(attribute: string, modifierId: string)` → `dynamic`；[绑定实现 L725](../../../../src/modules/rpg/RPG.cpp#L725)。
- `removeAttributeModifiersBySource(attribute: string, source: string)` → `int`；[绑定实现 L729](../../../../src/modules/rpg/RPG.cpp#L729)。
- `removeBuffByEffect(effectId: string)` → `int`；[绑定实现 L754](../../../../src/modules/rpg/RPG.cpp#L754)。
- `removeBuffBySource(source: string)` → `int`；[绑定实现 L755](../../../../src/modules/rpg/RPG.cpp#L755)。
- `removeBuffByTag(tag: string)` → `int`；[绑定实现 L756](../../../../src/modules/rpg/RPG.cpp#L756)。
- `removeStatusByEffect(effectId: string)` → `int`；[绑定实现 L738](../../../../src/modules/rpg/RPG.cpp#L738)。
- `removeStatusBySource(source: string)` → `int`；[绑定实现 L739](../../../../src/modules/rpg/RPG.cpp#L739)。
- `removeStatusByTag(tag: string)` → `int`；[绑定实现 L740](../../../../src/modules/rpg/RPG.cpp#L740)。
- `setSkillCooldown(skillId: string, seconds: float)` → `void`；[绑定实现 L772](../../../../src/modules/rpg/RPG.cpp#L772)。
- `setStatusProp(instanceId: int, key: string, value: string)` → `bool`；[绑定实现 L750](../../../../src/modules/rpg/RPG.cpp#L750)。
- `setXpToNext(value: float)` → `dynamic`；[绑定实现 L787](../../../../src/modules/rpg/RPG.cpp#L787)。

## RPGForge

- `bindBag(bag: Bag)` → `dynamic`；[绑定实现 L1228](../../../../src/modules/rpg/RPG.cpp#L1228)。
- `queueHandle()` → `int`；[绑定实现 L1307](../../../../src/modules/rpg/RPG.cpp#L1307)。
- `settleReady()` → `dynamic`；[绑定实现 L1298](../../../../src/modules/rpg/RPG.cpp#L1298)。
- `syncEquipment()` → `int`；[绑定实现 L1316](../../../../src/modules/rpg/RPG.cpp#L1316)。
- `taskCount()` → `int`；[绑定实现 L1310](../../../../src/modules/rpg/RPG.cpp#L1310)。
- `taskDurationAt(index: int)` → `float`；[绑定实现 L1315](../../../../src/modules/rpg/RPG.cpp#L1315)。
- `taskIdAt(index: int)` → `string`；[绑定实现 L1311](../../../../src/modules/rpg/RPG.cpp#L1311)。
- `taskKindAt(index: int)` → `string`；[绑定实现 L1313](../../../../src/modules/rpg/RPG.cpp#L1313)。
- `taskProgressAt(index: int)` → `float`；[绑定实现 L1314](../../../../src/modules/rpg/RPG.cpp#L1314)。
- `taskStateAt(index: int)` → `string`；[绑定实现 L1312](../../../../src/modules/rpg/RPG.cpp#L1312)。
- `unbind()` → `void`；[绑定实现 L1246](../../../../src/modules/rpg/RPG.cpp#L1246)。

## RPGStoryEventSession

- `getEventId()` → `string`；[绑定实现 L1144](../../../../src/modules/rpg/RPG.cpp#L1144)。
- `getStepCount()` → `int`；[绑定实现 L1143](../../../../src/modules/rpg/RPG.cpp#L1143)。
- `getStepIndex()` → `int`；[绑定实现 L1142](../../../../src/modules/rpg/RPG.cpp#L1142)。

## SettlementContext

- `addTag(tag: string)` → `void`；[绑定实现 L877](../../../../src/modules/rpg/RPG.cpp#L877)。

## 接收者见绑定源码

- `clearAllItemStats()` → `void`；[绑定实现 L1704](../../../../src/modules/rpg/RPG.cpp#L1704)。
- `clearClassDefinitions()` → `void`；[绑定实现 L1715](../../../../src/modules/rpg/RPG.cpp#L1715)。
- `clearEffectDefinitions()` → `void`；[绑定实现 L1410](../../../../src/modules/rpg/RPG.cpp#L1410)。
- `clearGameplayControls()` → `void`；[绑定实现 L1758](../../../../src/modules/rpg/RPG.cpp#L1758)。
- `clearItemStats(itemId: string)` → `void`；[绑定实现 L1703](../../../../src/modules/rpg/RPG.cpp#L1703)。
- `clearLootTables()` → `void`；[绑定实现 L1708](../../../../src/modules/rpg/RPG.cpp#L1708)。
- `clearQuestDefinitions()` → `void`；[绑定实现 L1683](../../../../src/modules/rpg/RPG.cpp#L1683)。
- `clearQuestGenerationArchetypes()` → `void`；[绑定实现 L1436](../../../../src/modules/rpg/RPG.cpp#L1436)。
- `clearSettlementPipeline(pipeline: string)` → `void`；[绑定实现 L1790](../../../../src/modules/rpg/RPG.cpp#L1790)。
- `clearSkillDamage()` → `void`；[绑定实现 L1726](../../../../src/modules/rpg/RPG.cpp#L1726)。
- `clearSkillDefinitions()` → `void`；[绑定实现 L1413](../../../../src/modules/rpg/RPG.cpp#L1413)。
- `clearTraitDefinitions()` → `void`；[绑定实现 L1712](../../../../src/modules/rpg/RPG.cpp#L1712)。
- `generateQuestsJson(json: string)` → `dynamic`；[绑定实现 L1438](../../../../src/modules/rpg/RPG.cpp#L1438)。
- `getCastEventCaster(index: int)` → `RPGActor`；[绑定实现 L1780](../../../../src/modules/rpg/RPG.cpp#L1780)。
- `getCastEventCount()` → `int`；[绑定实现 L1779](../../../../src/modules/rpg/RPG.cpp#L1779)。
- `getCastEventSkillId(index: int)` → `string`；[绑定实现 L1782](../../../../src/modules/rpg/RPG.cpp#L1782)。
- `getCastEventTarget(index: int)` → `RPGActor`；[绑定实现 L1781](../../../../src/modules/rpg/RPG.cpp#L1781)。
- `getClassDefinitionCount()` → `int`；[绑定实现 L1716](../../../../src/modules/rpg/RPG.cpp#L1716)。
- `getEffectDefinitionCount()` → `int`；[绑定实现 L1411](../../../../src/modules/rpg/RPG.cpp#L1411)。
- `getGameplayControlCount()` → `int`；[绑定实现 L1759](../../../../src/modules/rpg/RPG.cpp#L1759)。
- `getItemStatCount()` → `int`；[绑定实现 L1705](../../../../src/modules/rpg/RPG.cpp#L1705)。
- `getLevelUpEventActor(index: int)` → `RPGActor`；[绑定实现 L1688](../../../../src/modules/rpg/RPG.cpp#L1688)。
- `getLevelUpEventCount()` → `int`；[绑定实现 L1687](../../../../src/modules/rpg/RPG.cpp#L1687)。
- `getLevelUpEventNewLevel(index: int)` → `int`；[绑定实现 L1690](../../../../src/modules/rpg/RPG.cpp#L1690)。
- `getLevelUpEventPreviousLevel(index: int)` → `int`；[绑定实现 L1689](../../../../src/modules/rpg/RPG.cpp#L1689)。
- `getLootTableCount()` → `int`；[绑定实现 L1709](../../../../src/modules/rpg/RPG.cpp#L1709)。
- `getName()` → `string`；[绑定实现 L1406](../../../../src/modules/rpg/RPG.cpp#L1406)。
- `getQuestDefinitionCount()` → `int`；[绑定实现 L1684](../../../../src/modules/rpg/RPG.cpp#L1684)。
- `getQuestGenerationArchetypeCount()` → `int`；[绑定实现 L1437](../../../../src/modules/rpg/RPG.cpp#L1437)。
- `getSettlementStageCount(pipeline: string)` → `int`；[绑定实现 L1785](../../../../src/modules/rpg/RPG.cpp#L1785)。
- `getSkillDefinitionCount()` → `int`；[绑定实现 L1414](../../../../src/modules/rpg/RPG.cpp#L1414)。
- `getStatusChangeEventAction(index: int)` → `string`；[绑定实现 L1776](../../../../src/modules/rpg/RPG.cpp#L1776)。
- `getStatusChangeEventActor(index: int)` → `RPGActor`；[绑定实现 L1772](../../../../src/modules/rpg/RPG.cpp#L1772)。
- `getStatusChangeEventCount()` → `int`；[绑定实现 L1771](../../../../src/modules/rpg/RPG.cpp#L1771)。
- `getStatusChangeEventEffectId(index: int)` → `string`；[绑定实现 L1774](../../../../src/modules/rpg/RPG.cpp#L1774)。
- `getStatusChangeEventInstanceId(index: int)` → `int`；[绑定实现 L1773](../../../../src/modules/rpg/RPG.cpp#L1773)。
- `getStatusChangeEventReason(index: int)` → `string`；[绑定实现 L1778](../../../../src/modules/rpg/RPG.cpp#L1778)。
- `getStatusChangeEventSource(index: int)` → `string`；[绑定实现 L1775](../../../../src/modules/rpg/RPG.cpp#L1775)。
- `getStatusChangeEventStacks(index: int)` → `int`；[绑定实现 L1777](../../../../src/modules/rpg/RPG.cpp#L1777)。
- `getTickEventActor(index: int)` → `RPGActor`；[绑定实现 L1766](../../../../src/modules/rpg/RPG.cpp#L1766)。
- `getTickEventCount()` → `int`；[绑定实现 L1765](../../../../src/modules/rpg/RPG.cpp#L1765)。
- `getTickEventEffectId(index: int)` → `string`；[绑定实现 L1768](../../../../src/modules/rpg/RPG.cpp#L1768)。
- `getTickEventInstanceId(index: int)` → `int`；[绑定实现 L1767](../../../../src/modules/rpg/RPG.cpp#L1767)。
- `getTickEventSource(index: int)` → `string`；[绑定实现 L1769](../../../../src/modules/rpg/RPG.cpp#L1769)。
- `getTickEventStacks(index: int)` → `int`；[绑定实现 L1770](../../../../src/modules/rpg/RPG.cpp#L1770)。
- `getTraitDefinitionCount()` → `int`；[绑定实现 L1713](../../../../src/modules/rpg/RPG.cpp#L1713)。
- `getVitalsEventAction(index: int)` → `string`；[绑定实现 L1694](../../../../src/modules/rpg/RPG.cpp#L1694)。
- `getVitalsEventActor(index: int)` → `RPGActor`；[绑定实现 L1692](../../../../src/modules/rpg/RPG.cpp#L1692)。
- `getVitalsEventAmount(index: int)` → `float`；[绑定实现 L1695](../../../../src/modules/rpg/RPG.cpp#L1695)。
- `getVitalsEventCount()` → `int`；[绑定实现 L1691](../../../../src/modules/rpg/RPG.cpp#L1691)。
- `getVitalsEventCurrent(index: int)` → `float`；[绑定实现 L1698](../../../../src/modules/rpg/RPG.cpp#L1698)。
- `getVitalsEventMax(index: int)` → `float`；[绑定实现 L1700](../../../../src/modules/rpg/RPG.cpp#L1700)。
- `getVitalsEventResource(index: int)` → `string`；[绑定实现 L1693](../../../../src/modules/rpg/RPG.cpp#L1693)。
- `getVitalsEventSource(index: int)` → `string`；[绑定实现 L1697](../../../../src/modules/rpg/RPG.cpp#L1697)。
- `globalGameState()` → `GameState`；[绑定实现 L1763](../../../../src/modules/rpg/RPG.cpp#L1763)。
- `hasQuestDefinition(id: string)` → `bool`；[绑定实现 L1685](../../../../src/modules/rpg/RPG.cpp#L1685)。
- `hasSettlementStage(pipeline: string, stage: string)` → `bool`；[绑定实现 L1786](../../../../src/modules/rpg/RPG.cpp#L1786)。
- `publishBattleGameplay(battle: Battle, instanceId: string)` → `dynamic`；[绑定实现 L1727](../../../../src/modules/rpg/RPG.cpp#L1727)。
- `publishProductGameplay(instanceId: string, gameState: GameState, tracker: Tracker, bag: Bag)` → `dynamic`；[绑定实现 L1735](../../../../src/modules/rpg/RPG.cpp#L1735)。
- `registerSkillsFromJson(json: string)` → `int`；[绑定实现 L1412](../../../../src/modules/rpg/RPG.cpp#L1412)。
- `removeSettlementStage(pipeline: string, stage: string)` → `bool`；[绑定实现 L1789](../../../../src/modules/rpg/RPG.cpp#L1789)。
- `unpublishBattleGameplay(instanceId: string)` → `dynamic`；[绑定实现 L1744](../../../../src/modules/rpg/RPG.cpp#L1744)。
- `unpublishProductGameplay(instanceId: string)` → `dynamic`；[绑定实现 L1751](../../../../src/modules/rpg/RPG.cpp#L1751)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
