cmake_minimum_required(VERSION 3.16)

project(SmartHomeIoT VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network Sql Test)

# Shared common library (protocol, domain types, utilities)
add_library(SmartHomeCommon STATIC
    src/common/AppInfo.h
    src/common/DeviceTypes.h
    src/common/DeviceTypes.cpp
    src/common/ProtocolMessage.h
    src/common/ProtocolMessage.cpp
)
set_target_properties(SmartHomeCommon PROPERTIES LINKER_LANGUAGE CXX)
target_include_directories(SmartHomeCommon PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_link_libraries(SmartHomeCommon PUBLIC
    Qt6::Core
    Qt6::Network
)

# Target 1: Desktop Monitoring & Control Client
qt_add_executable(SmartHomeClient
    MANUAL_FINALIZATION
    src/main.cpp
    src/storage/DatabaseManager.h
    src/storage/DatabaseManager.cpp
    src/storage/AsyncStorageWorker.h
    src/storage/AsyncStorageWorker.cpp
    src/comm/ICommAdapter.h
    src/comm/TcpCommServer.h
    src/comm/TcpCommServer.cpp
    src/core/SmartHomeController.h
    src/core/SmartHomeController.cpp
    src/core/DeviceTableModel.h
    src/core/DeviceTableModel.cpp
    src/core/AlertTableModel.h
    src/core/AlertTableModel.cpp
    src/core/CommLogTableModel.h
    src/core/CommLogTableModel.cpp
    src/ui/Theme.h
    src/ui/StatusIndicator.h
    src/ui/StatusIndicator.cpp
    src/ui/TrendChartWidget.h
    src/ui/TrendChartWidget.cpp
    src/ui/BarChartWidget.h
    src/ui/BarChartWidget.cpp
    src/ui/DashboardPage.h
    src/ui/DashboardPage.cpp
    src/ui/DeviceControlPage.h
    src/ui/DeviceControlPage.cpp
    src/ui/SceneRulePage.h
    src/ui/SceneRulePage.cpp
    src/ui/AnalyticsPage.h
    src/ui/AnalyticsPage.cpp
    src/ui/SecurityAlertPage.h
    src/ui/SecurityAlertPage.cpp
    src/ui/CommLogPage.h
    src/ui/CommLogPage.cpp
    src/ui/MainWindow.h
    src/ui/MainWindow.cpp
)
target_include_directories(SmartHomeClient PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_link_libraries(SmartHomeClient PRIVATE
    SmartHomeCommon
    Qt6::Widgets
    Qt6::Network
    Qt6::Sql
)
set_target_properties(SmartHomeClient PROPERTIES
    WIN32_EXECUTABLE TRUE
)
qt_finalize_executable(SmartHomeClient)

# Target 2: Standalone IoT Device Simulator & Visual Debugger
qt_add_executable(SmartHomeSimulator
    MANUAL_FINALIZATION
    src/simulator/sim_main.cpp
    src/simulator/VirtualDevice.h
    src/simulator/VirtualDevice.cpp
    src/simulator/SimulatorEngine.h
    src/simulator/SimulatorEngine.cpp
    src/simulator/SimulatorWindow.h
    src/simulator/SimulatorWindow.cpp
)
target_include_directories(SmartHomeSimulator PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_link_libraries(SmartHomeSimulator PRIVATE
    SmartHomeCommon
    Qt6::Widgets
    Qt6::Network
)
set_target_properties(SmartHomeSimulator PROPERTIES
    WIN32_EXECUTABLE TRUE
)
qt_finalize_executable(SmartHomeSimulator)

# Target 3: Automated Integration Tests (T01 - T08)
enable_testing()
add_executable(SmartHomeTests
    tests/IntegrationTests.cpp
    src/storage/DatabaseManager.h
    src/storage/DatabaseManager.cpp
    src/storage/AsyncStorageWorker.h
    src/storage/AsyncStorageWorker.cpp
    src/comm/ICommAdapter.h
    src/comm/TcpCommServer.h
    src/comm/TcpCommServer.cpp
    src/core/SmartHomeController.h
    src/core/SmartHomeController.cpp
    src/simulator/VirtualDevice.h
    src/simulator/VirtualDevice.cpp
    src/simulator/SimulatorEngine.h
    src/simulator/SimulatorEngine.cpp
)
target_include_directories(SmartHomeTests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_link_libraries(SmartHomeTests PRIVATE
    SmartHomeCommon
    Qt6::Test
    Qt6::Network
    Qt6::Sql
)
add_test(NAME SmartHomeIntegrationTests COMMAND SmartHomeTests)
