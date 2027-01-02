# Plays every scene of the lab from an empty folder: twice with all threads and once with one. A scene that breaks its promise ends
# the program with an error, and the three have to end in the same state and picture. The first is compared with the approved picture.
# With -DAPPROVE=ON, which is the target engine_lab_approve, it makes the approved pictures anew: only after looking at them, and only
# with the word in front, so that nobody approves by building every target. lab_approve.cmake tests that.
# With -DPART=2 -DPARTS=4 only the second, the sixth and so on by name: ctest runs the parts side by side.
set(approve_by "ENGINE_APPROVE=yes cmake --build build --target engine_lab_approve")
if(APPROVE AND NOT "$ENV{ENGINE_APPROVE}" STREQUAL "yes")
  message("Nothing approved. If you have looked at the pictures and they are right:\n  ${approve_by}")
  return()
endif()
include(${CMAKE_CURRENT_LIST_DIR}/find_card.cmake)
if(NO_CARD)
  message("skipped: no graphics card")
  return()
endif()

# A scene without a line here fails below: the program lists what it knows.
set(steps_Cars 560)  # the red one has jumped and stands among the crates
set(steps_Climb_and_swim 3600)  # all have been round, and the scene has checked it
set(steps_Cloth_and_jelly 420)  # what fell in lies in the net, and the scene has checked it
set(steps_Crossing 3300)  # both crowds have changed sides, and the scene has checked that nobody walked into anybody
set(steps_Crowd_between_pillars 1800)
set(steps_Dark_house 350)  # the door is open and the lamp is lit
set(steps_Explosions 547)  # one whole round, and then the flash of the second
set(steps_Eye_and_lamp 300)
set(steps_Falling_boxes 600)
set(steps_Falling_people 420)  # all lie but the one on the rope
set(steps_Floating 905)  # all lies still, and the scene has checked how deep
set(steps_Glass_house 100)  # the door stands open
set(steps_Guards 3600)  # some were chased, somebody got away, and the scene has checked that nobody was chased unseen
set(steps_Hills_and_a_bridge 900)
set(steps_House_without_cells 60)
set(steps_Joints 600)
set(steps_Lake_without_cells 600)
set(steps_Many_lamps 120)
set(steps_Material_balls 2)
set(steps_Pendulum_on_a_cart 455)  # a ball has struck it and the cart catches it
set(steps_People_with_bones 2700)  # all have been round, and the scene has checked how little their feet slide
set(steps_Pictures_on_surfaces 100)
set(steps_Slope_and_wall 600)
set(steps_Square_from_a_text 325)  # the red chair has just passed, and all lamps have heard it
set(steps_Street_after_rain 60)
set(steps_Timber_tower 565)  # it lies, and the scene has checked where
set(steps_Tower_and_ball 600)
set(steps_Walker_on_a_course 2400)
set(steps_Walkers_without_cells 780)
set(steps_Zones 900)

function(play result)
  execute_process(COMMAND ${LAB} ${ARGN} WORKING_DIRECTORY ${FOLDER} RESULT_VARIABLE code OUTPUT_VARIABLE told ERROR_VARIABLE errors)
  if(NOT code EQUAL 0)
    if(errors MATCHES "is not like|cannot be read")
      set(advice "Look at the pictures in ${FOLDER}. If they are right: ${approve_by}\n")
    endif()
    message(FATAL_ERROR "engine_lab ${ARGN}: ${code}\n${told}${errors}${advice}")
  endif()
  string(REGEX MATCH "after [0-9]+ steps: [0-9a-f]+" state "${told}")
  if(NOT state)
    message(FATAL_ERROR "engine_lab ${ARGN} tells no state: ${told}${errors}")
  endif()
  set(${result} "${state}" PARENT_SCOPE)
endfunction()

file(REMOVE_RECURSE ${FOLDER})
file(MAKE_DIRECTORY ${FOLDER})
execute_process(COMMAND ${LAB} --scene nothing --steps 1 --picture no.ppm WORKING_DIRECTORY ${FOLDER} RESULT_VARIABLE code ERROR_VARIABLE list OUTPUT_QUIET)
string(REPLACE "program: " "" list "${list}")  # the log puts its category before every line
string(REGEX REPLACE "^.*, but:|\n[^ ].*$" "" list "${list}")  # a sanitizer may write more after it
string(REGEX MATCHALL "\n  [^\n]+" scenes "${list}")
list(LENGTH scenes many)
if(code EQUAL 0 OR many LESS 3)
  message(FATAL_ERROR "an unknown scene should end with the list of those there are: ${code}\n${list}")
endif()
set(files "")
foreach(scene ${scenes})
  string(STRIP "${scene}" scene)
  string(REPLACE " " "_" file "${scene}")
  list(APPEND files ${file})
endforeach()
list(SORT files)
if(NOT PARTS)
  set(PART 1)
  set(PARTS 1)
endif()
set(played 0)
math(EXPR first "${PART} - 1")
math(EXPR last "${many} - 1")
foreach(at RANGE ${first} ${last} ${PARTS})
  list(GET files ${at} file)
  string(REPLACE "_" " " scene "${file}")
  math(EXPR played "${played} + 1")
  if(NOT steps_${file})
    message(FATAL_ERROR "tests/lab_scenes.cmake does not say how long to play ${scene}")
  endif()
  set(how --scene "${scene}" --steps ${steps_${file}})
  if(APPROVE)
    play(state ${how} --picture ${file}_1.ppm --approve ${APPROVED}/${file}.ppm)
    message("${scene}: ${state}, approved: ${APPROVED}/${file}.ppm")
    continue()
  endif()
  play(first ${how} --picture ${file}_1.ppm --like ${APPROVED}/${file}.ppm)
  play(second ${how} --picture ${file}_2.ppm)
  play(alone ${how} --picture ${file}_3.ppm --threads 1)
  if(NOT first STREQUAL second OR NOT first STREQUAL alone)
    message(FATAL_ERROR "${scene}: ${first}, then ${second}, and with one thread ${alone}")
  endif()
  file(SHA1 ${FOLDER}/${file}_1.ppm picture)
  foreach(other 2 3)
    file(SHA1 ${FOLDER}/${file}_${other}.ppm again)
    if(NOT again STREQUAL picture)
      message(FATAL_ERROR "${scene}: the pictures 1 and ${other} in ${FOLDER} differ")
    endif()
  endforeach()
  message("${scene}: ${first}, three times")
endforeach()
message("${played} of ${many} scenes")
