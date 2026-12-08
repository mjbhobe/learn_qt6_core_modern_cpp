# loancalc_add_test(<name>)
#
# Builds <name>.cpp into a Qt Test executable linked against the core
# library, and registers it with CTest under the same name.
function(loancalc_add_test name)
    qt_add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE loancalc_core Qt6::Test)
    enable_project_warnings(${name})

    add_test(NAME ${name} COMMAND ${name})

    if(WIN32)
        # Windows finds DLLs through PATH. Qt Creator sets that up when it
        # runs tests; this does the same for ctest in a terminal.
        set_tests_properties(${name} PROPERTIES
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        )
    endif()
endfunction()

loancalc_add_test(tst_money)
loancalc_add_test(tst_amortization)