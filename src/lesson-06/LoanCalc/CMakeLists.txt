cmake_minimum_required(VERSION 3.22)

project(LoanCalc
    VERSION 0.3.0
    DESCRIPTION "Loan repayment schedule calculator"
    LANGUAGES CXX
)

# C++23, with no compiler-specific extensions
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(LOANCALC_BUILD_TESTS "Build the LoanCalc unit tests" ON)

# Every Qt module the project uses, listed once
find_package(Qt6 6.12 REQUIRED COMPONENTS Core Test)
qt_standard_project_setup()

# Make our own CMake modules available to include()
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(ProjectWarnings)

add_subdirectory(src/core)
add_subdirectory(src/app)
add_subdirectory(tests)



# if(LOANCALC_BUILD_TESTS)
#     enable_testing()
#     add_subdirectory(tests)
# endif()
