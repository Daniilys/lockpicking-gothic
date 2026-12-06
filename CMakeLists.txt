cmake_minimum_required(VERSION 3.16)

project(raylib_game C)

if (POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

find_package(raylib 4.0 QUIET)

if (NOT raylib_FOUND)
    include(FetchContent)
    set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        raylib
        URL https://github.com/raysan5/raylib/archive/refs/tags/5.5.tar.gz
        URL_HASH SHA256=aea98ecf5bc5c5e0b789a76de0083a21a70457050ea4cc2aec7566935f5e258e
    )
    FetchContent_MakeAvailable(raylib)
endif()

add_library(lock_core src/lock_sim.c src/presets.c src/custom_locks.c)
target_include_directories(lock_core PUBLIC src)

if (CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(lock_core PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

add_executable(game src/main.c src/draw.c src/sound.c src/ui.c)
target_link_libraries(game PRIVATE lock_core raylib)
if (CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(game PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

enable_testing()
add_executable(lock_sim_tests tests/test_lock_sim.c)
target_link_libraries(lock_sim_tests PRIVATE lock_core)
if (CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(lock_sim_tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()
add_test(NAME lock_sim_tests COMMAND lock_sim_tests)
