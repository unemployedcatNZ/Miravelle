cmake_minimum_required(VERSION 3.25)

project(Miravelle VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Put every executable in one folder: build/<preset>/bin
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

include(cmake/MiravelleOptions.cmake)

add_subdirectory(shared)   # code used by both client and server
add_subdirectory(engine)   # our custom engine (window, rendering, input)
add_subdirectory(client)   # the game players download
add_subdirectory(server)   # the authoritative world server

enable_testing()
add_subdirectory(tests)    # automated tests (run: build/<preset>/bin/miravelle_tests.exe)
