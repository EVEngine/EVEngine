# Doxygen documentation: `cmake --build <build-dir> --target docs`
# Standalone (no engine configure): `cmake -S docs -B build/docs && cmake --build build/docs --target docs`
# Output: docs/api/html/index.html. For the bilingual site, also build in a
# second directory with -DEVENGINE_DOC_LANGUAGE=English, then run
# python3 docs/link_languages.py to connect matching guides and old bookmarks.

cmake_minimum_required(VERSION 3.21)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(EVEngineDocs NONE)
    set(DOC_SOURCE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")
else()
    set(DOC_SOURCE_ROOT "${CMAKE_SOURCE_DIR}")
endif()

if(NOT DEFINED EVENGINE_MAJOR_VERSION)
    set(EVENGINE_MAJOR_VERSION "0")
    set(EVENGINE_MINOR_VERSION "7")
    set(EVENGINE_PATCH_VERSION "2")
endif()

get_filename_component(DOC_SOURCE_ROOT "${DOC_SOURCE_ROOT}" ABSOLUTE)
file(TO_CMAKE_PATH "${DOC_SOURCE_ROOT}" DOC_SOURCE_ROOT)
file(TO_CMAKE_PATH "${CMAKE_CURRENT_SOURCE_DIR}" DOC_TOP_DIR)

set(CMAKE_PROJECT_VERSION
    "${EVENGINE_MAJOR_VERSION}.${EVENGINE_MINOR_VERSION}.${EVENGINE_PATCH_VERSION}")

set(EVENGINE_DOC_LANGUAGE "Chinese" CACHE STRING
    "Doxygen OUTPUT_LANGUAGE and ENABLED_SECTIONS label (Chinese or English)")
set_property(CACHE EVENGINE_DOC_LANGUAGE PROPERTY STRINGS Chinese English)

set(DOC_LANGUAGE "${EVENGINE_DOC_LANGUAGE}")
set(DOC_VISIBILITY "PUBLIC")
set(DOC_OUTPUT_DIR "${DOC_TOP_DIR}/api" CACHE PATH "Doxygen output directory")
# Two copies of the source listings alone consume over 600 MB on Pages.
option(EVENGINE_DOC_SOURCES "Include source listings in the API reference" ON)
if(EVENGINE_DOC_SOURCES)
    set(DOC_SOURCES YES)
else()
    set(DOC_SOURCES NO)
endif()
set(DOC_EXCLUDE_SYMBOLS "")

# ---------------------------------------------------------------------------
# Generate Doxygen page wrappers.
#
# Doxygen turns a Markdown file into ONE page only when the `\page` command is
# its very first line, and the sidebar tree is built from `\subpage` relations.
# We do not put those commands in the repo's .md files (they would show up on
# GitHub); instead we generate page wrappers in the build directory with the
# metadata prepended. The generated tree mirrors the repository layout, so all
# relative links between the original .md files keep resolving.
# ---------------------------------------------------------------------------
set(_doc_pages_dir "${CMAKE_CURRENT_BINARY_DIR}/pages")
if(DOC_LANGUAGE STREQUAL "English")
    set(DOC_LOCALE en)
    set(DOC_MAINPAGE "${DOC_TOP_DIR}/en/mainpage.dox")
    set(DOC_HTML_DIR html/en)
elseif(DOC_LANGUAGE STREQUAL "Chinese")
    set(DOC_LOCALE zh-CN)
    set(DOC_MAINPAGE "${DOC_TOP_DIR}/dox/mainpage.dox")
    set(DOC_HTML_DIR html)
else()
    message(FATAL_ERROR "EVENGINE_DOC_LANGUAGE must be Chinese or English")
endif()

# Wrappers are generated at configure time; refresh them when a guide is edited.
file(GLOB_RECURSE _doc_guide_sources CONFIGURE_DEPENDS
    "${DOC_TOP_DIR}/usr/*.md" "${DOC_TOP_DIR}/en/*.md")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    ${_doc_guide_sources} "${DOC_TOP_DIR}/dev/API-CONVENTIONS.md")

