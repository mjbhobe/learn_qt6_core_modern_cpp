cmake_minimum_required(VERSION 3.21)

project(EnvCheck VERSION 1.0.0 LANGUAGES CXX)

# C++23, with no compiler-specific extensions
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.12 REQUIRED COMPONENTS Core)
qt_standard_project_setup()

qt_add_executable(EnvCheck
    main.cpp
    envreport.h
    envreport.cpp
)

target_link_libraries(EnvCheck PRIVATE Qt6::Core)
