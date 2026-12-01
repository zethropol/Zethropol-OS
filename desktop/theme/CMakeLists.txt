cmake_minimum_required(VERSION 3.20)
project(zethropol_theme VERSION 0.1.0 LANGUAGES NONE)

include(GNUInstallDirs)
include(CTest)

install(FILES color-schemes/ZethropolNeonNavy.colors
    DESTINATION "${CMAKE_INSTALL_DATADIR}/color-schemes"
)

install(FILES plasma/desktoptheme/zethropol-neon-navy/metadata.json
    DESTINATION "${CMAKE_INSTALL_DATADIR}/plasma/desktoptheme/zethropol-neon-navy"
)
install(FILES color-schemes/ZethropolNeonNavy.colors
    DESTINATION "${CMAKE_INSTALL_DATADIR}/plasma/desktoptheme/zethropol-neon-navy"
    RENAME colors
)
install(FILES
    plasma/desktoptheme/zethropol-neon-navy/widgets/panel-background.svg
    plasma/desktoptheme/zethropol-neon-navy/widgets/background.svg
    plasma/desktoptheme/zethropol-neon-navy/widgets/button.svg
    plasma/desktoptheme/zethropol-neon-navy/widgets/tasks.svg
    plasma/desktoptheme/zethropol-neon-navy/widgets/lineedit.svg
    DESTINATION "${CMAKE_INSTALL_DATADIR}/plasma/desktoptheme/zethropol-neon-navy/widgets"
)
install(FILES
    plasma/desktoptheme/zethropol-neon-navy/dialogs/background.svg
    DESTINATION "${CMAKE_INSTALL_DATADIR}/plasma/desktoptheme/zethropol-neon-navy/dialogs"
)

install(FILES plasma/look-and-feel/org.zethropol.neonnavy.desktop/metadata.json
    DESTINATION "${CMAKE_INSTALL_DATADIR}/plasma/look-and-feel/org.zethropol.neonnavy.desktop"
)
install(FILES plasma/look-and-feel/org.zethropol.neonnavy.desktop/contents/defaults
    DESTINATION "${CMAKE_INSTALL_DATADIR}/plasma/look-and-feel/org.zethropol.neonnavy.desktop/contents"
)

install(FILES qt6/zethropol-neon-navy.qss
    DESTINATION "${CMAKE_INSTALL_DATADIR}/zethropol/theme"
)

install(FILES kvantum/ZethropolNeonNavy/ZethropolNeonNavy.kvconfig
    DESTINATION "${CMAKE_INSTALL_DATADIR}/Kvantum/ZethropolNeonNavy"
)

install(PROGRAMS scripts/zethropol-apply-theme
    DESTINATION "${CMAKE_INSTALL_BINDIR}"
)

if(BUILD_TESTING)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)

    add_test(
        NAME theme_palette_and_metadata_test
        COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/tests/verify_theme.py" "${CMAKE_CURRENT_SOURCE_DIR}"
    )

    add_test(
        NAME theme_apply_script_dry_run_test
        COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/scripts/zethropol-apply-theme" --dry-run
    )
endif()
