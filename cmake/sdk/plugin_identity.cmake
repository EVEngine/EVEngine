# Called at SDK install time, after runtime and public headers have been installed.
# Exact binary/header identity deliberately does not promise stable C++ plugin ABI.
get_filename_component(_eve_plugin_prefix "${CMAKE_INSTALL_PREFIX}" ABSOLUTE)
file(GLOB_RECURSE _eve_plugin_inputs LIST_DIRECTORIES FALSE
    "${_eve_plugin_prefix}/include/eve/*"
    "${_eve_plugin_prefix}/bin/eve*"
    "${_eve_plugin_prefix}/bin/*.dll"
    "${_eve_plugin_prefix}/lib/*.dylib"
    "${_eve_plugin_prefix}/lib/*.so*"
    "${_eve_plugin_prefix}/lib/eve.lib"
    "${_eve_plugin_prefix}/lib/eve.dll.a")
list(SORT _eve_plugin_inputs)
set(_eve_plugin_fingerprint "${EVE_PLUGIN_OS};${EVE_PLUGIN_ARCH};${EVE_PLUGIN_CONFIG};")
foreach(_eve_input IN LISTS _eve_plugin_inputs)
    file(RELATIVE_PATH _eve_relative "${_eve_plugin_prefix}" "${_eve_input}")
    file(SHA256 "${_eve_input}" _eve_hash)
    string(APPEND _eve_plugin_fingerprint "${_eve_relative}:${_eve_hash};")
endforeach()
string(SHA256 _eve_plugin_build "${_eve_plugin_fingerprint}")
file(WRITE "${_eve_plugin_prefix}/share/eve/PLUGIN_SDK.json"
    "{\"schema\":\"eve.plugin.sdk\",\"version\":1,\"build\":\"${_eve_plugin_build}\",\"os\":\"${EVE_PLUGIN_OS}\",\"architecture\":\"${EVE_PLUGIN_ARCH}\",\"configuration\":\"${EVE_PLUGIN_CONFIG}\"}\n")
