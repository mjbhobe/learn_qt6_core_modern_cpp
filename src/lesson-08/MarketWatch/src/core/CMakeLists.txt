qt_add_library(marketwatch_core STATIC
    quote.h
    quotesource.h quotesource.cpp
    pricebook.h pricebook.cpp
    marketsession.h marketsession.cpp
)

target_include_directories(marketwatch_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(marketwatch_core PUBLIC Qt6::Core)

enable_project_warnings(marketwatch_core)