# Start from a clean tree so stale wrappers from previous configure runs
# (e.g. an older page set) never leak into the generated documentation.
file(REMOVE_RECURSE "${_doc_pages_dir}")
file(MAKE_DIRECTORY
    "${_doc_pages_dir}/docs/usr/modules"
    "${_doc_pages_dir}/docs/dev")

# Source files and examples are referenced from Markdown but are not published
# as raw files alongside the generated HTML.
function(_doc_link_repository_files variable)
    set(_doc_content "${${variable}}")
    string(REGEX REPLACE "]\\((\\.\\./)+(src|examples|test|tools|scripts|cmake)/"
        "](https://github.com/EVEngine/EVEngine/blob/dev/\\2/"
        _doc_content "${_doc_content}")
    set(${variable} "${_doc_content}" PARENT_SCOPE)
endfunction()

if(DOC_LANGUAGE STREQUAL "Chinese")
# User guide root: EVEngine 用户指南 -> language tutorial / module handbook /
# trimming / conventions.
file(READ "${DOC_TOP_DIR}/usr/README.md" _doc_usr_readme ENCODING UTF-8)
file(WRITE "${_doc_pages_dir}/docs/usr/README.md"
    "\\page usr_guide EVEngine 用户指南\n\n"
    "\\subpage usr_game_development\n\n"
    "\\subpage usr_evescript\n\n"
    "\\subpage usr_modules\n\n"
    "\\subpage usr_save\n\n"
    "\\subpage usr_trimming\n\n"
    "\\subpage usr_conventions\n\n"
    "${_doc_usr_readme}")

file(READ "${DOC_TOP_DIR}/usr/GAME_DEVELOPMENT.md" _doc_game_development ENCODING UTF-8)
_doc_link_repository_files(_doc_game_development)
file(WRITE "${_doc_pages_dir}/docs/usr/GAME_DEVELOPMENT.md"
    "\\page usr_game_development 完整游戏开发教程\n\n${_doc_game_development}")

# EveScript language and migration tutorial.
file(READ "${DOC_TOP_DIR}/usr/EVESCRIPT.md" _doc_evescript ENCODING UTF-8)
file(WRITE "${_doc_pages_dir}/docs/usr/EVESCRIPT.md"
    "\\page usr_evescript EveScript 完整教程\n\n${_doc_evescript}")

file(READ "${DOC_TOP_DIR}/usr/SAVE.md" _doc_save ENCODING UTF-8)
file(WRITE "${_doc_pages_dir}/docs/usr/SAVE.md"
    "\\page usr_save 跨模块存档用法\n\n${_doc_save}")

# Module handbook: groups the five category pages (defined in docs/dox/).
file(READ "${DOC_TOP_DIR}/usr/MODULES.md" _doc_modules ENCODING UTF-8)
file(WRITE "${_doc_pages_dir}/docs/usr/MODULES.md"
    "\\page usr_modules 模块使用手册\n\n"
    "\\subpage usr_env\n\n"
    "\\subpage usr_assets\n\n"
    "\\subpage usr_gameplay\n\n"
    "\\subpage usr_scene\n\n"
    "\\subpage usr_advanced\n\n"
    "${_doc_modules}")

# Trimming guide and API conventions.
file(READ "${DOC_TOP_DIR}/usr/TRIMMING.md" _doc_trimming ENCODING UTF-8)
file(WRITE "${_doc_pages_dir}/docs/usr/TRIMMING.md"
    "\\page usr_trimming 按需裁剪模块\n\n${_doc_trimming}")
file(READ "${DOC_SOURCE_ROOT}/docs/dev/API-CONVENTIONS.md" _doc_conventions
    ENCODING UTF-8)
file(WRITE "${_doc_pages_dir}/docs/dev/API-CONVENTIONS.md"
    "\\page usr_conventions API 使用约定\n\n${_doc_conventions}")

