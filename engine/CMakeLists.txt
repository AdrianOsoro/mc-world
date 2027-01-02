# The game engine. The libraries `engine_core`, `engine_rigid`, `engine_render`, `engine_scene`, `engine_still_core`, `engine_still_cells` and `engine` stand on the standard library alone; `engine_replica` is the one bridge to the
# generator. tests/layers.cmake makes sure that it stays so in both directions.
#
# A game in a repository of its own adds this folder and links engine_app; README.md shows how. It gets the libraries alone: tests,
# tools and the bridge to the generator are built only where this repository itself is the project.
cmake_path(GET CMAKE_CURRENT_SOURCE_DIR PARENT_PATH ENGINE_ROOT)  # so that every path begins with engine/
if(CMAKE_SOURCE_DIR STREQUAL ENGINE_ROOT)
  set(ENGINE_AT_HOME ON)
else()
  set(ENGINE_AT_HOME OFF)
endif()
find_package(Threads REQUIRED)

# What a game of any kind uses, with cells or without: no cells, no blocks, no pictures. All that has to be the same in every file, also in the
# game's own, is said here and PUBLIC; the other libraries and the game get it from this one.
file(GLOB core_sources CONFIGURE_DEPENDS base/*.cpp animation/*.cpp sound/*.cpp minds/*.cpp things/*.cpp)
add_library(engine_core ${core_sources})
target_include_directories(engine_core PUBLIC ${ENGINE_ROOT})
target_compile_features(engine_core PUBLIC cxx_std_23)
target_compile_options(engine_core PUBLIC -ffp-contract=off)  # so that the same steps give the same world on every computer, also in the game's own files
target_link_libraries(engine_core PUBLIC Threads::Threads stdc++exp)  # the latter is part of GCC and holds std::stacktrace
option(ENGINE_PROFILER "Note what every thread does (engine/base/profiler.hpp). It costs far less than one frame in a hundred" ON)
target_compile_definitions(engine_core PUBLIC ENGINE_PROFILER=$<BOOL:${ENGINE_PROFILER}>)

# What a picture shows, for games of any kind and for whoever draws it, and what of view/ knows no cells: shapes, pictures on them, cameras, light. A library of its
# own, so that the linker sees too that it needs nothing of cells. A new file in view/ goes here, unless it is named as one of those that are about cells.
set(view_of_cells figures land_borders land_changes land_light level_cells levels lit_cells loaded_land surface_of_cells world_loader.*)
file(GLOB view_sources CONFIGURE_DEPENDS view/*.cpp)
list(JOIN view_of_cells "|" view_of_cells)
set(view_cell_sources ${view_sources})
list(FILTER view_cell_sources INCLUDE REGEX "/(${view_of_cells})\\.cpp$")
list(FILTER view_sources EXCLUDE REGEX "/(${view_of_cells})\\.cpp$")
file(GLOB render_sources CONFIGURE_DEPENDS render/*.cpp)
add_library(engine_render ${render_sources} ${view_sources})
target_link_libraries(engine_render PUBLIC engine_core)

# The rest: worlds made of cells, and what draws them.
file(GLOB engine_sources CONFIGURE_DEPENDS voxel/*.cpp cells/*.cpp change/*.cpp physics/*.cpp ways/*.cpp hands/*.cpp creatures/*.cpp draw/*.cpp platform/*.cpp menu/*.cpp app/loop.cpp app/explain.cpp app/live_numbers.cpp app/record.cpp)
add_library(engine ${engine_sources} ${view_cell_sources})
target_link_libraries(engine PUBLIC engine_render)

# Rigid bodies, a library of its own, so that a game without them does not carry them. Of the engine it uses only base/.
file(GLOB_RECURSE rigid_sources CONFIGURE_DEPENDS rigid/*.cpp)
add_library(engine_rigid ${rigid_sources})
target_link_libraries(engine_rigid PUBLIC engine_core)

# Things in files, and from there into a picture. Beside things/ and not in it: that is part of engine_core, and a server that only reckons must not need render/.
file(GLOB scene_sources CONFIGURE_DEPENDS scene/*.cpp)
add_library(engine_scene ${scene_sources})
target_link_libraries(engine_scene PUBLIC engine_core engine_render)

# The slow renderer: what light really does in a scene, on the processor, for stills and as the measure of the fast one. No window and no card. What draws worlds of cells
# with it lies in a folder and a library of its own.
file(GLOB still_sources CONFIGURE_DEPENDS still/*.cpp)
add_library(engine_still_core ${still_sources})
target_link_libraries(engine_still_core PUBLIC engine_render)
file(GLOB still_cell_sources CONFIGURE_DEPENDS still/cells/*.cpp)
add_library(engine_still_cells ${still_cell_sources})
target_link_libraries(engine_still_cells PUBLIC engine_still_core engine)

if(NOT ENGINE_AT_HOME)
  include(card/card.cmake)
  return()
endif()

add_library(engine_replica adapter/replica.cpp adapter/replica_feels.cpp adapter/replica_play.cpp adapter/replica_rules.cpp)
target_link_libraries(engine_replica PUBLIC engine generator render)

add_test(NAME engine_layers COMMAND ${CMAKE_COMMAND} -DROOT=${ENGINE_ROOT} -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/layers.cmake)
add_test(NAME engine_named COMMAND ${CMAKE_COMMAND} -DROOT=${ENGINE_ROOT} -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/named.cmake)
add_test(NAME engine_lengths COMMAND ${CMAKE_COMMAND} -DROOT=${ENGINE_ROOT} -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/lengths.cmake)
add_test(NAME engine_pure_calls COMMAND ${CMAKE_COMMAND} -DROOT=${ENGINE_ROOT} -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/pure_calls.cmake)
add_test(NAME engine_names COMMAND ${CMAKE_COMMAND} -DROOT=${ENGINE_ROOT} -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/names.cmake)
add_test(NAME engine_third_party COMMAND ${CMAKE_COMMAND} -DROOT=${ENGINE_ROOT} -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/third_party.cmake)
set_tests_properties(engine_layers engine_named engine_pure_calls engine_names engine_lengths engine_third_party PROPERTIES LABELS engine_alone)

# Counts what each thread asks of the heap, in those programs alone that link it: its new and delete take the place of the
# usual ones. An object library, or the linker would leave out what nobody calls by name. std::stacktrace is in stdc++exp, a part
# of GCC's standard library.
foreach(library engine_measure engine_measure_refusing)  # the second can also refuse memory, for tests: measure/heap_refuse.hpp
  add_library(${library} OBJECT measure/heap_count.cpp measure/heap_places.cpp measure/symbols.cpp)
  target_include_directories(${library} PUBLIC ${ENGINE_ROOT})
  target_link_libraries(${library} PUBLIC stdc++exp)
endforeach()
target_compile_definitions(engine_measure_refusing PRIVATE ENGINE_HEAP_REFUSES)

include(card/card.cmake)  # engine_card, with the window. Without SDL3 or glslc there is no such target
if(TARGET engine_card)
  include(panel/panel.cmake)  # engine_panel, only for tools
endif()

# Calls `add` with the name of each file that is called so and ends in .cpp, in order of the alphabet, and with what else is given.
# Where a file NAME.cmake lies beside it, that one is read instead.
function(engine_find files add)
  file(GLOB sources CONFIGURE_DEPENDS ${files}.cpp)
  file(GLOB own CONFIGURE_DEPENDS ${files}.cmake)
  foreach(source ${sources})
    string(REGEX REPLACE "\\.cpp$" ".cmake" said ${source})
    get_filename_component(name ${source} NAME_WE)
    if(said IN_LIST own)
      list(REMOVE_ITEM own ${said})
      include(${said})
    else()
      cmake_language(CALL ${add} ${name} ${ARGN})
    endif()
    if(NOT TARGET engine_${name} AND TARGET engine_card)
      message(FATAL_ERROR "${said} makes no engine_${name}")
    endif()
  endforeach()
  if(own)
    message(FATAL_ERROR "no .cpp beside ${own}")
  endif()
endfunction()

# TESTS. Every tests/NAME_test.cpp is one. They are found by name, so that two branches that each add a test touch no line in
# common. A test that needs more than the library engine has a file tests/NAME_test.cmake beside it, which calls engine_test()
# and may say whatever else CMake understands.
#   NOT_ALONE       not for continuous integration, which has neither the map nor a graphics card
#   ON_CARD         draws: links engine_card and SDL3, may be skipped, and fails when Vulkan's checks have anything to say
#   PROJECT_DIR     knows the folder of the project
#   LINK, SOURCES   libraries and files besides the usual ones
#   PARTS           runs once for each part, side by side, and once more to see that no part is missing: tests/parts.hpp
# Continuous integration builds the target engine_tests and runs the tests with this label: ctest -L engine_alone
add_custom_target(engine_tests)
function(engine_test name)
  cmake_parse_arguments(PARSE_ARGV 1 this "NOT_ALONE;ON_CARD;PROJECT_DIR" "" "LINK;SOURCES;PARTS")
  if(this_UNPARSED_ARGUMENTS)
    message(FATAL_ERROR "engine_test(${name}): what is ${this_UNPARSED_ARGUMENTS}?")
  endif()
  set(program engine_${name})
  add_executable(${program} tests/${name}.cpp ${this_SOURCES})
  if(this_ON_CARD)
    target_link_libraries(${program} PRIVATE engine_card ${this_LINK} SDL3::SDL3)
    set_property(GLOBAL APPEND PROPERTY ENGINE_ON_CARD $<TARGET_FILE:${program}>)
  else()
    target_link_libraries(${program} PRIVATE ${this_LINK} engine)
  endif()
  if(this_PROJECT_DIR)
    target_compile_definitions(${program} PRIVATE PROJECT_DIR="${ENGINE_ROOT}")
  endif()
  set(tests "")
  if(this_PARTS)
    string(REGEX REPLACE "_test$" "" short ${program})
    foreach(part ${this_PARTS})
      add_test(NAME ${short}_${part} COMMAND ${program} ${part})
      list(APPEND tests ${short}_${part})
    endforeach()
    add_test(NAME ${short}_complete COMMAND ${program} complete ${this_PARTS})
    list(APPEND tests ${short}_complete)
  else()
    add_test(NAME ${program} COMMAND ${program})
    set(tests ${program})
  endif()
  if(this_ON_CARD)
    set_tests_properties(${tests} PROPERTIES SKIP_RETURN_CODE 77 FAIL_REGULAR_EXPRESSION "${ENGINE_CHECKS_SPEAK}" ENVIRONMENT "LSAN_OPTIONS=suppressions=${CMAKE_CURRENT_SOURCE_DIR}/tests/leaks.supp")
  elseif(NOT this_NOT_ALONE)
    set_tests_properties(${tests} PROPERTIES LABELS engine_alone)
    add_dependencies(engine_tests ${program})
  endif()
endfunction()
engine_find(tests/*_test engine_test)

# PROGRAMS. Every tools/NAME.cpp is one, found in the same way. The rest of its files lie in the folder tools/NAME. One that needs
# other libraries than these says so in tools/NAME.cmake with engine_tool().
function(engine_tool name)
  cmake_parse_arguments(PARSE_ARGV 1 this "PROJECT_DIR" "" "LINK")
  if(this_UNPARSED_ARGUMENTS)
    message(FATAL_ERROR "engine_tool(${name}): what is ${this_UNPARSED_ARGUMENTS}?")
  endif()
  file(GLOB parts CONFIGURE_DEPENDS tools/${name}/*.cpp)
  add_executable(engine_${name} tools/${name}.cpp ${parts})
  target_link_libraries(engine_${name} PRIVATE ${this_LINK})
  if(this_PROJECT_DIR)
    target_compile_definitions(engine_${name} PRIVATE PROJECT_DIR="${ENGINE_ROOT}")
  endif()
endfunction()
engine_find(tools/* engine_tool PROJECT_DIR LINK engine_replica)

# The same tests of files once more, from a folder whose name has spaces and foreign letters.
set(read_and_write "")
foreach(name base region_file world_save log profiler menu gltf record)
  list(APPEND read_and_write $<TARGET_FILE:engine_${name}_test>)
endforeach()
set(also_draw "")
if(TARGET engine_lab)
  set(also_draw -DLAB=$<TARGET_FILE:engine_lab> -DCONVERT=$<TARGET_FILE:engine_convert> -DCARD=$<TARGET_FILE:engine_card_test>)
endif()
add_test(NAME engine_odd_paths COMMAND ${CMAKE_COMMAND} "-DPROGRAMS=${read_and_write}" ${also_draw} -DFOLDER=${CMAKE_CURRENT_BINARY_DIR}/odd_paths -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/odd_paths.cmake)
set_tests_properties(engine_odd_paths PROPERTIES LABELS engine_alone FAIL_REGULAR_EXPRESSION "${ENGINE_CHECKS_SPEAK}" ENVIRONMENT "LSAN_OPTIONS=suppressions=${CMAKE_CURRENT_SOURCE_DIR}/tests/leaks.supp")

if(NOT TARGET engine_card)
  return()
endif()
# What all programs that draw have in common.
get_property(on_card GLOBAL PROPERTY ENGINE_ON_CARD)
add_library(engine_names_heard MODULE tests/names_heard.cpp)
add_test(NAME engine_names_arrive COMMAND ${CMAKE_COMMAND} -DROOT=${ENGINE_ROOT} -DHEARD=$<TARGET_FILE:engine_names_heard> -DCARD=$<TARGET_FILE:engine_card_test>
  "-DPROGRAMS=${on_card}" -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/names_arrive.cmake)
set_tests_properties(engine_names_arrive PROPERTIES SKIP_REGULAR_EXPRESSION "skipped:" ENVIRONMENT "LSAN_OPTIONS=suppressions=${CMAKE_CURRENT_SOURCE_DIR}/tests/leaks.supp")

# The whole game by written lists. story: a new world, a stair, a door, saving, and all still there after a new start. trouble:
# something goes wrong in the middle of the game, and nothing is lost. They need the regions that scripts/fly.sh makes, and a graphics card.
foreach(story story:first_evening:next_day trouble:trouble:after_trouble)
  string(REPLACE ":" ";" story ${story})
  list(POP_FRONT story name first second)
  add_test(NAME engine_${name} COMMAND ${CMAKE_COMMAND} -DPLAY=$<TARGET_FILE:engine_play> -DCARD=$<TARGET_FILE:engine_card_test> -DREGIONS=${ENGINE_ROOT}/build/city-regions -DLISTS=${CMAKE_CURRENT_SOURCE_DIR}/tools/plays
    -DFIRST=${first} -DSECOND=${second} -DFOLDER=${CMAKE_CURRENT_BINARY_DIR}/${name} -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/story.cmake)
  set_tests_properties(engine_${name} PROPERTIES SKIP_REGULAR_EXPRESSION "skipped:" FAIL_REGULAR_EXPRESSION "${ENGINE_CHECKS_SPEAK}" ENVIRONMENT "LSAN_OPTIONS=suppressions=${CMAKE_CURRENT_SOURCE_DIR}/tests/leaks.supp")
endforeach()
# Up to three minutes, so the preset "release" leaves it out and "long" runs it; README.md says when. Too long for a debug build, where a frame takes ten times as long; the sanitizers watch the same code in the other tests.
if(NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
  add_test(NAME engine_long_run COMMAND ${CMAKE_COMMAND} -DPLAY=$<TARGET_FILE:engine_play> -DCARD=$<TARGET_FILE:engine_card_test> -DREGIONS=${CMAKE_SOURCE_DIR}/build/city-regions
    -DLIST=${CMAKE_CURRENT_SOURCE_DIR}/tools/plays/all_regions.txt -DFOLDER=${CMAKE_CURRENT_BINARY_DIR}/long_run -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/long_run.cmake)
  set_tests_properties(engine_long_run PROPERTIES SKIP_REGULAR_EXPRESSION "skipped:" LABELS long)
endif()
add_test(NAME engine_story_alone COMMAND ${CMAKE_COMMAND} -DFOLDER=${CMAKE_CURRENT_BINARY_DIR}/story_alone -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/story_alone.cmake)

# The scenes of the lab: each keeps its promise in every step, comes out the same twice and on one thread, and looks as approved.
if(TARGET engine_lab)
  set(play_scenes -DLAB=$<TARGET_FILE:engine_lab> -DCARD=$<TARGET_FILE:engine_card_test> -DAPPROVED=${CMAKE_CURRENT_SOURCE_DIR}/tests/pictures
    -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/lab_scenes.cmake)
  set(scene_tests "")
  foreach(part 1 2 3 4)
    add_test(NAME engine_lab_scenes_${part} COMMAND ${CMAKE_COMMAND} -DPART=${part} -DPARTS=4 -DFOLDER=${CMAKE_CURRENT_BINARY_DIR}/lab_scenes_${part} ${play_scenes})
    add_test(NAME engine_lab_approves_${part} COMMAND ${CMAKE_COMMAND} -DPART=${part} -DPARTS=4 -DLAB=$<TARGET_FILE:engine_lab> -DCARD=$<TARGET_FILE:engine_card_test> -DFOLDER=${CMAKE_CURRENT_BINARY_DIR}/lab_approves_${part}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/lab_approve.cmake)
    list(APPEND scene_tests engine_lab_scenes_${part} engine_lab_approves_${part})
  endforeach()
  add_custom_target(engine_lab_approve COMMAND ${CMAKE_COMMAND} -DAPPROVE=ON -DFOLDER=${CMAKE_CURRENT_BINARY_DIR}/lab_scenes ${play_scenes} DEPENDS engine_lab engine_card_test VERBATIM)  # only with ENGINE_APPROVE=yes
  add_test(NAME engine_lab_model COMMAND ${CMAKE_COMMAND} -DLAB=$<TARGET_FILE:engine_lab> -DCONVERT=$<TARGET_FILE:engine_convert> -DCARD=$<TARGET_FILE:engine_card_test>
    -DFOLDER=${CMAKE_CURRENT_BINARY_DIR}/lab_model -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/lab_model.cmake)
  set_tests_properties(${scene_tests} engine_lab_model PROPERTIES SKIP_REGULAR_EXPRESSION "skipped:" FAIL_REGULAR_EXPRESSION "${ENGINE_CHECKS_SPEAK}" ENVIRONMENT "LSAN_OPTIONS=suppressions=${CMAKE_CURRENT_SOURCE_DIR}/tests/leaks.supp")
endif()

# The viewer, as one runs it, and that it holds nothing of engine/voxel.
if(TARGET engine_view_model)
  add_test(NAME engine_view_model COMMAND ${CMAKE_COMMAND} -DVIEW=$<TARGET_FILE:engine_view_model> -DCONVERT=$<TARGET_FILE:engine_convert> -DCARD=$<TARGET_FILE:engine_card_test>
    -DFOLDER=${CMAKE_CURRENT_BINARY_DIR}/view_model -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/view_model.cmake)
  set_tests_properties(engine_view_model PROPERTIES SKIP_REGULAR_EXPRESSION "skipped:" FAIL_REGULAR_EXPRESSION "${ENGINE_CHECKS_SPEAK}" ENVIRONMENT "LSAN_OPTIONS=suppressions=${CMAKE_CURRENT_SOURCE_DIR}/tests/leaks.supp")
  add_executable(engine_view_model_cells tools/view_model.cpp tests/view_model_cells.cpp)
  target_link_libraries(engine_view_model_cells PRIVATE engine_viewer engine_card_core engine)
  add_dependencies(engine_tests engine_view_model engine_view_model_cells)
  include(tests/no_cells_check.cmake)
  engine_no_cells_test(engine_view_model_no_cells engine_view_model engine_view_model_cells "engine::CardRenderer::draw,engine::Scene::fill,engine::Snapshot::add,convert::read_gltf,viewer::Viewed::fill")
endif()

# A game in a repository of its own, which gets the engine in each of the two ways. It lies in the system's folder for such things,
# outside of this repository. Both build the engine anew, which takes a minute or two.
string(SHA1 here ${ENGINE_ROOT})  # so that two copies of this repository do not get in each other's way
string(SUBSTRING ${here} 0 8 here)
foreach(way folder fetched)
  set(fetch OFF)
  if(way STREQUAL "fetched")
    set(fetch ON)
  endif()
  add_test(NAME engine_foreign_${way} COMMAND ${CMAKE_COMMAND} -DROOT=${ENGINE_ROOT} -DFOLDER=/tmp/engine_foreign_${here}_${way} -DPACKAGES=${ENGINE_PACKAGES} -DFETCH=${fetch} -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/foreign.cmake)
  set_tests_properties(engine_foreign_${way} PROPERTIES SKIP_REGULAR_EXPRESSION "skipped:" RUN_SERIAL ON)
endforeach()
