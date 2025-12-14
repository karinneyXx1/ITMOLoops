cmake_minimum_required(VERSION 3.14)
project(itmoloops_tests)

enable_testing()
find_package(GTest REQUIRED)

add_executable(parser_tests
    parser_test.cpp
    effects_test.cpp
)

target_link_libraries(parser_tests
    PRIVATE
    GTest::gtest
    GTest::gtest_main
    itmoloops_lib
)

target_include_directories(parser_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/lib
)

include(GoogleTest)
gtest_discover_tests(parser_tests)
