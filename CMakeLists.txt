cmake_minimum_required(VERSION 3.20)
project(ahci_simulator VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(AHCI_ENABLE_WARNINGS "Enable strict compiler warnings" ON)

add_library(ahci_core
    src/algorithms.cpp
    src/baselines.cpp
    src/event_stream.cpp
    src/metrics.cpp
    src/simulator.cpp
    src/traffic.cpp
)
target_include_directories(ahci_core PUBLIC include)

if(AHCI_ENABLE_WARNINGS)
    if(MSVC)
        target_compile_options(ahci_core PRIVATE /W4 /permissive-)
    else()
        target_compile_options(ahci_core PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
    endif()
endif()

add_executable(ahci_sim src/main.cpp)
target_link_libraries(ahci_sim PRIVATE ahci_core)

add_executable(ahci_conformance src/conformance.cpp)
target_link_libraries(ahci_conformance PRIVATE ahci_core)

enable_testing()
add_executable(ahci_tests tests/test_main.cpp)
target_link_libraries(ahci_tests PRIVATE ahci_core)
add_test(NAME ahci_tests COMMAND ahci_tests)
add_test(NAME ahci_conformance COMMAND ahci_conformance)

find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(
        NAME ahci_event_stream
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_event_stream.py
                $<TARGET_FILE:ahci_sim>
    )
endif()
