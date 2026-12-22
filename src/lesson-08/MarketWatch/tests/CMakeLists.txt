function(marketwatch_add_test name)
    qt_add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE marketwatch_core Qt6::Test)
    enable_project_warnings(${name})

    add_test(NAME ${name} COMMAND ${name})

    if(WIN32)
        set_tests_properties(${name} PROPERTIES
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        )
    endif()
endfunction()

marketwatch_add_test(tst_marketsession)