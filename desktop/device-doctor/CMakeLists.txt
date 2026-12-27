cmake_minimum_required(VERSION 3.16)
project(zethropol_device_doctor LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick)

qt_add_executable(zethropol-device-doctor
    src/main.cpp
    src/DeviceDoctorEngine.cpp
    src/DeviceDoctorEngine.h
)

qt_add_qml_module(zethropol-device-doctor
    URI Zethropol.DeviceDoctor
    VERSION 1.0
    QML_FILES
        qml/Main.qml
)

qt_add_resources(zethropol-device-doctor "device_doctor_icons"
    PREFIX "/icons"
    BASE "data"
    FILES
        data/zethropol-device-doctor.png
)

target_link_libraries(zethropol-device-doctor PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
)

install(TARGETS zethropol-device-doctor RUNTIME DESTINATION bin)
install(FILES data/zethropol-device-doctor.desktop DESTINATION share/applications)
install(FILES data/zethropol-device-doctor.png DESTINATION share/icons/hicolor/256x256/apps)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(device_doctor_engine_test
        tests/DeviceDoctorEngineTest.cpp
        src/DeviceDoctorEngine.cpp
        src/DeviceDoctorEngine.h
    )
    target_include_directories(device_doctor_engine_test PRIVATE src)
    target_link_libraries(device_doctor_engine_test PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME device_doctor_engine_test COMMAND device_doctor_engine_test)
endif()
