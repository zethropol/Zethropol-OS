cmake_minimum_required(VERSION 3.16)
project(zethropol_pet_care VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick)

qt_add_executable(zethropol-pet-care
    src/main.cpp
    src/PetCareEngine.cpp
    src/PetCareEngine.h
)

qt_add_qml_module(zethropol-pet-care
    URI Zethropol.PetCare
    VERSION 1.0
    QML_FILES
        qml/Main.qml
)

qt_add_resources(zethropol-pet-care "pet_care_icons"
    PREFIX "/icons"
    BASE "data"
    FILES
        data/zethropol-pet-care.png
)

target_link_libraries(zethropol-pet-care PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
)

install(TARGETS zethropol-pet-care RUNTIME DESTINATION bin)
install(FILES data/zethropol-pet-care.desktop DESTINATION share/applications)
install(FILES data/zethropol-pet-care.png DESTINATION share/icons/hicolor/256x256/apps)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(pet_care_engine_test
        tests/PetCareEngineTest.cpp
        src/PetCareEngine.cpp
        src/PetCareEngine.h
    )
    target_include_directories(pet_care_engine_test PRIVATE src)
    target_link_libraries(pet_care_engine_test PRIVATE Qt6::Core Qt6::Gui Qt6::Test)
    add_test(NAME pet_care_engine_test COMMAND pet_care_engine_test)
endif()
