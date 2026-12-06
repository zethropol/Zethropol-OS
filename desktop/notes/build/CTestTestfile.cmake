# CMake generated Testfile for 
# Source directory: /home/Zevor/Zethropol-OS/desktop/notes
# Build directory: /home/Zevor/Zethropol-OS/desktop/notes/build
# 
# This file includes the relevant testing commands required for 
# testing this directory and lists subdirectories to be tested as well.
add_test("notes_core_test" "/home/Zevor/Zethropol-OS/desktop/notes/build/notes_core_test")
set_tests_properties("notes_core_test" PROPERTIES  TIMEOUT "60" _CMAKE_TEST_BUILD_DEPENDS "/home/Zevor/Zethropol-OS/desktop/notes/build/notes_core_test" _BACKTRACE_TRIPLES "/home/Zevor/Zethropol-OS/desktop/notes/CMakeLists.txt;107;add_test;/home/Zevor/Zethropol-OS/desktop/notes/CMakeLists.txt;0;")
add_test("notes_qml_test" "/home/Zevor/Zethropol-OS/desktop/notes/build/notes_qml_test")
set_tests_properties("notes_qml_test" PROPERTIES  ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic;QT_QPA_PLATFORMTHEME=" TIMEOUT "60" _CMAKE_TEST_BUILD_DEPENDS "/home/Zevor/Zethropol-OS/desktop/notes/build/notes_qml_test" _BACKTRACE_TRIPLES "/home/Zevor/Zethropol-OS/desktop/notes/CMakeLists.txt;130;add_test;/home/Zevor/Zethropol-OS/desktop/notes/CMakeLists.txt;0;")
