# src/core/CMakeLists.txt

qt_add_library(loancalc_core STATIC
    money.h money.cpp
    amortization.h amortization.cpp
    cliargs.h cliargs.cpp
)

# Anyone who links loancalc_core can #include "amortization.h" and friends
target_include_directories(loancalc_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

# PUBLIC: our headers include <QDate> and <QStringList>, so whoever
# includes them needs Qt Core too
target_link_libraries(loancalc_core PUBLIC Qt6::Core)

# this is our CMake helper
enable_project_warnings(loancalc_core)