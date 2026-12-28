# ==== chowder ==== Chowder.sce (docs/MODDING.md "Chowder"): the switch of the Chowder look, whose code is the game's
# (renderer/shaders/map.frag s3_chowder). Built, signed and copied beside the exe (plugins\chowder) as plugins/bhop, whose
# CMakeLists.txt says why each part is there.
add_library(skate3_chowder_plugin SHARED src/chowder_plugin.cpp)
target_include_directories(skate3_chowder_plugin PRIVATE "${CMAKE_SOURCE_DIR}/modding/include")
target_compile_features(skate3_chowder_plugin PRIVATE cxx_std_20)
set_target_properties(skate3_chowder_plugin PROPERTIES OUTPUT_NAME plugin PREFIX "" MSVC_RUNTIME_LIBRARY "MultiThreaded")
if(MSVC)
  target_compile_options(skate3_chowder_plugin PRIVATE /W4 /WX /permissive- /Brepro)
  target_link_options(skate3_chowder_plugin PRIVATE /Brepro /DEBUG:NONE)
endif()

set(_chowder_pack "${CMAKE_BINARY_DIR}/chowder_pack")
set(_chowder_files "${CMAKE_CURRENT_SOURCE_DIR}/pack/info.json" "${CMAKE_CURRENT_SOURCE_DIR}/pack/thumb.png")
get_property(_chowder_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(_chowder_multi_config)
  set(_chowder_exe_dir "${CMAKE_BINARY_DIR}/tools/deck_viewer/$<CONFIG>")
else()
  set(_chowder_exe_dir "${CMAKE_BINARY_DIR}/tools/deck_viewer")
endif()
set(_chowder_sign "")
if(SKATE3_PYTHON)
  set(_chowder_sign COMMAND "${SKATE3_PYTHON}" "${CMAKE_SOURCE_DIR}/tools/sign_plugin.py" "${_chowder_pack}/mod/plugin.dll" --if-key)
endif()
file(MAKE_DIRECTORY "${_chowder_pack}")
add_custom_command(
  OUTPUT "${CMAKE_BINARY_DIR}/Chowder.sce"
  COMMAND "${CMAKE_COMMAND}" -E make_directory "${_chowder_pack}/mod"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${_chowder_files} "${_chowder_pack}"
  COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE:skate3_chowder_plugin>" "${_chowder_pack}/mod/plugin.dll"
  COMMAND "${CMAKE_COMMAND}" -E rm -f "${_chowder_pack}/mod/plugin.dll.sig"
  ${_chowder_sign}
  COMMAND "${CMAKE_COMMAND}" -E rm -f "${CMAKE_BINARY_DIR}/Chowder.sce"
  COMMAND "${CMAKE_COMMAND}" -E tar cf "${CMAKE_BINARY_DIR}/Chowder.sce" --format=zip info.json thumb.png mod
  COMMAND "${CMAKE_COMMAND}" -E rm -rf "${_chowder_exe_dir}/plugins/chowder"
  COMMAND "${CMAKE_COMMAND}" -E copy_directory "${_chowder_pack}" "${_chowder_exe_dir}/plugins/chowder"
  WORKING_DIRECTORY "${_chowder_pack}"
  DEPENDS skate3_chowder_plugin ${_chowder_files} "${CMAKE_SOURCE_DIR}/tools/sign_plugin.py"
  COMMENT "Chowder -> Chowder.sce"
  VERBATIM)
add_custom_target(skate3_chowder_pack ALL DEPENDS "${CMAKE_BINARY_DIR}/Chowder.sce")
