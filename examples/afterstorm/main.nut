import { new_game, register_items, game_action, update_game } from "./scripts/simulation.nut"
import { create_view, render_game } from "./scripts/presentation.nut"

local game=null, view=null, sources={}, soundData=[]
local keyboardMoving=false
::afterstorm_observation <- {}

function observe_game() {
    // Read-only projection for Play Host. Native owners remain authoritative.
    afterstorm_observation = {phase=game.phase,x=game.player.getX(),y=game.player.getY(),
        power=game.power,bridge=game.bridge,repaired=game.repaired,near=game.near,
        copper=game.bag.countItem("copper"),timber=game.bag.countItem("timber"),
        battery=game.bag.countItem("battery"),mail=game.bag.countItem("mail"),
        valves=clone game.valves,valve=game.valve,repairs=game.repairs,mistakes=game.mistakes,
        elapsed=game.elapsed,paused=game.paused}
}

function afterstorm_action(action) {
    if(action=="restart") {game=new_game();keyboardMoving=false}
    else game_action(game,action)
    observe_game()
}

eve_init = function() {
    gfx.setBackgroundColor(0.08,0.14,0.19,1.0)
    register_items()
    game=new_game()
    view=create_view()
    foreach(name in ["wind","pickup","repair","deny","click","win"]) {
        local data=eve.Sound().newSoundDataFromFile("assets/audio/"+name+".wav")
        soundData.push(data)
        sources[name] <- audio.newSource(data)
        sources[name].setVolume(name=="wind" ? 0.18 : 0.4)
    }
    sources.wind.setLooping(true)
    sources.wind.play()
    observe_game()
}

eve_update = function(dt) {
    if(key_just_pressed("R")) afterstorm_action("restart")
    if(key_just_pressed("Return")) afterstorm_action("start")
    if(key_just_pressed("E")) afterstorm_action("interact")
    if(key_just_pressed("Escape")) afterstorm_action("cancel")
    if(key_just_pressed("P")) afterstorm_action("pause")
    if(key_just_pressed("M")) afterstorm_action("mute")
    if(game.phase=="tuning") {
        foreach(pair in [["Left","left"],["Right","right"],["Up","up"],["Down","down"]])
            if(key_just_pressed(pair[0])) afterstorm_action(pair[1])
    } else if(game.phase=="explore") {
        local x=0.0,y=0.0
        if(keyboard.isDown("A") || keyboard.isDown("Left")) x-=1.0
        if(keyboard.isDown("D") || keyboard.isDown("Right")) x+=1.0
        if(keyboard.isDown("W") || keyboard.isDown("Up")) y-=1.0
        if(keyboard.isDown("S") || keyboard.isDown("Down")) y+=1.0
        if(x!=0 || y!=0) {game.ax=x;game.ay=y;keyboardMoving=true}
        else if(keyboardMoving) {game.ax=0.0;game.ay=0.0;keyboardMoving=false}
    }
    game.accumulator+=dt>0.1 ? 0.1 : dt
    while(game.accumulator>=1.0/60.0) {
        update_game(game,1.0/60.0)
        game.accumulator-=1.0/60.0
    }
    audio.setVolume(game.muted ? 0.0 : 1.0)
    if(game.cue!="") {sources[game.cue].play();game.cue=""}
    observe_game()
}

eve_render = function() {render_game(view,game)}
eve_quit = function() {
    foreach(source in sources) source.stop()
    game=null;view=null;sources={};soundData=[]
}