# One module page per docs/usr/modules/<name>.md, format: name|page-id|title.
set(_doc_module_pages
    "animation.md|mod_animation|动画模块"
    "audio.md|mod_audio|音频播放模块"
    "building.md|mod_building|建筑放置模块"
    "cardgame.md|mod_cardgame|卡牌游戏工具模块"
    "climbing.md|mod_climbing|攀爬与跑酷模块"
    "data.md|mod_data|数据模块"
    "daynight.md|mod_daynight|昼夜循环模块"
    "demo.md|mod_demo|内置演示模块"
    "editor.md|mod_editor|编辑器构件模块"
    "entity.md|mod_entity|脚本 ECS模块"
    "event.md|mod_event|事件模块"
    "filesystem.md|mod_filesystem|文件系统与热重载模块"
    "font.md|mod_font|字体模块"
    "gpgpu.md|mod_gpgpu|GPU 计算模块"
    "graphics.md|mod_graphics|图形渲染模块"
    "i18n.md|mod_i18n|本地化模块"
    "ik.md|mod_ik|逆运动学模块"
    "image.md|mod_image|图像模块"
    "inventory.md|mod_inventory|背包 / 物品栏模块"
    "joystick.md|mod_joystick|手柄模块"
    "keyboard.md|mod_keyboard|键盘模块"
    "map.md|mod_map|Tilemap模块"
    "math.md|mod_math|数学模块"
    "model3d.md|mod_model3d|3D 模型模块"
    "mouse.md|mod_mouse|鼠标模块"
    "network.md|mod_network|网络模块"
    "particles.md|mod_particles|粒子模块"
    "pixelworld.md|mod_pixelworld|像素物质世界模块"
    "pixelworld_replay.md|mod_pixelworld_replay|PixelWorld 确定性重放模块"
    "pixelworld_streaming.md|mod_pixelworld_streaming|PixelWorld 兴趣区 Streaming 模块"
    "pixelworld_editor.md|mod_pixelworld_editor|PixelWorld Catalog 编辑器模块"
    "physics.md|mod_physics|物理模块（Box2D + Box3D + 布料 + 流体）"
    "plugins.md|mod_plugins|原生插件模块"
    "procgen.md|mod_procgen|程序化生成模块"
    "rpg.md|mod_rpg|RPG 系统模块"
    "rx.md|mod_rx|响应式编程模块"
    "scene.md|mod_scene|声明式场景树模块"
    "sound.md|mod_sound|声音数据模块"
    "spatial.md|mod_spatial|空间索引模块"
    "spritestack.md|mod_spritestack|Sprite-Stacking 伪 3D"
    "os.md|mod_os|OS 模块"
    "tensor.md|mod_tensor|张量模块"
    "thread.md|mod_thread|线程与异步模块"
    "timer.md|mod_timer|计时器模块"
    "touch.md|mod_touch|触摸模块"
    "ui.md|mod_ui|声明式 UI模块"
    "voxel.md|mod_voxel|体素（Voxel）"
    "weather.md|mod_weather|天气模块"
    "window.md|mod_window|窗口模块")
# Keep established page IDs and titles. Discover additional chapters and topics
# from the guide tree so new Markdown pages reach the published site.
set(_doc_registered_modules "")
foreach(_doc_spec IN LISTS _doc_module_pages)
    string(REGEX REPLACE "\\|.*$" "" _doc_name "${_doc_spec}")
    list(APPEND _doc_registered_modules "${_doc_name}")
endforeach()
file(GLOB_RECURSE _doc_module_sources
    RELATIVE "${DOC_TOP_DIR}/usr/modules" "${DOC_TOP_DIR}/usr/modules/*.md")
