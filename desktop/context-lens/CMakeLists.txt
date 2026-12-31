cmake_minimum_required(VERSION 3.24)
project(zethropol-context-lens VERSION 0.2.0 LANGUAGES CXX)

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

qt_add_resources(zethropol-context-lens "context_lens_icons"
    PREFIX "/icons"
    BASE "icons"
    FILES
        icons/zethropol-context-lens.png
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

install(FILES icons/zethropol-context-lens.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/512x512/apps
)
install(FILES icons/zethropol-context-lens-256.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps
    RENAME zethropol-context-lens.png
)
install(FILES icons/zethropol-context-lens-128.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/128x128/apps
    RENAME zethropol-context-lens.png
)
install(FILES icons/zethropol-context-lens-64.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/64x64/apps
    RENAME zethropol-context-lens.png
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
