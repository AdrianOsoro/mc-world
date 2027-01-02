# Who may include what. Run as a test: cmake -DROOT=... -P layers.cmake
#   engine/base                      only itself: it knows no cells, blocks or cities
#   engine/rigid                     base and itself: bodies for any kind of game. Within it: shapes know only shapes, world knows shapes, and what is
#                                    made with bodies (vehicles, soft, breaking, effects, people) knows those two and itself; people also the water in effects
#   engine/animation                 base and itself: bones and their movements, for any kind of game
#   engine/sound                     base and itself: what is to be heard, for any kind of game. The loudspeakers are in card, with all of SDL
#   engine/minds                     base and itself: what creatures think with, for any kind of game
#   engine/measure                   only itself: any program can be measured with it
#   engine/voxel                     base and itself, and view/material.hpp, which says what a surface is made of, for cells and for all else
#   engine/physics                   base, voxel and itself: it needs no picture and no window
#   engine/ways                      base, voxel, physics and itself
#   engine/change                    base, voxel and itself
#   engine/hands                     base, voxel, physics, change and itself
#   engine/things                    base and itself: a store for things of any kind of game
#   engine/creatures                 base, voxel, physics, things and itself
#   engine/view, platform, draw      other parts of engine/, but never the adapter
#                                    Who draws without cells gets no header of engine/voxel, not even by way of another: `with_cells` below names those that may
#   engine/render                    base, animation, itself, and the headers of view/ without cells: what a picture shows, for any kind of game
#   engine/cells                     base, voxel, render and itself: what a picture shows of worlds made of cells, and who keeps it. render never knows it
#   engine/scene                     base, things, render and itself: things in files, and from there into a picture. Not a part of things, which has to do without render
#   engine/still                     base, render, the headers of view/ without cells, and itself: true pictures on the processor, for any kind of game. No SDL, no card
#   engine/still/cells               the same, and voxel and platform: what draws worlds of cells with it
#   engine/menu                      base, voxel, platform, view, draw and itself: it decides nothing about blocks
#   engine/card                      the parts above and SDL, which nobody else may know. card_renderer.hpp brings no header of engine/voxel along, and its library
#                                    engine_card_core links nothing with cells
#   engine/panel                     card, platform and itself, SDL, and ImGui, which nobody else may know; only tools may have a panel
#   engine/app                       base, sound, voxel, platform, view, draw and itself; run.hpp and run.cpp, which open everything, also card
#   engine/tools/lab                 nothing of the city: the engine's parts and itself
#   engine/tools/convert             base, animation, view and itself, and cgltf and stb_image, which nobody else may know
#   engine/tools/view_model          base, animation, things, render, scene, the headers of view/ without cells, card_renderer.hpp, and the reader of glTF. Nothing with cells
#   engine/adapter, tests, tools     everything
#   src, tests, plugin               nothing of engine/
cmake_minimum_required(VERSION 3.28)  # run as a script it has no policies of its own, and older ones do not know IN_LIST
function(find_strangers files allowed result)
  set(found "")
  foreach(file ${files})
    file(STRINGS ${file} lines REGEX "^[ \t]*#[ \t]*include[ \t]*\"")
    foreach(line ${lines})
      string(REGEX REPLACE "^[^\"]*\"([^\"]*)\".*$" "\\1" path "${line}")
      if(NOT path MATCHES "${allowed}")
        list(APPEND found "${file} includes ${path}")
      endif()
    endforeach()
  endforeach()
  set(${result} "${found}" PARENT_SCOPE)
endfunction()