foreach(_doc_name IN LISTS _doc_module_sources)
    if(_doc_name IN_LIST _doc_registered_modules)
        continue()
    endif()
    string(REGEX REPLACE "\\.md$" "" _doc_slug "${_doc_name}")
    string(REGEX REPLACE "[^A-Za-z0-9_]" "_" _doc_slug "${_doc_slug}")
    file(STRINGS "${DOC_TOP_DIR}/usr/modules/${_doc_name}" _doc_title
        ENCODING UTF-8 REGEX "^# " LIMIT_COUNT 1)
    if(_doc_title)
        string(REGEX REPLACE "^# " "" _doc_title "${_doc_title}")
    else()
        set(_doc_title "${_doc_name}")
    endif()
    string(REPLACE ";" "\\;" _doc_title "${_doc_title}")
    list(APPEND _doc_module_pages "${_doc_name}|mod_${_doc_slug}|${_doc_title}")
endforeach()

foreach(_doc_spec IN LISTS _doc_module_pages)
    string(REPLACE "|" ";" _doc_parts "${_doc_spec}")
    list(GET _doc_parts 0 _doc_name)
    list(GET _doc_parts 1 _doc_id)
    list(GET _doc_parts 2 _doc_title)
    file(READ "${DOC_TOP_DIR}/usr/modules/${_doc_name}" _doc_content
        ENCODING UTF-8)
    _doc_link_repository_files(_doc_content)
    get_filename_component(_doc_relative_dir "${_doc_name}" DIRECTORY)
    file(MAKE_DIRECTORY "${_doc_pages_dir}/docs/usr/modules/${_doc_relative_dir}")
    file(WRITE "${_doc_pages_dir}/docs/usr/modules/${_doc_name}"
        "\\page ${_doc_id} ${_doc_title}\n\n${_doc_content}")
endforeach()

else()
# English guides have their own page tree and search index.
# Only actual translations are included; untranslated guides link to the source
# repository and are explicitly marked Chinese by the English handbook.
set(_doc_english_pages
    "usr/README.md|usr_guide_en|EVEngine User Guide"
    "usr/EXAMPLES.md|usr_examples_en|Choose an Example"
    "usr/AI-MCP.md|usr_ai_en|AI and MCP"
    "usr/FAQ.md|usr_faq_en|User FAQ"
    "usr/EVESCRIPT.md|usr_evescript_en|EveScript Tutorial"
    "usr/MODULES.md|usr_modules_en|Module Handbook"
    "usr/SAVE.md|usr_save_en|Saving Games"
    "usr/TRIMMING.md|usr_trimming_en|Module Trimming"
    "usr/API-CONVENTIONS.md|usr_conventions_en|API Conventions"
    "usr/modules/asset-structured-models.md|mod_asset_structured_models_en|SCAD and LDraw"
    "usr/modules/roster.md|mod_roster_en|Roster"
    "usr/modules/window.md|mod_window_en|Window"
    "usr/modules/keyboard.md|mod_keyboard_en|Keyboard"
    "usr/modules/mouse.md|mod_mouse_en|Mouse"
    "usr/modules/animation.md|mod_animation_en|Animation"
    "usr/modules/physics.md|mod_physics_en|Physics"
    "usr/modules/filesystem.md|mod_filesystem_en|Files and Hot Reload"
    "usr/modules/entity.md|mod_entity_en|Script ECS"
    "usr/modules/graphics.md|mod_graphics_en|Graphics: Getting Started"
    "usr/modules/ui.md|mod_ui_en|UI: Getting Started"
    "dev/README.md|dev_guide_en|Engine Developer Guide"
    "dev/BUILDING.md|dev_building_en|Building from Source"
    "dev/TESTING.md|dev_testing_en|Testing Engine Changes"
    "dev/DEBUGGING.md|dev_debugging_en|Debugging Engine Changes"
    "dev/DEPENDENCIES.md|dev_dependencies_en|Engine Dependencies"
    "dev/MODULE-DEVELOPMENT.md|dev_modules_en|Module Development"
    "dev/SCRIPT-BINDINGS.md|dev_bindings_en|Squirrel Binding Style"
    "dev/RESULT-CONTRACTS.md|dev_results_en|Result Contracts"
    "dev/RELEASING.md|dev_releasing_en|Release Process")
