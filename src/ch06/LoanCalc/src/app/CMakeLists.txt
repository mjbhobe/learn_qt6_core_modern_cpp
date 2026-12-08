# app/CMakeLists.txt

qt_add_executable(loancalc
    main.cpp
    schedulereport.h schedulereport.cpp
)

# Brings in Qt6::Core and the core headers too, because both are PUBLIC there
target_link_libraries(loancalc PRIVATE loancalc_core)

target_compile_definitions(loancalc PRIVATE LOANCALC_VERSION="${PROJECT_VERSION}")

enable_project_warnings(loancalc)