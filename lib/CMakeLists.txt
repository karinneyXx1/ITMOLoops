add_library(itmoloops_lib
    parser.cpp
    effects.cpp
    synth.cpp
    render.cpp
)

target_include_directories(itmoloops_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