set(_doc_english_subpages "")
set(_doc_module_subpages "")
set(_doc_developer_subpages "")
foreach(_doc_spec IN LISTS _doc_english_pages)
    string(REPLACE "|" ";" _doc_parts "${_doc_spec}")
    list(GET _doc_parts 0 _doc_name)
    list(GET _doc_parts 1 _doc_id)
    list(GET _doc_parts 2 _doc_title)
    file(READ "${DOC_TOP_DIR}/en/${_doc_name}" _doc_content ENCODING UTF-8)
    get_filename_component(_doc_relative_dir "${_doc_name}" DIRECTORY)
    # Resolve translated-page links by stable IDs. Doxygen otherwise mistakes
    # README.md for the repository root when several directories use that name.
    foreach(_doc_target_spec IN LISTS _doc_english_pages)
        string(REPLACE "|" ";" _doc_target_parts "${_doc_target_spec}")
        list(GET _doc_target_parts 0 _doc_target_name)
        list(GET _doc_target_parts 1 _doc_target_id)
        file(RELATIVE_PATH _doc_target_rel
            "${DOC_TOP_DIR}/en/${_doc_relative_dir}"
            "${DOC_TOP_DIR}/en/${_doc_target_name}")
        string(REPLACE "](${_doc_target_rel})" "](@ref ${_doc_target_id})"
            _doc_content "${_doc_content}")
    endforeach()
    # Files outside the translated tree can be absent from Doxygen's curated
    # inputs. Make their source links work online without importing design drafts.
    foreach(_doc_prefix IN ITEMS "../../../../" "../../../" "../../")
        foreach(_doc_area IN ITEMS usr dev images)
            string(REPLACE "](${_doc_prefix}${_doc_area}/"
                "](https://github.com/EVEngine/EVEngine/blob/dev/docs/${_doc_area}/"
                _doc_content "${_doc_content}")
        endforeach()
        foreach(_doc_area IN ITEMS src examples cmake tools)
            string(REPLACE "](${_doc_prefix}${_doc_area}/"
                "](https://github.com/EVEngine/EVEngine/blob/dev/${_doc_area}/"
                _doc_content "${_doc_content}")
        endforeach()
        string(REPLACE "](${_doc_prefix}AGENTS.md"
            "](https://github.com/EVEngine/EVEngine/blob/dev/AGENTS.md"
            _doc_content "${_doc_content}")
        string(REPLACE "](${_doc_prefix}Readme"
            "](https://github.com/EVEngine/EVEngine/blob/dev/Readme"
            _doc_content "${_doc_content}")
    endforeach()
    file(MAKE_DIRECTORY "${_doc_pages_dir}/docs/en/${_doc_relative_dir}")
    file(WRITE "${_doc_pages_dir}/docs/en/${_doc_name}"
        "\\page ${_doc_id} ${_doc_title}\n\n${_doc_content}")
    if(_doc_name MATCHES "^dev/" AND NOT _doc_id STREQUAL "dev_guide_en")
        string(APPEND _doc_developer_subpages "\\subpage ${_doc_id}\n\n")
    elseif(_doc_name MATCHES "^usr/modules/")
        string(APPEND _doc_module_subpages "\\subpage ${_doc_id}\n\n")
    elseif(_doc_name MATCHES "^usr/" AND NOT _doc_id STREQUAL "usr_guide_en")
        string(APPEND _doc_english_subpages "\\subpage ${_doc_id}\n\n")
    endif()
endforeach()
file(APPEND "${_doc_pages_dir}/docs/en/usr/README.md"
    "\n\n${_doc_english_subpages}")

file(APPEND "${_doc_pages_dir}/docs/en/dev/README.md"
    "\n\n${_doc_developer_subpages}")

