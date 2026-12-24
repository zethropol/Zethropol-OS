cmake_minimum_required(VERSION 3.24)
project(zethropol-quick-converter VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

include(GNUInstallDirs)
include(CTest)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network)

add_library(quick_converter_core STATIC
    src/ConverterTypes.h
    src/CurrencyProvider.h
    src/CurrencyProvider.cpp
    src/ConversionEngine.h
    src/ConversionEngine.cpp
    src/ConverterStrip.h
    src/ConverterStrip.cpp
)

target_include_directories(quick_converter_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(quick_converter_core PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Network
)

add_executable(zethropol-quick-converter
    src/main.cpp
)

target_link_libraries(zethropol-quick-converter PRIVATE
    quick_converter_core
)

install(TARGETS zethropol-quick-converter
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(FILES packaging/org.zethropol.quick-converter.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
)

if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_executable(QuickConverterTest
        tests/QuickConverterTest.cpp
    )
    target_link_libraries(QuickConverterTest PRIVATE
        quick_converter_core
        Qt6::Test
    )
    add_test(NAME QuickConverterTest COMMAND QuickConverterTest)
endif()
