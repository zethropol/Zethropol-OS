cmake_minimum_required(VERSION 3.20)
project(zethropol_daily_info LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick)
qt_standard_project_setup(REQUIRES 6.5)

include(CTest)

add_library(zethropol_dailyinfo_core STATIC
    plugin/src/DailyInfoModel.h
    plugin/src/DailyInfoModel.cpp
    daily_info_data.qrc
)
set_target_properties(zethropol_dailyinfo_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(zethropol_dailyinfo_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/plugin/src)
target_compile_options(zethropol_dailyinfo_core PRIVATE -Wall -Wextra)
target_link_libraries(zethropol_dailyinfo_core PUBLIC Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick)

qt_add_qml_module(zethropol_dailyinfo_qml
    URI org.zethropol.dailyinfo
    VERSION 1.0
    PLUGIN_TARGET zethropol_dailyinfo_qml
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/qml/org/zethropol/dailyinfo"
    SOURCES
        plugin/src/DailyInfoModel.h
        plugin/src/DailyInfoModel.cpp
        daily_info_data.qrc
)
target_include_directories(zethropol_dailyinfo_qml PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/plugin/src)
target_compile_options(zethropol_dailyinfo_qml PRIVATE -Wall -Wextra)
target_link_libraries(zethropol_dailyinfo_qml PRIVATE Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick)
set_target_properties(zethropol_dailyinfo_qml PROPERTIES
    INSTALL_RPATH ""
    BUILD_WITH_INSTALL_RPATH TRUE
)

set(ZETHROPOL_PLASMOID_INSTALL_DIR "share/plasma/plasmoids/org.zethropol.plasma.dailyinfo"
    CACHE PATH "Plasma 6 plasmoid KPackage installation directory")
set(ZETHROPOL_QML_INSTALL_DIR "lib/qt6/qml"
    CACHE PATH "Qt6 QML module installation directory")

install(FILES metadata.json DESTINATION "${ZETHROPOL_PLASMOID_INSTALL_DIR}")
install(FILES icons/zethropol-daily-info.png DESTINATION share/icons/hicolor/512x512/apps)
install(FILES icons/zethropol-daily-info-256.png DESTINATION share/icons/hicolor/256x256/apps RENAME zethropol-daily-info.png)
install(FILES icons/zethropol-daily-info-128.png DESTINATION share/icons/hicolor/128x128/apps RENAME zethropol-daily-info.png)
install(FILES icons/zethropol-daily-info-64.png DESTINATION share/icons/hicolor/64x64/apps RENAME zethropol-daily-info.png)
install(FILES
    contents/config/config.qml
    contents/config/main.xml
    DESTINATION "${ZETHROPOL_PLASMOID_INSTALL_DIR}/contents/config"
)
install(FILES
    contents/ui/main.qml
    contents/ui/CompactRepresentation.qml
    contents/ui/FullRepresentation.qml
    contents/ui/configGeneral.qml
    DESTINATION "${ZETHROPOL_PLASMOID_INSTALL_DIR}/contents/ui"
)
install(TARGETS zethropol_dailyinfo_qml
    LIBRARY DESTINATION "${ZETHROPOL_QML_INSTALL_DIR}/org/zethropol/dailyinfo"
)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/qml/org/zethropol/dailyinfo/qmldir"
    "${CMAKE_CURRENT_BINARY_DIR}/qml/org/zethropol/dailyinfo/zethropol_dailyinfo_qml.qmltypes"
    DESTINATION "${ZETHROPOL_QML_INSTALL_DIR}/org/zethropol/dailyinfo"
)

if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Gui Quick QuickControls2 Test)

    add_executable(daily_info_test tests/DailyInfoTest.cpp)
    target_compile_options(daily_info_test PRIVATE -Wall -Wextra)
    target_compile_definitions(daily_info_test PRIVATE
        DAILYINFO_QML_IMPORT_DIR="${CMAKE_CURRENT_BINARY_DIR}/qml"
        DAILYINFO_UI_DIR="${CMAKE_CURRENT_SOURCE_DIR}/contents/ui"
    )
    target_link_libraries(daily_info_test PRIVATE
        zethropol_dailyinfo_core
        Qt6::Core
        Qt6::Gui
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::Test
    )
    add_dependencies(daily_info_test zethropol_dailyinfo_qml)
    add_test(NAME daily_info_test COMMAND daily_info_test)
    set_tests_properties(daily_info_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic;QT_QPA_PLATFORMTHEME="
        TIMEOUT 60
    )
endif()
