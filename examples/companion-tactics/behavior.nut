// Native NpcAiWorld behavior. Each intent selects one different state.
function ctBehavior() {
    local intents=["follow","attack","heal","guard","dodge","down"];
    local states=[];
    foreach(id in intents) {
        local transitions=[];
        foreach(target in intents) if(target!=id) {
            transitions.append({targetState=target,priority=10,
                conditions=[{key="intent",op="Equal",value=target}]});
        }
        states.append({id=id,transitions=transitions});
    }
    return ctRequire(eve.json.encode({id="companion",schemaVersion=1,initialState="follow",
        blackboardSchema=[{key="intent",type="String",["default"]="follow"}],states=states}),
        "encode companion behavior");
}
