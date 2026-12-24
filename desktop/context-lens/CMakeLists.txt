cmake_minimum_required(VERSION 3.24)
project(zethropol-context-lens VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

include(GNUInstallDirs)
include(CTest)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network)

add_library(context_lens_core STATIC
    src/ContextTypes.h
    src/ContextAnalyzer.h
    src/ContextAnalyzer.cpp
    src/CaptureEngine.h
    src/CaptureEngine.cpp
    src/HybridResolver.h
    src/HybridResolver.cpp
    src/LensPopup.h
    src/LensPopup.cpp
)

target_include_directories(context_lens_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(context_lens_core PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Network
)

add_executable(zethropol-context-lens
    src/main.cpp
)

target_link_libraries(zethropol-context-lens PRIVATE
    context_lens_core
)

install(TARGETS zethropol-context-lens
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(FILES packaging/org.zethropol.context-lens.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
)

if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_executable(ContextLensTest
        tests/ContextLensTest.cpp
    )
    target_link_libraries(ContextLensTest PRIVATE
        context_lens_core
        Qt6::Test
    )
    add_test(NAME ContextLensTest COMMAND ContextLensTest)
endif()
