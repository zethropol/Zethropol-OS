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

# Plasma 6 Look-and-Feel (Global Theme, Splash, Logout, Default 64px Layout)
install(FILES plasma/look-and-feel/org.zethropol.neonnavy.desktop/metadata.json
    DESTINATION "${CMAKE_INSTALL_DATADIR}/plasma/look-and-feel/org.zethropol.neonnavy.desktop"
)
install(FILES plasma/look-and-feel/org.zethropol.neonnavy.desktop/contents/defaults
    DESTINATION "${CMAKE_INSTALL_DATADIR}/plasma/look-and-feel/org.zethropol.neonnavy.desktop/contents"
)
install(FILES plasma/look-and-feel/org.zethropol.neonnavy.desktop/contents/splash/Splash.qml
    DESTINATION "${CMAKE_INSTALL_DATADIR}/plasma/look-and-feel/org.zethropol.neonnavy.desktop/contents/splash"
)
install(FILES assets/Zethropol-splash.png
    DESTINATION "${CMAKE_INSTALL_DATADIR}/plasma/look-and-feel/org.zethropol.neonnavy.desktop/contents/splash/images"
)
install(FILES plasma/look-and-feel/org.zethropol.neonnavy.desktop/contents/logout/Logout.qml
    DESTINATION "${CMAKE_INSTALL_DATADIR}/plasma/look-and-feel/org.zethropol.neonnavy.desktop/contents/logout"
)
install(FILES plasma/look-and-feel/org.zethropol.neonnavy.desktop/contents/layouts/org.kde.plasma.desktop-layout.js
    DESTINATION "${CMAKE_INSTALL_DATADIR}/plasma/look-and-feel/org.zethropol.neonnavy.desktop/contents/layouts"
)

# Plasma 6 Wallpaper Packages (Zethropol Neon Navy collection)
install(FILES wallpapers/ZethropolNeonNavy/metadata.json
    DESTINATION "${CMAKE_INSTALL_DATADIR}/wallpapers/ZethropolNeonNavy"
)
install(FILES assets/zethropol-wp.png
    DESTINATION "${CMAKE_INSTALL_DATADIR}/wallpapers/ZethropolNeonNavy/contents/images"
    RENAME 1920x1080.png
)
install(FILES wallpapers/ZethropolWaterfallSunset/metadata.json
    DESTINATION "${CMAKE_INSTALL_DATADIR}/wallpapers/ZethropolWaterfallSunset"
)
install(FILES assets/wallpapers/zethropol-waterfall-sunset.png
    DESTINATION "${CMAKE_INSTALL_DATADIR}/wallpapers/ZethropolWaterfallSunset/contents/images"
    RENAME 1920x1080.png
)
install(FILES wallpapers/ZethropolUtopiaSunset/metadata.json
    DESTINATION "${CMAKE_INSTALL_DATADIR}/wallpapers/ZethropolUtopiaSunset"
)
install(FILES assets/wallpapers/zethropol-utopia-sunset.png
    DESTINATION "${CMAKE_INSTALL_DATADIR}/wallpapers/ZethropolUtopiaSunset/contents/images"
    RENAME 1920x1080.png
)

# Embedded branding assets & Start Logo icon (ZCI.png)
install(FILES
    assets/ZCI.png
    assets/zethropol-wp.png
    assets/Zethropol-splash.png
    DESTINATION "${CMAKE_INSTALL_DATADIR}/zethropol/theme/assets"
)
install(FILES
    assets/wallpapers/zethropol-twilight-city.png
    assets/wallpapers/zethropol-waterfall-sunset.png
    assets/wallpapers/zethropol-utopia-sunset.png
    DESTINATION "${CMAKE_INSTALL_DATADIR}/zethropol/theme/assets/wallpapers"
)
install(FILES assets/ZCI.png
    DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps"
    RENAME zethropol-start.png
)

install(FILES qt6/zethropol-neon-navy.qss
    DESTINATION "${CMAKE_INSTALL_DATADIR}/zethropol/theme"
)

install(FILES kvantum/ZethropolNeonNavy/ZethropolNeonNavy.kvconfig
    DESTINATION "${CMAKE_INSTALL_DATADIR}/Kvantum/ZethropolNeonNavy"
)

# Zethropol OS Sound Theme (Zethropol-Gate login chime) & system-wide Plasma login sound default
install(FILES sounds/zethropol/index.theme
    DESTINATION "${CMAKE_INSTALL_DATADIR}/sounds/zethropol"
)
install(FILES sounds/zethropol/stereo/desktop-login.oga
    DESTINATION "${CMAKE_INSTALL_DATADIR}/sounds/zethropol/stereo"
)
install(FILES xdg/plasma_workspace.notifyrc
    DESTINATION "/etc/xdg"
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