function(files_in result)
  set(globs "")
  foreach(folder ${ARGN})
    list(APPEND globs ${folder}/*.cpp ${folder}/*.hpp)
  endforeach()
  file(GLOB_RECURSE files ${globs})
  set(${result} "${files}" PARENT_SCOPE)
endfunction()

set(failed "")
function(check allowed)
  files_in(files ${ARGN})
  if(NOT files)
    message(FATAL_ERROR "no files in ${ARGN}: the check would prove nothing")
  endif()
  find_strangers("${files}" "${allowed}" found)
  set(failed "${failed};${found}" PARENT_SCOPE)
endfunction()

check("^engine/base/" ${ROOT}/engine/base)
check("^engine/measure/" ${ROOT}/engine/measure)
check("^engine/(base|rigid/shapes)/" ${ROOT}/engine/rigid/shapes)
check("^engine/(base|rigid/(shapes|world))/" ${ROOT}/engine/rigid/world)
foreach(made vehicles soft breaking effects)
  check("^engine/(base|rigid/(shapes|world|${made}))/" ${ROOT}/engine/rigid/${made})
endforeach()
check("^engine/(base|rigid/(shapes|world|effects|people))/" ${ROOT}/engine/rigid/people)
file(GLOB beside RELATIVE ${ROOT}/engine/rigid ${ROOT}/engine/rigid/*)
list(SORT beside)
if(NOT beside STREQUAL "breaking;effects;people;shapes;soft;vehicles;world")
  message(FATAL_ERROR "engine/rigid holds ${beside}: a new file goes into one of its folders, and a new folder needs a line above")
endif()
check("^engine/(base|animation)/" ${ROOT}/engine/animation)
check("^engine/(base|sound)/" ${ROOT}/engine/sound)
check("^engine/(base|minds)/" ${ROOT}/engine/minds)
check("^engine/((base|voxel)/|view/material\\.hpp$)" ${ROOT}/engine/voxel)
check("^engine/(base|voxel|physics)/" ${ROOT}/engine/physics)
check("^engine/(base|voxel|physics|ways)/" ${ROOT}/engine/ways)
check("^engine/(base|voxel|change)/" ${ROOT}/engine/change)
check("^engine/(base|voxel|physics|change|hands)/" ${ROOT}/engine/hands)
check("^engine/(base|things)/" ${ROOT}/engine/things)
check("^engine/(base|voxel|physics|things|creatures)/" ${ROOT}/engine/creatures)
foreach(part view platform draw)
  if(EXISTS ${ROOT}/engine/${part})
    check("^engine/(base|animation|voxel|physics|change|hands|things|creatures|view|platform|draw)/" ${ROOT}/engine/${part})
  endif()
endforeach()
check("^engine/(base|voxel|platform|view|draw|menu)/" ${ROOT}/engine/menu)
if(EXISTS ${ROOT}/engine/card)
  check("^engine/(base|sound|voxel|view|render|platform|draw|card)/|^[a-z0-9_]+\\.(vert|frag|comp)\\.inc$" ${ROOT}/engine/card)
endif()
find_strangers("${ROOT}/engine/panel/panel.cpp;${ROOT}/engine/panel/panel.hpp" "^engine/(card|platform|panel)/|^imgui(_impl_sdl3|_impl_sdlgpu3)?\\.h$" found)
list(APPEND failed ${found})
files_in(app_files ${ROOT}/engine/app)
if(NOT app_files)
  message(FATAL_ERROR "no files in engine/app: the check would prove nothing")
endif()
foreach(file ${app_files})
  set(allowed "^engine/(base|sound|voxel|platform|view|draw|app)/")
  if(file MATCHES "/app/run\\.[ch]pp$")
    set(allowed "^engine/(base|sound|voxel|platform|view|draw|app|card)/")
  endif()
  find_strangers("${file}" "${allowed}" found)
  list(APPEND failed ${found})
endforeach()
# Every header of ours that comes along with `header`, directly or by way of others.
function(all_included header result)
  set(waiting ${header})
  set(seen "")
  while(waiting)
    list(POP_FRONT waiting one)
    file(STRINGS ${ROOT}/${one} lines REGEX "^[ \t]*#[ \t]*include[ \t]*\"engine/")
    foreach(line ${lines})
      string(REGEX REPLACE "^[^\"]*\"([^\"]*)\".*$" "\\1" path "${line}")
      if(NOT path IN_LIST seen)
        list(APPEND seen ${path})
        list(APPEND waiting ${path})
      endif()
    endforeach()
  endwhile()
  set(${result} "${seen}" PARENT_SCOPE)
endfunction()
set(with_cells platform/screen view/figures view/known_land view/land_borders view/land_changes view/land_light view/level_cells view/levels view/lit_cells view/loaded_land
  view/surface view/world_loader view/world_loader_parts)
file(GLOB drawing RELATIVE ${ROOT}/engine ${ROOT}/engine/view/*.hpp ${ROOT}/engine/platform/*.hpp)
list(TRANSFORM drawing REPLACE "\\.hpp$" "")
list(REMOVE_ITEM drawing ${with_cells})
if(EXISTS ${ROOT}/engine/card)
  list(APPEND drawing card/card card/card_numbers card/card_renderer card/view_window)  # and who draws snapshots with the card
endif()
if(NOT "platform/painter" IN_LIST drawing OR NOT "view/model" IN_LIST drawing)
  message(FATAL_ERROR "no painter.hpp or model.hpp: the check would prove nothing")
endif()
foreach(header ${drawing})
  all_included(engine/${header}.hpp along)
  list(FILTER along INCLUDE REGEX "^engine/voxel/")
  if(along)
    list(APPEND failed "engine/${header}.hpp brings along ${along} and is not in with_cells")
  endif()
endforeach()
all_included(engine/platform/screen.hpp along)  # this one may, and the check has to see it also two steps away
if(NOT "engine/voxel/mesh.hpp" IN_LIST along OR NOT "engine/voxel/section.hpp" IN_LIST along)
  message(FATAL_ERROR "the check does not notice which headers come along")
endif()
set(free_of_cells ${drawing})
list(FILTER free_of_cells INCLUDE REGEX "^view/")
list(JOIN free_of_cells "|" free_of_cells)
check("^engine/((base|animation|render)/|(${free_of_cells})\\.hpp$)" ${ROOT}/engine/render)
check("^engine/(base|voxel|render|cells)/" ${ROOT}/engine/cells)
check("^engine/(base|things|render|scene)/" ${ROOT}/engine/scene)
# files_in() looks into folders within folders, and what has to do with cells lies in such a one.
file(GLOB still_files ${ROOT}/engine/still/*.cpp ${ROOT}/engine/still/*.hpp)
if(NOT still_files)
  message(FATAL_ERROR "no files in engine/still: the check would prove nothing")
endif()
find_strangers("${still_files}" "^engine/((base|render)/|still/[a-z_]+\\.hpp$|(${free_of_cells})\\.hpp$)" found)
list(APPEND failed ${found})
check("^engine/(base|render|view|voxel|platform|still)/" ${ROOT}/engine/still/cells)
# The lab shows the engine alone. Its main file also keeps the driver loaded, as the tests do.
check("^engine/(base|animation|sound|minds|voxel|physics|rigid|change|hands|things|creatures|view|platform|draw|app|tools/lab)/" ${ROOT}/engine/tools/lab)
find_strangers(${ROOT}/engine/tools/lab.cpp "^engine/(app/run|panel/panel|tools/lab/lab|tests/card_leaks)\\.hpp$" found)
list(APPEND failed ${found})
file(STRINGS ${ROOT}/engine/tools/lab.cmake lab_links REGEX "link_|engine_tool")
file(STRINGS ${ROOT}/engine/tools/lab/scenes.cmake scenes_link REGEX "link_|engine_tool")
if(NOT lab_links STREQUAL "target_link_libraries(engine_lab PRIVATE engine_lab_scenes engine_app engine_panel)" OR NOT scenes_link STREQUAL "target_link_libraries(engine_lab_scenes PUBLIC engine engine_rigid)")
  message(FATAL_ERROR "the lab links more than engine_app, engine_rigid and engine_panel")
endif()
check("^engine/(base|animation|view|tools/convert)/" ${ROOT}/engine/tools/convert)
file(READ ${ROOT}/engine/tools/convert/convert.cmake convert_lists)
if(NOT convert_lists MATCHES "\n  target_link_libraries\\(engine_gltf PUBLIC engine_core engine_render\\)\n")
  message(FATAL_ERROR "engine_gltf links something else than engine_core and engine_render: who shows a model needs no cells")
endif()
# The viewer shows models and scenes to people who have no cells. Its main file also keeps the driver loaded, as the lab's does.
check("^engine/((base|animation|things|render|scene)/|(${free_of_cells})\\.hpp$|card/card_renderer\\.hpp$|tools/(view_model/|convert/gltf\\.hpp$))" ${ROOT}/engine/tools/view_model)
find_strangers(${ROOT}/engine/tools/view_model.cpp "^engine/(base/|card/(card_renderer|view_window)\\.hpp$|tools/view_model/|tests/card_leaks\\.hpp$)" found)
list(APPEND failed ${found})
foreach(said "view_model.cmake|target_link_libraries(engine_view_model PRIVATE engine_viewer engine_scene engine_render engine_card_core engine_gltf)"
             "view_model/viewer.cmake|target_link_libraries(engine_viewer PUBLIC engine_scene engine_render engine_gltf)")
  string(REPLACE "|" ";" said "${said}")
  list(GET said 0 file)
  list(GET said 1 wanted)
  file(STRINGS ${ROOT}/engine/tools/${file} links REGEX "link_|engine_tool")
  string(STRIP "${links}" links)
  if(NOT links STREQUAL wanted)
    message(FATAL_ERROR "engine/tools/${file} links something else than layers.cmake knows: ${links}")
  endif()
endforeach()
check("^([^e]|e[^n]|en[^g])" ${ROOT}/src ${ROOT}/tests)

# Only the panel knows ImGui, and only tools have a panel: never what a finished game is made of.
files_in(files ${ROOT}/engine)
foreach(file ${files})
  if(NOT file MATCHES "/engine/panel/")
    file(STRINGS ${file} lines REGEX "^[ \t]*#[ \t]*include[ \t]*[<\"](.*/)?imgui|^[ \t]*#[ \t]*include[ \t]*\"engine/panel/")
    if(lines AND NOT file MATCHES "/engine/tools/lab\\.cpp$|/engine/tests/panel_test\\.cpp$")
      list(APPEND failed "${file} includes ImGui or the panel")
    endif()
  endif()
