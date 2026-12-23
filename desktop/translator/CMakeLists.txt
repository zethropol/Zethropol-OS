cmake_minimum_required(VERSION 3.24)
project(zethropol-translator VERSION 0.1.0 LANGUAGES NONE)

include(GNUInstallDirs)

set(ZETHROPOL_PLASMOID_DIR "${CMAKE_INSTALL_DATADIR}/plasma/plasmoids/org.zethropol.plasma.translator")

install(FILES metadata.json DESTINATION "${ZETHROPOL_PLASMOID_DIR}")
install(DIRECTORY contents DESTINATION "${ZETHROPOL_PLASMOID_DIR}")
install(PROGRAMS bin/zethropol-translator-tts DESTINATION "${CMAKE_INSTALL_BINDIR}")