# ---------------------------------------------------------------------------
file(APPEND "${_doc_pages_dir}/docs/en/usr/MODULES.md"
    "\n\n${_doc_module_subpages}")
endif()

# Doxygen's implicit Markdown references can resolve to file-reference pages
# instead of the explicit page ID. Use the wrapper ID for published guides.
# Repository links preserve GitHub heading anchors and point to guides that
# do not have a wrapper.
file(GLOB_RECURSE _doc_wrappers "${_doc_pages_dir}/docs/*.md")
foreach(_doc_wrapper IN LISTS _doc_wrappers)
    file(READ "${_doc_wrapper}" _doc_content ENCODING UTF-8)
    # Avoid repeating the Doxygen page title in the Markdown body.
    if(_doc_content MATCHES "^\\\\page [A-Za-z0-9_]+ ([^\n]+)\n")
        string(REPLACE "\n# ${CMAKE_MATCH_1}\n" "\n" _doc_content "${_doc_content}")
    endif()
    # The site header provides the language switch. Keep repository-only
    # translation links out of the generated guide introductions.
    string(REGEX REPLACE "\n\\[(English|中文|中文完整手册)\\]\\([^)]*\\)( · )?" "\n"
        _doc_content "${_doc_content}")
    string(REGEX REPLACE " · \\[English\\]\\([^)]*\\)" ""
        _doc_content "${_doc_content}")
    get_filename_component(_doc_wrapper_dir "${_doc_wrapper}" DIRECTORY)
    file(RELATIVE_PATH _doc_source_dir "${_doc_pages_dir}" "${_doc_wrapper_dir}")
    string(REGEX MATCHALL "\\([^ ()\n]+\\.md(#[^ ()\n]*)?\\)" _doc_links "${_doc_content}")
    list(REMOVE_DUPLICATES _doc_links)
    foreach(_doc_link IN LISTS _doc_links)
        string(REGEX REPLACE "^\\(([^#)]+)(#[^)]*)?\\)$" "\\1" _doc_target "${_doc_link}")
        if(IS_ABSOLUTE "${_doc_target}" OR _doc_target MATCHES "^[A-Za-z][A-Za-z0-9+.-]*:")
            continue()
        endif()
        get_filename_component(_doc_target_path
            "${DOC_SOURCE_ROOT}/${_doc_source_dir}/${_doc_target}" ABSOLUTE)
        if(NOT EXISTS "${_doc_target_path}")
            continue()
        endif()
        file(RELATIVE_PATH _doc_repo_path "${DOC_SOURCE_ROOT}" "${_doc_target_path}")
        if(_doc_repo_path MATCHES "^\\.\\./")
            continue()
        endif()
        set(_doc_target_wrapper "${_doc_pages_dir}/${_doc_repo_path}")
        if(EXISTS "${_doc_target_wrapper}" AND NOT _doc_link MATCHES "#")
            file(STRINGS "${_doc_target_wrapper}" _doc_target_header LIMIT_COUNT 1)
            if(_doc_target_header MATCHES "^\\\\page ([A-Za-z0-9_]+) ")
                string(REPLACE "]${_doc_link}" "](@ref ${CMAKE_MATCH_1})"
                    _doc_content "${_doc_content}")
                continue()
            endif()
        endif()
        string(REGEX MATCH "#[^)]*" _doc_fragment "${_doc_link}")
        string(REPLACE "]${_doc_link}"
            "](https://github.com/EVEngine/EVEngine/blob/dev/${_doc_repo_path}${_doc_fragment})"
            _doc_content "${_doc_content}")
    endforeach()
    file(WRITE "${_doc_wrapper}" "${_doc_content}")
endforeach()

