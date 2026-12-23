# ==== tournament ==== Tournaments.sce (research/ONLINE.md "Tournaments"): shows a host's Start a Tournament. Built, signed and copied
# beside the exe (plugins\tournaments) as plugins/bhop, whose CMakeLists.txt says why each part is there.
add_library(skate3_tournaments_plugin SHARED src/tournaments_plugin.cpp)
target_include_directories(skate3_tournaments_plugin PRIVATE "${CMAKE_SOURCE_DIR}/modding/include")
target_compile_features(skate3_tournaments_plugin PRIVATE cxx_std_20)
set_target_properties(skate3_tournaments_plugin PROPERTIES OUTPUT_NAME plugin PREFIX "" MSVC_RUNTIME_LIBRARY "MultiThreaded")
if(MSVC)
  target_compile_options(skate3_tournaments_plugin PRIVATE /W4 /WX /permissive- /Brepro)
  target_link_options(skate3_tournaments_plugin PRIVATE /Brepro /DEBUG:NONE)
endif()

set(_tour_pack "${CMAKE_BINARY_DIR}/tournaments_pack")
set(_tour_files "${CMAKE_CURRENT_SOURCE_DIR}/pack/info.json" "${CMAKE_CURRENT_SOURCE_DIR}/pack/thumb.png")
get_property(_tour_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(_tour_multi_config)
  set(_tour_exe_dir "${CMAKE_BINARY_DIR}/tools/deck_viewer/$<CONFIG>")
else()
  set(_tour_exe_dir "${CMAKE_BINARY_DIR}/tools/deck_viewer")
endif()
set(_tour_sign "")
if(SKATE3_PYTHON)
  set(_tour_sign COMMAND "${SKATE3_PYTHON}" "${CMAKE_SOURCE_DIR}/tools/sign_plugin.py" "${_tour_pack}/mod/plugin.dll" --if-key)
endif()
file(MAKE_DIRECTORY "${_tour_pack}")
add_custom_command(
  OUTPUT "${CMAKE_BINARY_DIR}/Tournaments.sce"
  COMMAND "${CMAKE_COMMAND}" -E make_directory "${_tour_pack}/mod"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${_tour_files} "${_tour_pack}"
  COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE:skate3_tournaments_plugin>" "${_tour_pack}/mod/plugin.dll"
  COMMAND "${CMAKE_COMMAND}" -E rm -f "${_tour_pack}/mod/plugin.dll.sig"
  ${_tour_sign}
  COMMAND "${CMAKE_COMMAND}" -E rm -f "${CMAKE_BINARY_DIR}/Tournaments.sce"
  COMMAND "${CMAKE_COMMAND}" -E tar cf "${CMAKE_BINARY_DIR}/Tournaments.sce" --format=zip info.json thumb.png mod
  COMMAND "${CMAKE_COMMAND}" -E rm -rf "${_tour_exe_dir}/plugins/tournaments"
  COMMAND "${CMAKE_COMMAND}" -E copy_directory "${_tour_pack}" "${_tour_exe_dir}/plugins/tournaments"
  WORKING_DIRECTORY "${_tour_pack}"
  DEPENDS skate3_tournaments_plugin ${_tour_files} "${CMAKE_SOURCE_DIR}/tools/sign_plugin.py"
  COMMENT "Tournaments -> Tournaments.sce"
  VERBATIM)
add_custom_target(skate3_tournaments_pack ALL DEPENDS "${CMAKE_BINARY_DIR}/Tournaments.sce")
