# CMake generated Testfile for 
# Source directory: /home/Zevor/Zethropol-OS/desktop/birthday
# Build directory: /home/Zevor/Zethropol-OS/desktop/birthday/build
# 
# This file includes the relevant testing commands required for 
# testing this directory and lists subdirectories to be tested as well.
add_test("birthday_test" "/home/Zevor/Zethropol-OS/desktop/birthday/build/birthday_test")
set_tests_properties("birthday_test" PROPERTIES  ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic;QT_QPA_PLATFORMTHEME=" TIMEOUT "60" _CMAKE_TEST_BUILD_DEPENDS "/home/Zevor/Zethropol-OS/desktop/birthday/build/birthday_test" _BACKTRACE_TRIPLES "/home/Zevor/Zethropol-OS/desktop/birthday/CMakeLists.txt;86;add_test;/home/Zevor/Zethropol-OS/desktop/birthday/CMakeLists.txt;0;")