endforeach()

# Only the card's folder, the panel and their tests know SDL: one plays a keyboard, the others let SDL fail.
files_in(files ${ROOT}/engine)
foreach(file ${files})
  if(NOT file MATCHES "/engine/(card|panel)/|/engine/tests/((window|view_window|panel|card_faults)_test.cpp|(refusing_card|shared_programs).hpp)$")
    file(STRINGS ${file} lines REGEX "^[ \t]*#[ \t]*include[ \t]*<SDL")
    if(lines)
      list(APPEND failed "${file} includes SDL")
    endif()
  endif()
endforeach()

# Only the converter reads glTF, PNG and JPEG; a game never does.
foreach(file ${files})
  if(NOT file MATCHES "/engine/tools/convert/")
    file(STRINGS ${file} lines REGEX "^[ \t]*#[ \t]*include[ \t]*[<\"](.*/)?(cgltf|stb_image\\.h)")
    if(lines)
      list(APPEND failed "${file} includes cgltf or stb_image")
    endif()
  endif()
endforeach()

# The check itself has to notice a stranger.
set(planted ${CMAKE_CURRENT_BINARY_DIR}/planted.hpp)
file(WRITE ${planted} "#pragma once\n  # include \"core/grid.hpp\"\n#include \"engine/base/ints.hpp\"\n")
find_strangers("${planted}" "^engine/base/" noticed)
file(REMOVE ${planted})
if(NOT noticed MATCHES "core/grid.hpp" OR noticed MATCHES "ints.hpp")
  message(FATAL_ERROR "the check does not notice a wrong include")
