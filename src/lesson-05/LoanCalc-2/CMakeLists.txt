cmake_minimum_required(VERSION 3.21)

project(LoanCalc5
    VERSION 0.2.0
    DESCRIPTION "Loan repayment schedule calculator with cmdline args"
    LANGUAGES CXX
)

# C++23, with no compiler-specific extensions
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.12 REQUIRED COMPONENTS Core)
qt_standard_project_setup()

qt_add_executable(loancalc
    main.cpp
    money.h money.cpp
    amortization.h amortization.cpp
    schedulereport.h schedulereport.cpp
    cliargs.h cliargs.cpp
)

target_link_libraries(loancalc PRIVATE Qt6::Core)

# Pass the project version into the code as a string literal
target_compile_definitions(loancalc PRIVATE LOANCALC_VERSION="${PROJECT_VERSION}")

# Turn on the warnings an experienced reviewer would want
target_compile_options(loancalc PRIVATE -Wall -Wextra -Wpedantic)
