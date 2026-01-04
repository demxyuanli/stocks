cmake_minimum_required(VERSION 3.16)
project(StockAnalysis VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Option to build with GUI (requires Qt)
option(BUILD_GUI "Build with Qt GUI" ON)

# Create directories
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/include)
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/src)

# Include directories
include_directories(include)

# Download and include nlohmann/json for API data parsing
include(FetchContent)
FetchContent_Declare(
    json
    URL https://github.com/nlohmann/json/releases/download/v3.11.2/json.tar.xz
)
FetchContent_MakeAvailable(json)

if(BUILD_GUI)
    # Set Qt root directory for vcpkg
    if(DEFINED ENV{VCPKG_ROOT})
        set(Qt6_DIR "$ENV{VCPKG_ROOT}/installed/x64-windows/Qt6")
        set(Qt6_ROOT "$ENV{VCPKG_ROOT}/installed/x64-windows")
        list(APPEND CMAKE_PREFIX_PATH "$ENV{VCPKG_ROOT}/installed/x64-windows")
    endif()

    # Find Qt (prefer Qt6, fallback to Qt5)
    find_package(Qt6 QUIET COMPONENTS Core Widgets Network Sql Charts)
    if(NOT Qt6_FOUND)
        find_package(Qt5 QUIET COMPONENTS Core Widgets Network Sql Charts)
        if(NOT Qt5_FOUND)
            message(WARNING "Qt5 or Qt6 not found. Building command-line version instead.")
            set(BUILD_GUI OFF)
        else()
            set(QT_VERSION 5)
        endif()
    else()
        set(QT_VERSION 6)
    endif()

    # Try to find Qt WebEngine (optional)
    if(QT_VERSION EQUAL 6)
        find_package(Qt6 QUIET COMPONENTS WebEngine WebEngineWidgets)
        if(Qt6::WebEngineWidgets_FOUND)
            set(QT_WEBENGINE_AVAILABLE ON)
            message(STATUS "Qt6 WebEngine found - web browser support enabled")
        else()
            set(QT_WEBENGINE_AVAILABLE OFF)
            message(STATUS "Qt6 WebEngine not found - using QTextBrowser fallback")
        endif()
    else()
        find_package(Qt5 QUIET COMPONENTS WebEngine WebEngineWidgets)
        if(Qt5::WebEngineWidgets_FOUND)
            set(QT_WEBENGINE_AVAILABLE ON)
            message(STATUS "Qt5 WebEngine found - web browser support enabled")
        else()
            set(QT_WEBENGINE_AVAILABLE OFF)
            message(STATUS "Qt5 WebEngine not found - using QTextBrowser fallback")
        endif()
    endif()

    # Qt specific settings (must be after find_package and before add_executable)
    if(BUILD_GUI)
        set(CMAKE_AUTOMOC ON)
        set(CMAKE_AUTORCC ON)
        set(CMAKE_AUTOUIC ON)
    endif()
endif()