# Static sidebar navigation (plain HTML, no JavaScript).
#
# The doxygen treeview is rendered by JavaScript, which can be unavailable in
# embedded browsers; the static sidebar below is baked into every page header
# so "home / user guide / module handbook" is always visible and clickable.
# ---------------------------------------------------------------------------
if(DOC_LANGUAGE STREQUAL "Chinese")
set(_doc_sidebar_groups
    "usr_env|运行环境与输入|mod_window,mod_event,mod_rx,mod_timer,mod_os,mod_keyboard,mod_mouse,mod_touch,mod_joystick"
    "usr_assets|资源与 I/O|mod_filesystem,mod_data,mod_image,mod_font,mod_i18n,mod_sound,mod_audio,mod_model3d,mod_network"
    "usr_gameplay|游戏玩法|mod_entity,mod_physics,mod_map,mod_particles,mod_animation,mod_climbing,mod_rpg,mod_inventory,mod_cardgame,mod_building,mod_procgen"
    "usr_scene|表现与场景|mod_graphics,mod_voxel,mod_spritestack,mod_daynight,mod_weather,mod_ui,mod_scene"
    "usr_advanced|高级能力|mod_math,mod_spatial,mod_editor,mod_ik,mod_gpgpu,mod_tensor,mod_thread,mod_plugins,mod_demo")

set(_doc_module_titles "")
foreach(_doc_spec IN LISTS _doc_module_pages)
    string(REPLACE "|" ";" _doc_parts "${_doc_spec}")
    list(GET _doc_parts 1 _doc_id)
    list(GET _doc_parts 2 _doc_title)
    list(APPEND _doc_module_titles "${_doc_id}=${_doc_title}")
endforeach()

set(_doc_sidebar_html
    "<a href=\"index.html\">首页</a>"
    "<a href=\"usr_guide.html\">用户指南</a>"
    "<a href=\"usr_evescript.html\">EveScript 完整教程</a>"
    "<a href=\"usr_game_development.html\">完整游戏开发教程</a>"
    "<details open><summary>模块使用手册</summary>")
foreach(_doc_group IN LISTS _doc_sidebar_groups)
    string(REPLACE "|" ";" _doc_gparts "${_doc_group}")
    list(GET _doc_gparts 0 _doc_cat_id)
    list(GET _doc_gparts 1 _doc_cat_title)
    list(GET _doc_gparts 2 _doc_cat_mods)
    string(REPLACE "," ";" _doc_cat_mod_list "${_doc_cat_mods}")
    list(APPEND _doc_sidebar_html
        "<details><summary><a href=\"${_doc_cat_id}.html\">${_doc_cat_title}</a></summary>")
    foreach(_doc_mid IN LISTS _doc_cat_mod_list)
        set(_doc_mtitle "${_doc_mid}")
        foreach(_doc_pair IN LISTS _doc_module_titles)
            if(_doc_pair MATCHES "^${_doc_mid}=(.*)$")
                set(_doc_mtitle "${CMAKE_MATCH_1}")
            endif()
        endforeach()
        list(APPEND _doc_sidebar_html "<a href=\"${_doc_mid}.html\">${_doc_mtitle}</a>")
    endforeach()
    list(APPEND _doc_sidebar_html "</details>")
endforeach()
list(APPEND _doc_sidebar_html
    "</details>"
    "<a href=\"usr_save.html\">跨模块存档</a>"
    "<a href=\"usr_trimming.html\">按需裁剪模块</a>"
    "<a href=\"usr_conventions.html\">API 使用约定</a>"
    "<div class=\"ev-nav-section\">C++ API 参考</div>"
    "<a href=\"namespaces.html\">命名空间</a>"
    "<a href=\"concepts.html\">概念</a>"
    "<a href=\"annotated.html\">类</a>"
    "<a href=\"files.html\">文件</a>"
    "<a href=\"pages.html\">全部页面</a>")
