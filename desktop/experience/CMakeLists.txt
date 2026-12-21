cmake_minimum_required(VERSION 3.24)
project(zethropol-experience VERSION 0.1.0 LANGUAGES NONE)

include(GNUInstallDirs)

install(
    DIRECTORY zethropol_desktop_experience
    DESTINATION "${CMAKE_INSTALL_DATADIR}/zethropol-experience"
)

install(
    PROGRAMS bin/zethropol-desktop-experience
    DESTINATION "${CMAKE_INSTALL_BINDIR}"
)
