# Literal profile declarations shared by the CMake resolver and its source audit.
# Module identities and dependencies remain owned by module_manifest.cmake.
set(EVE_PROFILES spawn-map-rpg-runtime spawn-map-rts-runtime spawn-rpg-only spawn-content-only spawn-core-only
    full minimal 2d 3d runtime-3d web
    procgen-core-only physics-core-only physics-bake-only physics-bake-script-only
    physics-bake-render asset-core-only crowd-core-only crowd-thread-core-only headless server)

set(EVE_PROFILE_spawn-rpg-only_SEEDS common spawn rpg_spawn)
set(EVE_PROFILE_spawn-rpg-only_CORE_KIND spawn)
set(EVE_PROFILE_spawn-content-only_SEEDS common spawn spawn_definitions)
set(EVE_PROFILE_spawn-content-only_CORE_KIND spawn)
set(EVE_PROFILE_spawn-core-only_SEEDS common spawn)
set(EVE_PROFILE_spawn-core-only_CORE_KIND spawn)

set(EVE_PROFILE_procgen-core-only_SEEDS common)
set(EVE_PROFILE_procgen-core-only_CORE_KIND procgen)
set(EVE_PROFILE_physics-core-only_SEEDS common platform_event)
set(EVE_PROFILE_physics-core-only_CORE_KIND physics)
set(EVE_PROFILE_physics-bake-only_SEEDS common physics_backend)
set(EVE_PROFILE_physics-bake-only_CORE_KIND physics_bake)
set(EVE_PROFILE_physics-bake-script-only_SEEDS common physics_backend)
set(EVE_PROFILE_physics-bake-script-only_CORE_KIND physics_bake)
set(EVE_PROFILE_asset-core-only_SEEDS common data asset)
set(EVE_PROFILE_asset-core-only_CORE_KIND asset)
set(EVE_PROFILE_crowd-core-only_SEEDS common crowd)
set(EVE_PROFILE_crowd-core-only_CORE_KIND crowd)
set(EVE_PROFILE_crowd-thread-core-only_SEEDS common crowd crowd_thread)
set(EVE_PROFILE_crowd-thread-core-only_CORE_KIND crowd_thread)
set(EVE_PROFILE_headless_SEEDS common data platform_event timer pixelworld)
set(EVE_PROFILE_headless_CORE_KIND headless)
set(EVE_PROFILE_server_SEEDS
    common data platform_event timer network authority definitions effects emergence
    game_event orders schema social tags transaction economy attributes
    sensing spatial action settlement tactics pixelworld)
set(EVE_PROFILE_server_CORE_KIND server)
