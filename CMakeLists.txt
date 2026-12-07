cmake_minimum_required(VERSION 4.3)
project(order_book)

set(CMAKE_CXX_STANDARD 23)

# Debug builds: libstdc++ checks iterators, bounds and dereferences of end().
# Must come before FetchContent so GoogleTest is built the same way.
if (CMAKE_BUILD_TYPE STREQUAL "Debug")
    add_compile_definitions(_GLIBCXX_DEBUG)
endif()

# --- GoogleTest ---
include(FetchContent)
FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG v1.17.0
)
FetchContent_MakeAvailable(googletest)

# --- the order book itself ---
add_library(orderbook_lib src/OrderBook.cpp src/Orders.cpp)
target_include_directories(orderbook_lib PUBLIC src)

add_executable(order_book src/main.cpp)
target_link_libraries(order_book PRIVATE orderbook_lib)

# --- tests ---
enable_testing()
add_executable(tests tests/OrderBookTests.cpp)
target_link_libraries(tests PRIVATE orderbook_lib GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(tests)

# --- bench ---
add_executable(bench_orderbook bench/OrderBookBench.cpp
        bench/OrderBookBench.cpp
        bench/Stats.h
)
target_link_libraries(bench_orderbook PRIVATE orderbook_lib)