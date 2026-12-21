# Additional clean files
cmake_minimum_required(VERSION 3.16)

if("${CONFIG}" STREQUAL "" OR "${CONFIG}" STREQUAL "Release")
  file(REMOVE_RECURSE
  "CMakeFiles/daily_info_test_autogen.dir/AutogenUsed.txt"
  "CMakeFiles/daily_info_test_autogen.dir/ParseCache.txt"
  "CMakeFiles/zethropol_dailyinfo_core_autogen.dir/AutogenUsed.txt"
  "CMakeFiles/zethropol_dailyinfo_core_autogen.dir/ParseCache.txt"
  "CMakeFiles/zethropol_dailyinfo_qml_autogen.dir/AutogenUsed.txt"
  "CMakeFiles/zethropol_dailyinfo_qml_autogen.dir/ParseCache.txt"
  "daily_info_test_autogen"
  "zethropol_dailyinfo_core_autogen"
  "zethropol_dailyinfo_qml_autogen"
  )
endif()
