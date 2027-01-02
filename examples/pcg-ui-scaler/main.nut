eve_init=function(){
    local settings=eve.ParentScalerSettings();settings.partScreen=true;settings.maxHeight=500.0;
    local input=eve.ParentScalerInput();input.hasCanvas=true;input.targetCount=2;input.canvasHeight=640.0;
    local state=eve.ParentScalerState();local output=eve.ParentScalerOutput();
    local evaluated=eve.evaluateParentScaler(state,output,settings,input);
    if(!evaluated.ok)throw evaluated.status.summary;
    if(!output.applyHeight||output.height!=500.0)throw "pcg-ui-scaler: incorrect clamped height";
    local canvasHeight=input.canvasHeight.tointeger(),maxHeight=settings.maxHeight.tointeger(),height=output.height.tointeger();

    ui.setTheme("dark");ui.beginBuild();ui.beginWindow("Pcg Parent Scaler", "root");
    ui.sectionHeader("PART SCREEN MODE", "mode");
    ui.text("Canvas height", "canvas-label");ui.sameLine("canvas-line");ui.badge(canvasHeight+" px", "canvas-value");
    ui.text("Maximum height", "maximum-label");ui.sameLine("maximum-line");ui.badge(maxHeight+" px", "maximum-value");
    ui.separator("result-separator");
    ui.textWrapped("The target panel follows canvas height and clamps to Pcg's configured maximum.",520.0,"description");
    ui.progress(output.height/input.canvasHeight,"height-progress",height+" / "+canvasHeight);
    ui.beginCard("result-card");ui.sectionHeader("APPLIED OUTPUT", "result-title");
    ui.text(input.targetCount+" caller-owned Rect targets", "target-count");
    ui.badge("HEIGHT "+height, "result-height");ui.end();
    ui.end();ui.mountBuildAs("pcg-parent-scaler");ui.setHostSize(620.0,output.height);
    ui.setHostPos(170.0,70.0,0.0,0.0);ui.setHostMovable(false);ui.setHostResizable(false);
    print("PCG_PARENT_SCALER_READY canvas=640 mode=part targets=2 height="+output.height+"\n");
};

eve_update=function(dt){};
eve_render=function(){gfx.clear();ui.beginFrameAndRender();};
