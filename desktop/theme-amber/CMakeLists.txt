cmake_minimum_required(VERSION 3.20)
project(zethropol_theme_amber VERSION 0.1.0 LANGUAGES NONE)

include(GNUInstallDirs)
include(CTest)

install(FILES color-schemes/ZethropolAmberNight.colors
    DESTINATION "${CMAKE_INSTALL_DATADIR}/color-schemes"
)

install(FILES plasma/desktoptheme/zethropol-amber-night/metadata.json
    DESTINATION "${CMAKE_INSTALL_DATADIR}/plasma/desktoptheme/zethropol-amber-night"
)
install(FILES color-schemes/ZethropolAmberNight.colors
    DESTINATION "${CMAKE_INSTALL_DATADIR}/plasma/desktoptheme/zethropol-amber-night"
    RENAME colors
)
install(FILES
    plasma/desktoptheme/zethropol-amber-night/widgets/panel-background.svg
    plasma/desktoptheme/zethropol-amber-night/widgets/background.svg
    plasma/desktoptheme/zethropol-amber-night/widgets/button.svg
    plasma/desktoptheme/zethropol-amber-night/widgets/tasks.svg
    plasma/desktoptheme/zethropol-amber-night/widgets/lineedit.svg
    DESTINATION "${CMAKE_INSTALL_DATADIR}/plasma/desktoptheme/zethropol-amber-night/widgets"
)
install(FILES
    plasma/desktoptheme/zethropol-amber-night/dialogs/background.svg
    DESTINATION "${CMAKE_INSTALL_DATADIR}/plasma/desktoptheme/zethropol-amber-night/dialogs"
)

install(FILES plasma/look-and-feel/org.zethropol.ambernight.desktop/metadata.json
    DESTINATION "${CMAKE_INSTALL_DATADIR}/plasma/look-and-feel/org.zethropol.ambernight.desktop"
)
install(FILES plasma/look-and-feel/org.zethropol.ambernight.desktop/contents/defaults
    DESTINATION "${CMAKE_INSTALL_DATADIR}/plasma/look-and-feel/org.zethropol.ambernight.desktop/contents"
)
install(FILES plasma/look-and-feel/org.zethropol.ambernight.desktop/contents/splash/Splash.qml
    DESTINATION "${CMAKE_INSTALL_DATADIR}/plasma/look-and-feel/org.zethropol.ambernight.desktop/contents/splash"
)
install(FILES assets/Zethropol-splash.png
    DESTINATION "${CMAKE_INSTALL_DATADIR}/plasma/look-and-feel/org.zethropol.ambernight.desktop/contents/splash/images"
)

# Plasma 6 Wallpaper Packages (Zethropol Amber Night collection — 3 wallpapers)
install(FILES wallpapers/ZethropolAmberNight/metadata.json
    DESTINATION "${CMAKE_INSTALL_DATADIR}/wallpapers/ZethropolAmberNight"
)
install(FILES assets/wallpapers/zethropol-amber-night.jpg
    DESTINATION "${CMAKE_INSTALL_DATADIR}/wallpapers/ZethropolAmberNight/contents/images"
    RENAME 1920x1080.jpg
)

install(FILES wallpapers/ZethropolAmberCitadel/metadata.json
    DESTINATION "${CMAKE_INSTALL_DATADIR}/wallpapers/ZethropolAmberCitadel"
)
install(FILES assets/wallpapers/zethropol-amber-citadel.jpg
    DESTINATION "${CMAKE_INSTALL_DATADIR}/wallpapers/ZethropolAmberCitadel/contents/images"
    RENAME 1920x1080.jpg
)

install(FILES wallpapers/ZethropolAmberHarbor/metadata.json
    DESTINATION "${CMAKE_INSTALL_DATADIR}/wallpapers/ZethropolAmberHarbor"
)
install(FILES assets/wallpapers/zethropol-amber-harbor.jpg
    DESTINATION "${CMAKE_INSTALL_DATADIR}/wallpapers/ZethropolAmberHarbor/contents/images"
    RENAME 1920x1080.jpg
)

install(FILES qt6/zethropol-amber-night.qss
    DESTINATION "${CMAKE_INSTALL_DATADIR}/zethropol/theme-amber"
)

install(FILES kvantum/ZethropolAmberNight/ZethropolAmberNight.kvconfig
    DESTINATION "${CMAKE_INSTALL_DATADIR}/Kvantum/ZethropolAmberNight"
)

install(DIRECTORY icons/zethropol-amber-icons
    DESTINATION "${CMAKE_INSTALL_DATADIR}/icons"
)

install(PROGRAMS scripts/zethropol-apply-amber-theme
    DESTINATION "${CMAKE_INSTALL_BINDIR}"
)

if(BUILD_TESTING)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)

    add_test(
        NAME amber_theme_palette_and_metadata_test
        COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/tests/verify_amber_theme.py" "${CMAKE_CURRENT_SOURCE_DIR}"
    )

    add_test(
        NAME amber_theme_apply_script_dry_run_test
        COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/scripts/zethropol-apply-amber-theme" --dry-run
    )
endif()
