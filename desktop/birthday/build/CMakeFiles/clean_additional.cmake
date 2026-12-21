# Additional clean files
cmake_minimum_required(VERSION 3.16)

if("${CONFIG}" STREQUAL "" OR "${CONFIG}" STREQUAL "Release")
  file(REMOVE_RECURSE
  "CMakeFiles/birthday_test_autogen.dir/AutogenUsed.txt"
  "CMakeFiles/birthday_test_autogen.dir/ParseCache.txt"
  "CMakeFiles/zethropol_birthday_core_autogen.dir/AutogenUsed.txt"
  "CMakeFiles/zethropol_birthday_core_autogen.dir/ParseCache.txt"
  "CMakeFiles/zethropol_birthday_qml_autogen.dir/AutogenUsed.txt"
  "CMakeFiles/zethropol_birthday_qml_autogen.dir/ParseCache.txt"
  "birthday_test_autogen"
  "zethropol_birthday_core_autogen"
  "zethropol_birthday_qml_autogen"
  )
endif()
