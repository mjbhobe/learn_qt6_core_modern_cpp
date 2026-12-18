cmake_minimum_required(VERSION 3.22)

project(MarketWatch
    VERSION 0.1.0
    DESCRIPTION "Market data watcher: the engine room of the aggregator"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.12 REQUIRED COMPONENTS Core)
qt_standard_project_setup()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(ProjectWarnings)

add_subdirectory(src/core)
add_subdirectory(src/app)