set(DOC_SWITCH_URL "en/index.html")
set(DOC_SWITCH_LANG en)
set(DOC_SWITCH_LABEL English)
set(DOC_SITE_URL "https://evengine.github.io/EVEngine/")
set(DOC_FOOTER_TEXT "EVEngine 文档 · 由 Doxygen $doxygenversion 生成")
set(_doc_inputs "${DOC_TOP_DIR}/dox")
else()
set(_doc_sidebar_html "<a href=\"index.html\">Home</a>")
foreach(_doc_spec IN LISTS _doc_english_pages)
    string(REPLACE "|" ";" _doc_parts "${_doc_spec}")
    list(GET _doc_parts 1 _doc_id)
    list(GET _doc_parts 2 _doc_title)
    list(GET _doc_parts 0 _doc_name)
    if(_doc_id STREQUAL "usr_guide_en")
        list(APPEND _doc_sidebar_html "<div class=\"ev-nav-section\">Game development</div>")
    elseif(_doc_name MATCHES "^usr/modules/" AND NOT _doc_modules_open)
        set(_doc_modules_open TRUE)
        list(APPEND _doc_sidebar_html "<details><summary>Module guides</summary>")
    elseif(_doc_id STREQUAL "dev_guide_en")
        list(APPEND _doc_sidebar_html "</details><div class=\"ev-nav-section\">Engine development</div>")
    endif()
    list(APPEND _doc_sidebar_html "<a href=\"${_doc_id}.html\">${_doc_title}</a>")
endforeach()
list(APPEND _doc_sidebar_html
    "<div class=\"ev-nav-section\">C++ reference</div>"
    "<a href=\"namespaces.html\">Namespaces</a>"
    "<a href=\"concepts.html\">Concepts</a>"
    "<a href=\"annotated.html\">Classes</a>"
    "<a href=\"files.html\">Files</a>"
    "<a href=\"pages.html\">All pages</a>")
set(DOC_SWITCH_URL "../index.html")
set(DOC_SWITCH_LANG zh-CN)
set(DOC_SWITCH_LABEL 中文)
set(DOC_SITE_URL "https://evengine.github.io/EVEngine/en/")
set(DOC_FOOTER_TEXT "EVEngine Documentation · Generated by Doxygen $doxygenversion")
set(_doc_inputs "${DOC_MAINPAGE}")
endif()
string(JOIN "\n" _doc_sidebar_nav ${_doc_sidebar_html})

set(DOC_HEADER "${CMAKE_CURRENT_BINARY_DIR}/header.html")
set(DOC_FOOTER "${CMAKE_CURRENT_BINARY_DIR}/footer.html")
configure_file(theme/header.template.html "${DOC_HEADER}" @ONLY)
configure_file(theme/footer.html "${DOC_FOOTER}" @ONLY)

list(APPEND _doc_inputs "${DOC_SOURCE_ROOT}/src" "${_doc_pages_dir}")
string(REPLACE ";" " " DOC_INPUT "${_doc_inputs}")

set(DOC_PROJECT_LOGO "")
if(EXISTS "${DOC_TOP_DIR}/images/evengine.png")
    set(DOC_PROJECT_LOGO "${DOC_TOP_DIR}/images/evengine.png")
endif()

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/Doxyfile.in"
    "${CMAKE_CURRENT_BINARY_DIR}/Doxyfile"
    @ONLY)

find_package(Doxygen QUIET)
if(NOT DOXYGEN_FOUND)
    add_custom_target(docs
        COMMAND ${CMAKE_COMMAND} -E echo
            "doxygen not found; install it (apt install doxygen / brew install doxygen / choco install doxygen) to generate API docs"
        VERBATIM)
    return()
endif()

add_custom_target(docs
    COMMAND ${CMAKE_COMMAND} -E make_directory "${DOC_OUTPUT_DIR}/${DOC_HTML_DIR}"
    COMMAND ${DOXYGEN_EXECUTABLE} "${CMAKE_CURRENT_BINARY_DIR}/Doxyfile"
    WORKING_DIRECTORY "${DOC_SOURCE_ROOT}"
    COMMENT "Generating ${DOC_LANGUAGE} Doxygen documentation (${DOC_HTML_DIR})"
    VERBATIM)
