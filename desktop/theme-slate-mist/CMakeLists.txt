cmake_minimum_required(VERSION 3.20)
project(zethropol_theme_slate_mist VERSION 0.1.0 LANGUAGES NONE)

include(GNUInstallDirs)
include(CTest)

install(FILES color-schemes/ZethropolSlateMist.colors
    DESTINATION "${CMAKE_INSTALL_DATADIR}/color-schemes"
)

install(FILES plasma/desktoptheme/zethropol-slate-mist/metadata.json
    DESTINATION "${CMAKE_INSTALL_DATADIR}/plasma/desktoptheme/zethropol-slate-mist"
)
install(FILES color-schemes/ZethropolSlateMist.colors
    DESTINATION "${CMAKE_INSTALL_DATADIR}/plasma/desktoptheme/zethropol-slate-mist"
    RENAME colors
)
install(FILES
    plasma/desktoptheme/zethropol-slate-mist/widgets/panel-background.svg
    plasma/desktoptheme/zethropol-slate-mist/widgets/background.svg
    plasma/desktoptheme/zethropol-slate-mist/widgets/button.svg
    plasma/desktoptheme/zethropol-slate-mist/widgets/tasks.svg
    plasma/desktoptheme/zethropol-slate-mist/widgets/lineedit.svg
    DESTINATION "${CMAKE_INSTALL_DATADIR}/plasma/desktoptheme/zethropol-slate-mist/widgets"
)
install(FILES
    plasma/desktoptheme/zethropol-slate-mist/dialogs/background.svg
    DESTINATION "${CMAKE_INSTALL_DATADIR}/plasma/desktoptheme/zethropol-slate-mist/dialogs"
)

install(FILES plasma/look-and-feel/org.zethropol.slatemist.desktop/metadata.json
    DESTINATION "${CMAKE_INSTALL_DATADIR}/plasma/look-and-feel/org.zethropol.slatemist.desktop"
)
install(FILES plasma/look-and-feel/org.zethropol.slatemist.desktop/contents/defaults
    DESTINATION "${CMAKE_INSTALL_DATADIR}/plasma/look-and-feel/org.zethropol.slatemist.desktop/contents"
)
install(FILES plasma/look-and-feel/org.zethropol.slatemist.desktop/contents/splash/Splash.qml
    DESTINATION "${CMAKE_INSTALL_DATADIR}/plasma/look-and-feel/org.zethropol.slatemist.desktop/contents/splash"
)
install(FILES assets/Zethropol-splash.png
    DESTINATION "${CMAKE_INSTALL_DATADIR}/plasma/look-and-feel/org.zethropol.slatemist.desktop/contents/splash/images"
)

# Plasma 6 Wallpaper Packages (Zethropol Slate Mist collection — 3 wallpapers; Harbor is default)
install(FILES wallpapers/ZethropolSlateHarbor/metadata.json
    DESTINATION "${CMAKE_INSTALL_DATADIR}/wallpapers/ZethropolSlateHarbor"
)
install(FILES assets/wallpapers/zethropol-slate-harbor.jpg
    DESTINATION "${CMAKE_INSTALL_DATADIR}/wallpapers/ZethropolSlateHarbor/contents/images"
    RENAME 1920x1080.jpg
)

install(FILES wallpapers/ZethropolSlateMist/metadata.json
    DESTINATION "${CMAKE_INSTALL_DATADIR}/wallpapers/ZethropolSlateMist"
)
install(FILES assets/wallpapers/zethropol-slate-mist.jpg
    DESTINATION "${CMAKE_INSTALL_DATADIR}/wallpapers/ZethropolSlateMist/contents/images"
    RENAME 1920x1080.jpg
)

install(FILES wallpapers/ZethropolSlateFjord/metadata.json
    DESTINATION "${CMAKE_INSTALL_DATADIR}/wallpapers/ZethropolSlateFjord"
)
install(FILES assets/wallpapers/zethropol-slate-fjord.jpg
    DESTINATION "${CMAKE_INSTALL_DATADIR}/wallpapers/ZethropolSlateFjord/contents/images"
    RENAME 1920x1080.jpg
)

install(FILES qt6/zethropol-slate-mist.qss
    DESTINATION "${CMAKE_INSTALL_DATADIR}/zethropol/theme-slate-mist"
)

install(FILES kvantum/ZethropolSlateMist/ZethropolSlateMist.kvconfig
    DESTINATION "${CMAKE_INSTALL_DATADIR}/Kvantum/ZethropolSlateMist"
)

install(DIRECTORY icons/zethropol-slate-mist-icons
    DESTINATION "${CMAKE_INSTALL_DATADIR}/icons"
)

install(PROGRAMS scripts/zethropol-apply-slate-mist-theme
    DESTINATION "${CMAKE_INSTALL_BINDIR}"
)

if(BUILD_TESTING)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)

    add_test(
        NAME slate_mist_theme_palette_and_metadata_test
        COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/tests/verify_slate_mist_theme.py" "${CMAKE_CURRENT_SOURCE_DIR}"
    )

    add_test(
        NAME slate_mist_theme_apply_script_dry_run_test
        COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/scripts/zethropol-apply-slate-mist-theme" --dry-run
    )
endif()
