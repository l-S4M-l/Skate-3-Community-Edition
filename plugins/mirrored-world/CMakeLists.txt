# ==== mirrored world ==== MirroredWorld.sce (docs/MODDING.md "Mirrored World"): the switch of the mirrored world, whose code is the
# game's (tools/deck_viewer/mirror_world.hpp). Built, signed and copied beside the exe (plugins\mirrored-world) as plugins/bhop, whose
# CMakeLists.txt says why each part is there.
add_library(skate3_mirrored_world_plugin SHARED src/mirrored_world_plugin.cpp)
target_include_directories(skate3_mirrored_world_plugin PRIVATE "${CMAKE_SOURCE_DIR}/modding/include")
target_compile_features(skate3_mirrored_world_plugin PRIVATE cxx_std_20)
set_target_properties(skate3_mirrored_world_plugin PROPERTIES OUTPUT_NAME plugin PREFIX "" MSVC_RUNTIME_LIBRARY "MultiThreaded")
if(MSVC)
  target_compile_options(skate3_mirrored_world_plugin PRIVATE /W4 /WX /permissive- /Brepro)
  target_link_options(skate3_mirrored_world_plugin PRIVATE /Brepro /DEBUG:NONE)
endif()

set(_mirror_pack "${CMAKE_BINARY_DIR}/mirrored_world_pack")
set(_mirror_files "${CMAKE_CURRENT_SOURCE_DIR}/pack/info.json" "${CMAKE_CURRENT_SOURCE_DIR}/pack/thumb.png")
get_property(_mirror_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(_mirror_multi_config)
  set(_mirror_exe_dir "${CMAKE_BINARY_DIR}/tools/deck_viewer/$<CONFIG>")
else()
  set(_mirror_exe_dir "${CMAKE_BINARY_DIR}/tools/deck_viewer")
endif()
set(_mirror_sign "")
if(SKATE3_PYTHON)
  set(_mirror_sign COMMAND "${SKATE3_PYTHON}" "${CMAKE_SOURCE_DIR}/tools/sign_plugin.py" "${_mirror_pack}/mod/plugin.dll" --if-key)
endif()
file(MAKE_DIRECTORY "${_mirror_pack}")
add_custom_command(
  OUTPUT "${CMAKE_BINARY_DIR}/MirroredWorld.sce"
  COMMAND "${CMAKE_COMMAND}" -E make_directory "${_mirror_pack}/mod"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${_mirror_files} "${_mirror_pack}"
  COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE:skate3_mirrored_world_plugin>" "${_mirror_pack}/mod/plugin.dll"
  COMMAND "${CMAKE_COMMAND}" -E rm -f "${_mirror_pack}/mod/plugin.dll.sig"
  ${_mirror_sign}
  COMMAND "${CMAKE_COMMAND}" -E rm -f "${CMAKE_BINARY_DIR}/MirroredWorld.sce"
  COMMAND "${CMAKE_COMMAND}" -E tar cf "${CMAKE_BINARY_DIR}/MirroredWorld.sce" --format=zip info.json thumb.png mod
  COMMAND "${CMAKE_COMMAND}" -E rm -rf "${_mirror_exe_dir}/plugins/mirrored-world"
  COMMAND "${CMAKE_COMMAND}" -E copy_directory "${_mirror_pack}" "${_mirror_exe_dir}/plugins/mirrored-world"
  WORKING_DIRECTORY "${_mirror_pack}"
  DEPENDS skate3_mirrored_world_plugin ${_mirror_files} "${CMAKE_SOURCE_DIR}/tools/sign_plugin.py"
  COMMENT "Mirrored World -> MirroredWorld.sce"
  VERBATIM)
add_custom_target(skate3_mirrored_world_pack ALL DEPENDS "${CMAKE_BINARY_DIR}/MirroredWorld.sce")