# Add executable with all sources
if(BUILD_GUI)
    add_executable(${PROJECT_NAME}
        src/main.cpp
        src/MainWindow.cpp
        src/StockData.cpp
        src/DatabaseManager.cpp
        src/StockAPIClient.cpp
        src/StockDataFetcher.cpp
        src/KLineChartWidget.cpp
        src/SquareRootAnalysis.cpp
        src/GravityModelAnalysis.cpp
        src/PriceImpactAnalysis.cpp
        src/CandlestickPatternAnalysis.cpp
        src/StockSearchModel.cpp
        src/AnalysisChartWidget.cpp
        src/BacktestEngine.cpp
        src/TechnicalIndicators.cpp
        src/TradingStrategies.cpp
        src/MLPredictor.cpp
        include/MainWindow.h
        include/StockData.h
        include/DatabaseManager.h
        include/StockAPIClient.h
        include/StockDataFetcher.h
        include/KLineChartWidget.h
        include/SquareRootAnalysis.h
        include/GravityModelAnalysis.h
        include/PriceImpactAnalysis.h
        include/CandlestickPatternAnalysis.h
        include/StockSearchModel.h
        include/AnalysisChartWidget.h
        include/BacktestEngine.h
        include/TechnicalIndicators.h
        include/TradingStrategies.h
        include/MLPredictor.h
    )

    # Add compile definition for GUI build
    target_compile_definitions(${PROJECT_NAME} PRIVATE BUILD_GUI)

    if(QT_VERSION EQUAL 6)
        target_link_libraries(${PROJECT_NAME} PRIVATE
            Qt6::Core
            Qt6::Widgets
            Qt6::Network
            Qt6::Sql
            Qt6::Charts
        )
        if(QT_WEBENGINE_AVAILABLE)
            target_link_libraries(${PROJECT_NAME} PRIVATE
                Qt6::WebEngine
                Qt6::WebEngineWidgets
            )
            target_compile_definitions(${PROJECT_NAME} PRIVATE QT_WEBENGINE_AVAILABLE)
        endif()
    else()
        target_link_libraries(${PROJECT_NAME} PRIVATE
            Qt5::Core
            Qt5::Widgets
            Qt5::Network
            Qt5::Sql
            Qt5::Charts
        )
        if(QT_WEBENGINE_AVAILABLE)
            target_link_libraries(${PROJECT_NAME} PRIVATE
                Qt5::WebEngine
                Qt5::WebEngineWidgets
            )
            target_compile_definitions(${PROJECT_NAME} PRIVATE QT_WEBENGINE_AVAILABLE)
        endif()
    endif()

    # Set Qt properties
    set_target_properties(${PROJECT_NAME} PROPERTIES
        WIN32_EXECUTABLE TRUE  # This makes it a GUI app on Windows
    )
else()
    # Command-line version (if Qt not available)
    add_executable(${PROJECT_NAME}
        src/main.cpp
    )
endif()

# Link libraries
target_link_libraries(${PROJECT_NAME} PRIVATE
    nlohmann_json::nlohmann_json
)

# Windows specific libraries
if(WIN32)
    target_link_libraries(${PROJECT_NAME} PRIVATE winhttp)
endif()

# Compiler flags
if(MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE /W4 /permissive-)
else()
    target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Plugin deployment for Windows
if(WIN32 AND BUILD_GUI)
    # Copy Qt plugins after build - use Debug plugins for Debug, Release plugins for Release
    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:${PROJECT_NAME}>/platforms
        COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:${PROJECT_NAME}>/sqldrivers
        # Try Debug plugin first, fallback to Release
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $ENV{VCPKG_ROOT}/installed/x64-windows/debug/Qt6/plugins/platforms/qwindowsd.dll
            $<TARGET_FILE_DIR:${PROJECT_NAME}>/platforms/qwindowsd.dll
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $ENV{VCPKG_ROOT}/installed/x64-windows/Qt6/plugins/platforms/qwindows.dll
            $<TARGET_FILE_DIR:${PROJECT_NAME}>/platforms/qwindows.dll
        # SQL driver - try Debug first, fallback to Release
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $ENV{VCPKG_ROOT}/installed/x64-windows/debug/Qt6/plugins/sqldrivers/qsqlited.dll
            $<TARGET_FILE_DIR:${PROJECT_NAME}>/sqldrivers/qsqlited.dll
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $ENV{VCPKG_ROOT}/installed/x64-windows/Qt6/plugins/sqldrivers/qsqlite.dll
            $<TARGET_FILE_DIR:${PROJECT_NAME}>/sqldrivers/qsqlite.dll
        # Copy SQLite3.dll dependency - try Debug first, fallback to Release
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $ENV{VCPKG_ROOT}/installed/x64-windows/debug/bin/sqlite3.dll
            $<TARGET_FILE_DIR:${PROJECT_NAME}>/sqlite3.dll
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $ENV{VCPKG_ROOT}/installed/x64-windows/bin/sqlite3.dll
            $<TARGET_FILE_DIR:${PROJECT_NAME}>/sqlite3.dll
        COMMENT "Copying Qt plugins and SQLite dependencies to build directory"
    )
endif()

# Install target
install(TARGETS ${PROJECT_NAME}
    DESTINATION bin
)