endif()

# The libraries say the same: none links anything of the generator, and engine_core, engine_rigid, engine_render and engine_scene nothing of engine. What keeps the same steps
# the same on every computer has to reach whoever links any of them, so it is PUBLIC on engine_core. (stdc++exp is GCC's own, for std::stacktrace.)
file(READ ${ROOT}/engine/CMakeLists.txt engine_lists)
foreach(said
    "file(GLOB core_sources CONFIGURE_DEPENDS base/*.cpp animation/*.cpp sound/*.cpp minds/*.cpp things/*.cpp)"  # not measure: its new and delete are for those who ask
    "add_library(engine_core \${core_sources})"
    "target_include_directories(engine_core PUBLIC \${ENGINE_ROOT})"
    "target_compile_features(engine_core PUBLIC cxx_std_23)"
    "target_compile_options(engine_core PUBLIC -ffp-contract=off)"
    "target_compile_definitions(engine_core PUBLIC ENGINE_PROFILER=$<BOOL:\${ENGINE_PROFILER}>)"
    "target_link_libraries(engine_core PUBLIC Threads::Threads stdc++exp)"
    "target_link_libraries(engine PUBLIC engine_render)"
    "target_link_libraries(engine_rigid PUBLIC engine_core)"
    "target_link_libraries(engine_render PUBLIC engine_core)"
    "target_link_libraries(engine_scene PUBLIC engine_core engine_render)"
    "target_link_libraries(engine_still_core PUBLIC engine_render)"
    "target_link_libraries(engine_still_cells PUBLIC engine_still_core engine)")
  string(FIND "${engine_lists}" "\n${said}" place)
  if(place EQUAL -1)
    message(FATAL_ERROR "engine/CMakeLists.txt no longer says: ${said}")
  endif()
endforeach()
string(REGEX MATCHALL "\n *target_link_libraries\\((engine|engine_core|engine_rigid|engine_render|engine_scene|engine_still_core|engine_still_cells) " links "${engine_lists}")
list(LENGTH links links)
if(NOT links EQUAL 7)
  message(FATAL_ERROR "engine, engine_core, engine_rigid, engine_render, engine_scene, engine_still_core or engine_still_cells links more than layers.cmake knows")
endif()
if(EXISTS ${ROOT}/engine/card)
  file(READ ${ROOT}/engine/card/card.cmake card_lists)
  string(REGEX MATCHALL "target_link_libraries\\(engine_card(_core)? [^)]*\\)" card_links "${card_lists}")
  if(NOT card_links STREQUAL "target_link_libraries(engine_card_core PUBLIC engine_render PRIVATE SDL3::SDL3);target_link_libraries(engine_card PUBLIC engine_card_core engine PRIVATE SDL3::SDL3)")
    message(FATAL_ERROR "engine_card_core or engine_card links something else than layers.cmake knows: ${card_links}")
  endif()
endif()

list(REMOVE_ITEM failed "")
if(failed)
  string(REPLACE ";" "\n  " failed "${failed}")
  message(FATAL_ERROR "wrong includes:\n  ${failed}")
endif()
