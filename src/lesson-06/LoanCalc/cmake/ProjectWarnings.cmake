# enable_project_warnings(<target>)
#
# Turns on the clang compiler warning flags.
# Kept in its own file so every project in the series can share it.

function(enable_project_warnings target)
    target_compile_options(${target} PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Wshadow
    )
endfunction()