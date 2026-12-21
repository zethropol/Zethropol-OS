# Additional clean files
cmake_minimum_required(VERSION 3.16)

if("${CONFIG}" STREQUAL "" OR "${CONFIG}" STREQUAL "Release")
  file(REMOVE_RECURSE
  "CMakeFiles/serendipity_test_autogen.dir/AutogenUsed.txt"
  "CMakeFiles/serendipity_test_autogen.dir/ParseCache.txt"
  "CMakeFiles/zethropol_serendipity_core_autogen.dir/AutogenUsed.txt"
  "CMakeFiles/zethropol_serendipity_core_autogen.dir/ParseCache.txt"
  "CMakeFiles/zethropol_serendipity_qml_autogen.dir/AutogenUsed.txt"
  "CMakeFiles/zethropol_serendipity_qml_autogen.dir/ParseCache.txt"
  "serendipity_test_autogen"
  "zethropol_serendipity_core_autogen"
  "zethropol_serendipity_qml_autogen"
  )
endif()
