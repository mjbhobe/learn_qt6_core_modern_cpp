cmake_minimum_required(VERSION 3.22)

project(QtCoreLab
    DESCRIPTION "Small programs that show one Qt Core concept each"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.12 REQUIRED COMPONENTS Core)
qt_standard_project_setup()

# add_lab(<name>): builds <name>.cpp into an executable called <name>
function(add_lab name)
    qt_add_executable(${name} ${name}.h ${name}.cpp)
    target_link_libraries(${name} PRIVATE Qt6::Core)
    target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic -Wshadow)
endfunction()

add_lab(lab07_objects)
add_lab(lab08_signals)
