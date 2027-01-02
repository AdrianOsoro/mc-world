include(${CMAKE_CURRENT_SOURCE_DIR}/tools/lab/scenes.cmake)
engine_test(lab_keys_test LINK engine_lab_scenes
  PARTS recording_1 recording_2 recording_3 stand_still slow_motion again scenes take_part words)
