cmake_minimum_required(VERSION 3.10)

project(nes)

find_package(SDL2 CONFIG REQUIRED)
include_directories(${SDL2_INCLUDE_DIRS})

set(NES_DIRS "../..")

file(GLOB_RECURSE SRCS
        ${NES_DIRS}/src/*.c
        port/*.c
        main.c
)
list(APPEND INCS 
        ${NES_DIRS}/inc
        port
)
include_directories(${INCS})

add_executable(${PROJECT_NAME} ${SRCS})
target_link_libraries(${PROJECT_NAME}
        PRIVATE SDL2::SDL2
)

add_executable(nes-perf EXCLUDE_FROM_ALL ${SRCS})
target_compile_definitions(nes-perf PRIVATE NES_SDL_PERF=1)
if(MSVC)
    target_compile_options(nes-perf PRIVATE /utf-8)
endif()
target_link_libraries(nes-perf PRIVATE SDL2::SDL2)
