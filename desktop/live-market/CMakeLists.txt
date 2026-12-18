cmake_minimum_required(VERSION 3.22)
project(zethropol-live-market VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 Network Sql)
find_package(OpenSSL REQUIRED COMPONENTS Crypto)
find_package(SQLite3 REQUIRED)
find_package(KF6Wallet QUIET)
find_package(KF6Notifications QUIET)
qt_standard_project_setup(REQUIRES 6.5)

add_library(zethropol_live_market_core STATIC
    src/MarketTypes.h
    src/ISecretStore.h
    src/KWalletSecretStore.h
    src/KWalletSecretStore.cpp
    src/AlertEngine.h
    src/AlertEngine.cpp
    src/InstrumentCatalog.h
    src/InstrumentCatalog.cpp
    src/NewsAndCalendarEngine.h
    src/NewsAndCalendarEngine.cpp
    src/BackupManager.h
    src/BackupManager.cpp
    src/IMarketProvider.h
    src/Providers.h
    src/Providers.cpp
    src/ProviderManager.h
    src/ProviderManager.cpp
    src/MarketStore.h
    src/MarketStore.cpp
    src/IndicatorEngine.h
    src/IndicatorEngine.cpp
    src/MarketEngine.h
    src/MarketEngine.cpp
    src/MarketModel.h
    src/MarketModel.cpp
    src/FinancialChartItem.h
    src/FinancialChartItem.cpp
)

target_include_directories(zethropol_live_market_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(zethropol_live_market_core PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::Network
    Qt6::Sql
    OpenSSL::Crypto
    SQLite3::SQLite3
)

if(KF6Wallet_FOUND)
    target_compile_definitions(zethropol_live_market_core PUBLIC ZETHROPOL_HAS_KWALLET=1)
    target_link_libraries(zethropol_live_market_core PUBLIC KF6::Wallet)
endif()

if(KF6Notifications_FOUND)
    target_compile_definitions(zethropol_live_market_core PUBLIC ZETHROPOL_HAS_KNOTIFICATIONS=1)
    target_link_libraries(zethropol_live_market_core PUBLIC KF6::Notifications)
endif()

qt_add_executable(zethropol-live-market
    src/main.cpp
)

set_source_files_properties(qml/MarketTheme.qml PROPERTIES
    QT_QML_SINGLETON_TYPE TRUE
    QT_RESOURCE_ALIAS MarketTheme.qml
)
set_source_files_properties(qml/DashboardPanel.qml PROPERTIES QT_RESOURCE_ALIAS DashboardPanel.qml)
set_source_files_properties(qml/Main.qml PROPERTIES QT_RESOURCE_ALIAS Main.qml)

qt_add_qml_module(zethropol-live-market
    URI Zethropol.LiveMarket
    VERSION 1.0
    QML_FILES
        qml/MarketTheme.qml
        qml/DashboardPanel.qml
        qml/Main.qml
)

target_link_libraries(zethropol-live-market PRIVATE
    zethropol_live_market_core
    Qt6::QuickControls2
)

qt_add_resources(zethropol-live-market "live_market_icons"
    PREFIX "/live-market"
    FILES
        data/zethropol-live-market.png
        data/zethropol-live-market-256.png
)

include(GNUInstallDirs)
install(TARGETS zethropol-live-market RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES data/org.zethropol.livemarket.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/zethropol-live-market-256.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps RENAME zethropol-live-market.png)
install(FILES data/zethropol-live-market.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/512x512/apps RENAME zethropol-live-market.png)

option(BUILD_TESTING "Build Live Market unit and QML smoke tests" ON)
if(BUILD_TESTING)
    enable_testing()
    find_package(Qt6 REQUIRED COMPONENTS Test)

    add_executable(live_market_core_test tests/MarketCoreTest.cpp)
    target_link_libraries(live_market_core_test PRIVATE zethropol_live_market_core Qt6::Test)
    add_test(NAME live_market_core_test COMMAND live_market_core_test)

    add_executable(live_market_qml_smoke_test tests/MarketQmlSmokeTest.cpp)
    qt_add_qml_module(live_market_qml_smoke_test
        URI Zethropol.LiveMarket
        VERSION 1.0
        OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/smoke_qml/Zethropol/LiveMarket
        QML_FILES
            qml/MarketTheme.qml
            qml/DashboardPanel.qml
            qml/Main.qml
    )
    qt_add_resources(live_market_qml_smoke_test "live_market_smoke_icons"
        PREFIX "/live-market"
        FILES
            data/zethropol-live-market.png
    )
    target_link_libraries(live_market_qml_smoke_test PRIVATE
        zethropol_live_market_core
        Qt6::QuickControls2
        Qt6::Test
    )
    add_test(NAME live_market_qml_smoke_test COMMAND live_market_qml_smoke_test)
endif()
