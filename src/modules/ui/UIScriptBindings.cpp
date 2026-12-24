#include "common/SquirrelBinding.h"
#include "graphics/Canvas.h"
#include "graphics/Texture.h"
#include "ui/ParentScaler.h"
#include "ui/PcgColorPreviewSync.h"
#include "ui/PcgControllerSelection.h"
#include "ui/PcgDraggableWindow.h"
#include "ui/PcgLoadingScreen.h"
#include "ui/PcgPhotoModeApplyPlan.h"
#include "ui/PcgPhotoModeApplySeam.h"
#include "ui/PcgPhotoModeColorPicker.h"
#include "ui/PcgPhotoModePanels.h"
#include "ui/PcgPhotoModeRanges.h"
#include "ui/PcgPhotoModeRuntimeUI.h"
#include "ui/PcgPhotoModeSession.h"
#include "ui/PcgPhotoModeValues.h"
#include "ui/PcgScreenshotSavedNotice.h"
#include "ui/PcgTooltip.h"
#include "ui/UI.h"
#include "ui/Widget.h"

#include <squirrel.h>
#include <cmath>
#include <simplesquirrel/simplesquirrel.hpp>

namespace eve::ui {
namespace detail {
// Internal module binding entry point; no cross-module callers.
void injectUIComponentClass(ssq::Table& eveTable);
}  // namespace detail
namespace {

UI* uiFromStack(HSQUIRRELVM vm) {
    UI* self = nullptr;
    if (SQ_FAILED(sq_getinstanceup(vm, 1, reinterpret_cast<SQUserPointer*>(&self), nullptr)) || !self) return nullptr;
    return self;
}

std::string optionalEase(HSQUIRRELVM vm, SQInteger idx, SQInteger n) {
    if (n < idx) return "smoothstep";
    const SQChar* ease = nullptr;
    if (SQ_FAILED(sq_getstring(vm, idx, &ease)) || !ease) return "smoothstep";
    return ease;
}

float optionalDelay(HSQUIRRELVM vm, SQInteger idx, SQInteger n) {
    if (n < idx) return 0.f;
    SQFloat delay = 0.f;
    if (SQ_FAILED(sq_getfloat(vm, idx, &delay))) return 0.f;
    return float(delay);
}

/** Script: animateHostPos(x, y, durationMs [, ease [, delayMs]]). */
SQInteger sqAnimateHostPos(HSQUIRRELVM vm) {
    const SQInteger n = sq_gettop(vm);
    if (n < 4 || n > 6) return sq_throwerror(vm, "UI.animateHostPos expects (x, y, durationMs [, ease [, delayMs]])");
    UI* self = uiFromStack(vm);
    if (!self) return sq_throwerror(vm, "invalid UI");
    SQFloat x = 0.f, y = 0.f, durationMs = 0.f;
    if (SQ_FAILED(sq_getfloat(vm, 2, &x)) || SQ_FAILED(sq_getfloat(vm, 3, &y)) ||
        SQ_FAILED(sq_getfloat(vm, 4, &durationMs)))
        return sq_throwerror(vm, "UI.animateHostPos expects float x/y/durationMs");
    self->animateHostPos(float(x), float(y), float(durationMs), optionalEase(vm, 5, n), optionalDelay(vm, 6, n));
    return 0;
}

/** Script: animateHostSize(w, h, durationMs [, ease [, delayMs]]). */
SQInteger sqAnimateHostSize(HSQUIRRELVM vm) {
    const SQInteger n = sq_gettop(vm);
    if (n < 4 || n > 6) return sq_throwerror(vm, "UI.animateHostSize expects (w, h, durationMs [, ease [, delayMs]])");
    UI* self = uiFromStack(vm);
    if (!self) return sq_throwerror(vm, "invalid UI");
    SQFloat w = 0.f, h = 0.f, durationMs = 0.f;
    if (SQ_FAILED(sq_getfloat(vm, 2, &w)) || SQ_FAILED(sq_getfloat(vm, 3, &h)) ||
        SQ_FAILED(sq_getfloat(vm, 4, &durationMs)))
        return sq_throwerror(vm, "UI.animateHostSize expects float w/h/durationMs");
    self->animateHostSize(float(w), float(h), float(durationMs), optionalEase(vm, 5, n), optionalDelay(vm, 6, n));
    return 0;
}

/** Script: animateHostOverlayAlpha(alpha, durationMs [, ease [, delayMs]]). */
SQInteger sqAnimateHostOverlayAlpha(HSQUIRRELVM vm) {
    const SQInteger n = sq_gettop(vm);
    if (n < 3 || n > 5)
        return sq_throwerror(vm, "UI.animateHostOverlayAlpha expects (alpha, durationMs [, ease [, delayMs]])");
    UI* self = uiFromStack(vm);
    if (!self) return sq_throwerror(vm, "invalid UI");
    SQFloat alpha = 0.f, durationMs = 0.f;
    if (SQ_FAILED(sq_getfloat(vm, 2, &alpha)) || SQ_FAILED(sq_getfloat(vm, 3, &durationMs)))
        return sq_throwerror(vm, "UI.animateHostOverlayAlpha expects float alpha/durationMs");
    self->animateHostOverlayAlpha(float(alpha), float(durationMs), optionalEase(vm, 4, n), optionalDelay(vm, 5, n));
    return 0;
}

/** Script: animateItemOpacity(id, opacity, durationMs [, ease [, delayMs]]). */
SQInteger sqAnimateItemOpacity(HSQUIRRELVM vm) {
    const SQInteger n = sq_gettop(vm);
    if (n < 4 || n > 6)
        return sq_throwerror(vm, "UI.animateItemOpacity expects (id, opacity, durationMs [, ease [, delayMs]])");
    UI* self = uiFromStack(vm);
    if (!self) return sq_throwerror(vm, "invalid UI");
    const SQChar* id      = nullptr;
    SQFloat       opacity = 0.f, durationMs = 0.f;
    if (SQ_FAILED(sq_getstring(vm, 2, &id)) || SQ_FAILED(sq_getfloat(vm, 3, &opacity)) ||
        SQ_FAILED(sq_getfloat(vm, 4, &durationMs)))
        return sq_throwerror(vm, "UI.animateItemOpacity expects (string id, float opacity, float durationMs)");
    self->animateItemOpacity(id ? id : "", float(opacity), float(durationMs), optionalEase(vm, 5, n),
                             optionalDelay(vm, 6, n));
    return 0;
}

/** Script: animateItemValue(id, value, durationMs [, ease [, delayMs]]). */
SQInteger sqAnimateItemValue(HSQUIRRELVM vm) {
    const SQInteger n = sq_gettop(vm);
    if (n < 4 || n > 6)
        return sq_throwerror(vm, "UI.animateItemValue expects (id, value, durationMs [, ease [, delayMs]])");
    UI* self = uiFromStack(vm);
    if (!self) return sq_throwerror(vm, "invalid UI");
    const SQChar* id    = nullptr;
    SQFloat       value = 0.f, durationMs = 0.f;
    if (SQ_FAILED(sq_getstring(vm, 2, &id)) || SQ_FAILED(sq_getfloat(vm, 3, &value)) ||
        SQ_FAILED(sq_getfloat(vm, 4, &durationMs)))
        return sq_throwerror(vm, "UI.animateItemValue expects (string id, float value, float durationMs)");
    if (!std::isfinite(float(value)) || !std::isfinite(float(durationMs)) || !std::isfinite(optionalDelay(vm, 6, n)))
        return sq_throwerror(vm, "UI.animateItemValue expects finite value/duration/delay");
    self->animateItemValue(id ? id : "", float(value), float(durationMs), optionalEase(vm, 5, n),
                           optionalDelay(vm, 6, n));
    return 0;
}

/** Script: animateItemPos(id, x, y, durationMs [, ease [, delayMs]]). */
SQInteger sqAnimateItemPos(HSQUIRRELVM vm) {
    const SQInteger n = sq_gettop(vm);
    if (n < 5 || n > 7)
        return sq_throwerror(vm, "UI.animateItemPos expects (id, x, y, durationMs [, ease [, delayMs]])");
    UI* self = uiFromStack(vm);
    if (!self) return sq_throwerror(vm, "invalid UI");
    const SQChar* id = nullptr;
    SQFloat       x = 0.f, y = 0.f, durationMs = 0.f;
    if (SQ_FAILED(sq_getstring(vm, 2, &id)) || SQ_FAILED(sq_getfloat(vm, 3, &x)) || SQ_FAILED(sq_getfloat(vm, 4, &y)) ||
        SQ_FAILED(sq_getfloat(vm, 5, &durationMs)))
        return sq_throwerror(vm, "UI.animateItemPos expects (string id, float x/y/durationMs)");
    self->animateItemPos(id ? id : "", float(x), float(y), float(durationMs), optionalEase(vm, 6, n),
                         optionalDelay(vm, 7, n));
    return 0;
}

/** Script: cancelItemTweens([id]). */
SQInteger sqCancelItemTweens(HSQUIRRELVM vm) {
    const SQInteger n = sq_gettop(vm);
    if (n < 1 || n > 2) return sq_throwerror(vm, "UI.cancelItemTweens expects ([id])");
    UI* self = uiFromStack(vm);
    if (!self) return sq_throwerror(vm, "invalid UI");
    if (n < 2) {
        self->cancelItemTweens("");
        return 0;
    }
    const SQChar* id = nullptr;
    if (SQ_FAILED(sq_getstring(vm, 2, &id))) return sq_throwerror(vm, "UI.cancelItemTweens id must be a string");
    self->cancelItemTweens(id ? id : "");
    return 0;
}

void addOptionalTweenFunc(ssq::Class& cls, const char* name, SQFUNCTION func, SQInteger minParams,
                          const SQChar* typemask) {
    HSQUIRRELVM vm = cls.getHandle();
    sq_pushobject(vm, cls.getRaw());
    sq_pushstring(vm, name, -1);
    sq_newclosure(vm, func, 0);
    sq_setparamscheck(vm, -minParams, typemask);
    sq_newslot(vm, -3, SQFalse);
    sq_poptop(vm);
}

}  // namespace

void UI::expose(ssq::Table& table) {
    auto cls = table.addClass(name, UI::create, false);
    expose(cls);
    detail::injectUIComponentClass(table);
    exposeParentScalerBindings(table);
    exposePcgColorPreviewSyncBindings(table);
    exposePcgControllerSelectionBindings(table);
    exposePcgDraggableWindowBindings(table);
    exposePcgPhotoModeApplyPlanBindings(table);
    exposePcgPhotoModePanelsBindings(table);
    exposePcgPhotoModeRuntimeUIBindings(table);
    exposePcgPhotoModeValuesBindings(table);
    exposePcgPhotoModeSessionBindings(table);
    exposePcgPhotoModeRangesBindings(table);
    exposePcgPhotoModeColorPickerBindings(table);
    exposePcgScreenshotSavedNoticeBindings(table);
    exposePcgLoadingScreenBindings(table);
    exposePcgTooltipBindings(table);
}

void UI::expose(ssq::Class& cls) {
    cls.addFunc("getName", &UI::getName);
    cls.addFunc("initBackend", &UI::initBackend);
    cls.addFunc("isBackendReady", &UI::isBackendReady);
    cls.addFunc("beginFrameAndRender", &UI::beginFrameAndRender);
    cls.addFunc("dispatchEvents", &UI::dispatchEvents);
    cls.addFunc("wantCaptureMouse", &UI::wantCaptureMouse);
    cls.addFunc("wantCaptureKeyboard", &UI::wantCaptureKeyboard);

    cls.addFunc("select", &UI::select);
    cls.addFunc("bindOwner", &UI::bindOwner);
    cls.addFunc("mountBuildAs", &UI::mountBuildAs);
    cls.addFunc("remountBuildAs", &UI::remountBuildAs);

    cls.addFunc("beginBuild", &UI::beginBuild);
    cls.addFunc("beginWindow", &UI::beginWindow);
    cls.addFunc("beginGroup", &UI::beginGroup);
    cls.addFunc("beginList", &UI::beginList);
    cls.addFunc("beginCollapsing", &UI::beginCollapsing);
    cls.addFunc("beginChild", &UI::beginChild);
    cls.addFunc("beginCard", &UI::beginCard);
    cls.addFunc("beginNinePatch", &UI::beginNinePatch);
    cls.addFunc("beginMenuBar", &UI::beginMenuBar);
    cls.addFunc("beginMenu", &UI::beginMenu);
    cls.addFunc("beginToolbar", &UI::beginToolbar);
    cls.addFunc("beginToolbox", &UI::beginToolbox);
    cls.addFunc("beginSidebar", &UI::beginSidebar);
    cls.addFunc("beginStatusBar", &UI::beginStatusBar);
    cls.addFunc("beginSplitPane", &UI::beginSplitPane);
    cls.addFunc("beginTabBar", &UI::beginTabBar);
    cls.addFunc("beginTabContainer", &UI::beginTabContainer);
    cls.addFunc("beginPanelFrame", &UI::beginPanelFrame);
    cls.addFunc("beginDockArea", &UI::beginDockArea);
    cls.addFunc("beginAppFrame", &UI::beginAppFrame);
    cls.addFunc("addTab", &UI::addTab);
    cls.addFunc("beginScrollList", &UI::beginScrollList);
    cls.addFunc("beginFlex", &UI::beginFlex);
    cls.addFunc("beginRow", &UI::beginRow);
    cls.addFunc("beginColumn", &UI::beginColumn);
    cls.addFunc("beginGrid", &UI::beginGrid);
    cls.addFunc("end", &UI::end);
    cls.addFunc("text", &UI::addText);
    cls.addFunc("textWrapped", &UI::addTextWrapped);
    cls.addFunc("button", &UI::addButton);
    cls.addFunc("icon", &UI::addIcon);
    cls.addFunc("iconButton", &UI::addIconButton);
    cls.addFunc("sameLine", &UI::addSameLine);
    cls.addFunc("separator", &UI::addSeparator);
    cls.addFunc("checkbox", &UI::addCheckbox);
    cls.addFunc("slider", &UI::addSlider);
    cls.addFunc("colorPalette", &UI::addColorPalette);
    cls.addFunc("progress", &UI::addProgress);
    cls.addFunc("image", &UI::addImage);
    cls.addFunc("ninePatch", &UI::addNinePatch);
    cls.addFunc("imageButton", &UI::addImageButton);
    cls.addFunc("viewport", &UI::addViewport);
    cls.addFunc("combo", &UI::addCombo);
    cls.addFunc("link", &UI::addLink);
    cls.addFunc("setItemTextInput", &UI::setItemTextInput);
    cls.addFunc("setItemHelp", &UI::setItemHelp);
    cls.addFunc("inputText", &UI::addInputText);
    cls.addFunc("searchField", &UI::addSearchField);
    cls.addFunc("switch", &UI::addSwitch);
    cls.addFunc("badge", &UI::addBadge);
    cls.addFunc("sectionHeader", &UI::addSectionHeader);
    cls.addFunc("menuItem", &UI::addMenuItem);
    cls.addFunc("spacer", &UI::addSpacer);
    cls.addFunc("setItemFlexGrow", &UI::setItemFlexGrow);
    cls.addFunc("setItemFlexShrink", &UI::setItemFlexShrink);
    cls.addFunc("setItemFlexBasis", &UI::setItemFlexBasis);
    cls.addFunc("setItemAlignSelf", &UI::setItemAlignSelf);
    cls.addFunc("setItemAspectRatio", &UI::setItemAspectRatio);
    cls.addFunc("setItemGridColumnSpan", &UI::setItemGridColumnSpan);
    cls.addFunc("setItemSize", &UI::setItemSize);
    cls.addFunc("setItemMargin", &UI::setItemMargin);
    cls.addFunc("setItemPadding", &UI::setItemPadding);
    cls.addFunc("setItemMinSize", &UI::setItemMinSize);
    cls.addFunc("setItemMaxSize", &UI::setItemMaxSize);
    cls.addFunc("setItemPercent", &UI::setItemPercent);
    cls.addFunc("setItemAbsolute", &UI::setItemAbsolute);
    cls.addFunc("setItemTooltip", &UI::setItemTooltip);
    cls.addFunc("setItemDragSource", &UI::setItemDragSource);
    cls.addFunc("setItemDropTarget", &UI::setItemDropTarget);
    cls.addFunc("setItemEnabled", &UI::setItemEnabled);
    cls.addFunc("setItemSelected", &UI::setItemSelected);
    cls.addFunc("setItemFocusMode", &UI::setItemFocusMode);
    cls.addFunc("setItemMouseFilter", &UI::setItemMouseFilter);
    cls.addFunc("setItemTheme", &UI::setItemTheme);
    cls.addFunc("setThemeScope", &UI::setThemeScope);
    cls.addFunc("setItemStyleClass", &UI::setItemStyleClass);
    cls.addFunc("setStyleScope", &UI::setStyleScope);
    cls.addFunc("setItemTabIndex", &UI::setItemTabIndex);
    cls.addFunc("setItemFocusOrder", &UI::setItemFocusOrder);
    cls.addFunc("setItemFocusNeighbors", &UI::setItemFocusNeighbors);
    cls.addFunc("setItemAccessibility", &UI::setItemAccessibility);
    cls.addFunc("setFlexAlign", &UI::setFlexAlign);
    cls.addFunc("setFlexJustify", &UI::setFlexJustify);
    cls.addFunc("setLayoutGaps", &UI::setLayoutGaps);
    cls.addFunc("setFlexWrap", &UI::setFlexWrap);
    cls.addFunc("setLayoutOverflow", &UI::setLayoutOverflow);
    cls.addFunc("listItem", &UI::addListItem);
    cls.addFunc("mountBuild", &UI::mountBuild);

    cls.addFunc("setText", &UI::setText);
    cls.addFunc("setTextWrap", &UI::setTextWrap);
    cls.addFunc("setVisible", &UI::setVisible);
    cls.addFunc("setEnabled", &UI::setEnabled);
    cls.addFunc("setChecked", &UI::setChecked);
    cls.addFunc("setValue", &UI::setValue);
    cls.addFunc("setValueText", &UI::setValueText);
    cls.addFunc("setColor", &UI::setColor);
    cls.addFunc("setImageTint", &UI::setImageTint);
    cls.addFunc("setImageUv", &UI::setImageUv);
    cls.addFunc("setImageNinePatch", &UI::setImageNinePatch);
    cls.addFunc("setImageNinePatchFile", &UI::setImageNinePatchFile);
    cls.addFunc("setImageCornerRadius", &UI::setImageCornerRadius);
    cls.addFunc("setImageTextureId", &UI::setImageTextureId);
    cls.addFunc("registerTexture", &UI::registerTexture);
    cls.addFunc("unregisterTexture", &UI::unregisterTexture);
    cls.addFunc("getValue", &UI::getValue);
    cls.addFunc("getValueText", &UI::getValueText);
    cls.addFunc("getColorR", &UI::getColorR);
    cls.addFunc("getColorG", &UI::getColorG);
    cls.addFunc("getColorB", &UI::getColorB);
    cls.addFunc("getColorA", &UI::getColorA);
    cls.addFunc("getChecked", &UI::getChecked);
    cls.addFunc("requestFocus", &UI::requestFocus);
    cls.addFunc("moveFocus", &UI::moveFocus);
    cls.addFunc("getFocusedId", &UI::getFocusedId);
    cls.addFunc("setHostVisible", &UI::setHostVisible);
    cls.addFunc("setHostLayer", &UI::setHostLayer);
    cls.addFunc("setHostModal", &UI::setHostModal);
    cls.addFunc("setHostOverlay", &UI::setHostOverlay);
    cls.addFunc("setHostInputTransparent", &UI::setHostInputTransparent);
    cls.addFunc("setHostHudCanvas", &UI::setHostHudCanvas);
    cls.addFunc("clearHostHudCanvas", &UI::clearHostHudCanvas);
    cls.addFunc("setHostSafeArea", &UI::setHostSafeArea);
    cls.addFunc("resourceBar", &UI::addResourceBar);
    cls.addFunc("skillSlot", &UI::addSkillSlot);
    cls.addFunc("filledImage", &UI::addFilledImage);
    cls.addFunc("radialFill", &UI::addRadialFill);
    cls.addFunc("setItemFillDirection", &UI::setItemFillDirection);
    cls.addFunc("setItemRadialFill", &UI::setItemRadialFill);
    cls.addFunc("setHostOverlayAlpha", &UI::setHostOverlayAlpha);
    cls.addFunc("setHostMovable", &UI::setHostMovable);
    cls.addFunc("setHostResizable", &UI::setHostResizable);
    cls.addFunc("setHostPos", &UI::setHostPos);
    cls.addFunc("setHostWorldAnchor", &UI::setHostWorldAnchor);
    cls.addFunc("clearHostWorldAnchor", &UI::clearHostWorldAnchor);
    cls.addFunc("setHostWorldEdgePolicy", &UI::setHostWorldEdgePolicy);
    cls.addFunc("setHostWorldDistanceScale", &UI::setHostWorldDistanceScale);
    cls.addFunc("setHostWorldOverlap", &UI::setHostWorldOverlap);
    cls.addFunc("getHostWorldState", &UI::getHostWorldState);
    cls.addFunc("getHostWorldScreenX", &UI::getHostWorldScreenX);
    cls.addFunc("getHostWorldScreenY", &UI::getHostWorldScreenY);
    cls.addFunc("setHostAnchor", &UI::setHostAnchor);
    cls.addFunc("setHostSize", &UI::setHostSize);
    cls.addFunc("setHostPercent", &UI::setHostPercent);
    // Trailing ease/delay (and cancelItemTweens id) are optional in script; C++
    // defaults do not reach Squirrel through member-function pointers.
    addOptionalTweenFunc(cls, "animateHostPos", sqAnimateHostPos, 4, _SC("xfffsf"));
    addOptionalTweenFunc(cls, "animateHostSize", sqAnimateHostSize, 4, _SC("xfffsf"));
    addOptionalTweenFunc(cls, "animateHostOverlayAlpha", sqAnimateHostOverlayAlpha, 3, _SC("xffsf"));
    addOptionalTweenFunc(cls, "animateItemValue", sqAnimateItemValue, 4, _SC("xsffsf"));
    addOptionalTweenFunc(cls, "animateItemOpacity", sqAnimateItemOpacity, 4, _SC("xsffsf"));
    addOptionalTweenFunc(cls, "animateItemPos", sqAnimateItemPos, 5, _SC("xsfffsf"));
    cls.addFunc("cancelHostTweens", &UI::cancelHostTweens);
    addOptionalTweenFunc(cls, "cancelItemTweens", sqCancelItemTweens, 1, _SC("xs"));
    cls.addFunc("cancelAllTweens", &UI::cancelAllTweens);
    cls.addFunc("tickTweens", &UI::tickTweens);
    cls.addFunc("getHostTweenCount", &UI::getHostTweenCount);
    cls.addFunc("getItemTweenCount", &UI::getItemTweenCount);
    cls.addFunc("consumeClick", &UI::consumeClick);
    cls.addFunc("consumeChange", &UI::consumeChange);
    cls.addFunc("dragDropSupport", &UI::dragDropSupport);
    cls.addFunc("consumeDrop", &UI::consumeDrop);
    cls.addFunc("getDropType", &UI::getDropType);
    cls.addFunc("getDropText", &UI::getDropText);
    cls.addFunc("getDropSource", &UI::getDropSource);
    cls.addFunc("getDropOrigin", &UI::getDropOrigin);
    cls.addFunc("onClick", &UI::onClick);
    cls.addFunc("onChange", &UI::onChange);
    cls.addFunc("componentOnClick", &UI::componentOnClick);
    cls.addFunc("componentOnChange", &UI::componentOnChange);
    cls.addFunc("componentClearHandlers", &UI::componentClearHandlers);

    cls.addFunc("setThemeDark", &UI::setThemeDark);
    cls.addFunc("setThemeLight", &UI::setThemeLight);
    cls.addFunc("setTheme", &UI::setTheme);
    cls.addFunc("defineStyleClass", &UI::defineStyleClass);
    cls.addFunc("setStyleClassColor", &UI::setStyleClassColor);
    cls.addFunc("setStyleClassMetric", &UI::setStyleClassMetric);
    cls.addFunc("clearStyleClasses", &UI::clearStyleClasses);
    cls.addFunc("getTheme", &UI::getTheme);
    cls.addFunc("setNavKeyboard", &UI::setNavKeyboard);
    cls.addFunc("setNavGamepad", &UI::setNavGamepad);
    cls.addFunc("setScale", &UI::setScale);
    cls.addFunc("getScale", &UI::getScale);
    cls.addFunc("getStats", &UI::getStats);
    cls.addFunc("getLayoutDiagnostics", &UI::getLayoutDiagnostics);
    cls.addFunc("getAccessibilitySnapshot", &UI::getAccessibilitySnapshot);
    cls.addFunc("saveTreeJson", &UI::saveTreeJson);
    cls.addFunc("loadTreeJson", &UI::loadTreeJson);
    cls.addFunc("viewportCanvas", &UI::viewportCanvas);
    cls.addFunc("viewportHovered", &UI::viewportHovered);
    cls.addFunc("viewportActive", &UI::viewportActive);
    cls.addFunc("viewportMouseX", &UI::viewportMouseX);
    cls.addFunc("viewportMouseY", &UI::viewportMouseY);
    cls.addFunc("viewportDragDX", &UI::viewportDragDX);
    cls.addFunc("viewportDragDY", &UI::viewportDragDY);
    cls.addFunc("viewportWheel", &UI::viewportWheel);

    cls.addFunc("mountSimple", &UI::mountSimple);

    cls.addFunc("inspect", &UI::inspectOpen);
    cls.addFunc("inspectClose", &UI::inspectClose);
    cls.addFunc("inspectRefresh", &UI::inspectRefresh);
    cls.addFunc("inspectSelectClass", &UI::inspectSelectClass);
    cls.addFunc("inspectObject", &UI::inspectObject);
    cls.addFunc("inspectSetPickHandler", &UI::inspectSetPickHandler);
    cls.addFunc("inspectPickScene", &UI::inspectPickScene);
    cls.addFunc("inspectAddInstance", &UI::inspectAddInstance);
    cls.addFunc("propertySchema", &UI::propertySchema);

    cls.addFunc("dbOpen", &UI::dbOpen);
    cls.addFunc("dbClose", &UI::dbClose);
    cls.addFunc("dbRefresh", &UI::dbRefresh);
    cls.addFunc("dbSelectClass", &UI::dbSelectClass);
    cls.addFunc("dbRegister", &UI::dbRegister);
    cls.addFunc("dbCreateInstance", &UI::dbCreateInstance);
    const HSQUIRRELVM vm = cls.getHandle();
    cls.addFunc("dbUnregister", [vm](UI* value, uint64_t id) {
        if (!value)
            return eve::script::projectResult(
                vm, eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                      "UI instance must not be null", {}, {}, "ui")));
        return eve::script::projectResult(vm, value->dbUnregister(id));
    });

    cls.addFunc("editorOpen", &UI::editorOpen);
    cls.addFunc("editorClose", &UI::editorClose);
    cls.addFunc("editorSelectPanel", &UI::editorSelectPanel);

    cls.addFunc("sceneOpen", &UI::sceneOpen);
    cls.addFunc("sceneClose", &UI::sceneClose);
    cls.addFunc("sceneSelectNode", &UI::sceneSelectNode);
    cls.addFunc("sceneSetPickHandler", &UI::sceneSetPickHandler);
}

}  // namespace eve::ui
