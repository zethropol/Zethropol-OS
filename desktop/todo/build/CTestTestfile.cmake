# CMake generated Testfile for 
# Source directory: /home/Zevor/Zethropol-OS/desktop/todo
# Build directory: /home/Zevor/Zethropol-OS/desktop/todo/build
# 
# This file includes the relevant testing commands required for 
# testing this directory and lists subdirectories to be tested as well.
add_test("todo_store_model_test" "/home/Zevor/Zethropol-OS/desktop/todo/build/todo_store_model_test")
set_tests_properties("todo_store_model_test" PROPERTIES  TIMEOUT "60" _CMAKE_TEST_BUILD_DEPENDS "/home/Zevor/Zethropol-OS/desktop/todo/build/todo_store_model_test" _BACKTRACE_TRIPLES "/home/Zevor/Zethropol-OS/desktop/todo/CMakeLists.txt;103;add_test;/home/Zevor/Zethropol-OS/desktop/todo/CMakeLists.txt;0;")
add_test("todo_qml_smoke_test" "/home/Zevor/Zethropol-OS/desktop/todo/build/todo_qml_smoke_test")
set_tests_properties("todo_qml_smoke_test" PROPERTIES  ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic;QT_QPA_PLATFORMTHEME=" TIMEOUT "60" _CMAKE_TEST_BUILD_DEPENDS "/home/Zevor/Zethropol-OS/desktop/todo/build/todo_qml_smoke_test" _BACKTRACE_TRIPLES "/home/Zevor/Zethropol-OS/desktop/todo/CMakeLists.txt;126;add_test;/home/Zevor/Zethropol-OS/desktop/todo/CMakeLists.txt;0;")
