// ============================================================================
// EVEngine i18n demo — game localization end-to-end.
//
//   eve.I18n  ——  JSON locale tables, dot-path lookup, {name} placeholders,
//                plural rules, default-language fallback, file hot-reload.
//
// Locale files: locales/en.json, locales/zh.json, locales/fr.json.
//
// 操作：数字键 1 / 2 / 3 切换语言，空格切换自动热重载（改 zh.json 看效果）。
// 运行：make run/macosx-debug GAME=examples/i18n
// ============================================================================

persist i18n = eve.I18n()
persist uiReady = false
persist loaded = false
persist showedReload = false

function requireLocale(result) {
    if (!result.ok) throw result.status.summary;
}

function loadLocales() {
    if (loaded) return;
    foreach (lang in ["en", "zh", "fr"])
        requireLocale(i18n.replaceLocaleFromFile(lang, "locales/" + lang + ".json"));
    i18n.setDefaultLanguage("en");
    requireLocale(i18n.selectLanguage("zh"));
    i18n.setAutoReload(true);
    loaded = true;
}

function langLabel(lang) {
    if (lang == "zh") return "中文";
    if (lang == "fr") return "Français";
    return "English";
}

function refresh(reloaded = 0) {
    if (!uiReady || !loaded) return;
    ui.select("root");
    local lang = i18n.getLanguage();

    ui.setText("title", i18n.get("menu.title"));
    ui.setText("lang", i18n.getWithParams("status.language", { lang = langLabel(lang) }));
    ui.setText("reload", i18n.getWithParams("status.reload",
        { on = i18n.isAutoReload() ? "ON" : "OFF" }));

    ui.setText("greeting", i18n.getWithParams("greeting", { name = "EVEngine" }));
    ui.setText("items1", i18n.getPlural("items", 1));
    ui.setText("items5", i18n.getPlural("items", 5));
    ui.setText("apples", i18n.getPlural("apples", 21));

    ui.setText("b1", "1. " + i18n.get("buttons.start"));
    ui.setText("b2", "2. " + i18n.get("buttons.quit"));
    ui.setText("b3", "3. " + i18n.get("buttons.continue"));

    ui.setText("hint", i18n.get("menu.hint"));
    if (reloaded > 0)
        ui.setText("reloaded", i18n.getWithParams("status.reloaded", { n = reloaded }));
    else
        ui.setText("reloaded", "");
    showedReload = reloaded > 0;
}

function buildUI() {
    ui.beginBuild();
    ui.beginWindow("i18n", "root");
    ui.text("", "title");
    ui.separator("sep0");
    ui.text("", "greeting");
    ui.text("", "items1");
    ui.text("", "items5");
    ui.text("", "apples");
    ui.separator("sep1");
    ui.text("", "b1");
    ui.text("", "b2");
    ui.text("", "b3");
    ui.separator("sep2");
    ui.text("", "lang");
    ui.text("", "reload");
    ui.text("", "reloaded");
    ui.text("", "hint");
    ui.end();
    ui.mountBuildAs("root");
    ui.setHostOverlay(true);
    uiReady = true;
}

function eve_init() {
    gfx.setBackgroundColor(0.10, 0.12, 0.16, 1.0);
    loadLocales();
    buildUI();
    refresh();
}

function eve_reload() {
    buildUI();
    refresh();
}

function eve_update(dt) {
    local language = i18n.getLanguage();
    local autoReload = i18n.isAutoReload();
    if (key_just_pressed("1")) requireLocale(i18n.selectLanguage("en"));
    if (key_just_pressed("2")) requireLocale(i18n.selectLanguage("zh"));
    if (key_just_pressed("3")) requireLocale(i18n.selectLanguage("fr"));
    if (key_just_pressed("Space", "space")) i18n.setAutoReload(!autoReload);
    local reloaded = i18n.update(dt);
    if (reloaded > 0 || showedReload || language != i18n.getLanguage() || autoReload != i18n.isAutoReload())
        refresh(reloaded);
}

function eve_render() {
    gfx.clear();
    ui.beginFrameAndRender();
}
