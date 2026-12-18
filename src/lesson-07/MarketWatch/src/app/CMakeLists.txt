qt_add_executable(marketwatch
    main.cpp
)

target_link_libraries(marketwatch PRIVATE marketwatch_core)
target_compile_definitions(marketwatch PRIVATE MARKETWATCH_VERSION="${PROJECT_VERSION}")

enable_project_warnings(marketwatch)
