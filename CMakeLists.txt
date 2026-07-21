cmake_minimum_required(VERSION 3.15)
project(concurrent_memory_allocator VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Library Source Files
set(CMA_SOURCES
    src/ConcurrentAllocator.cpp
)

set(CMA_HEADERS
    include/ConcurrentAllocator.hpp
    include/StlAllocator.hpp
)

# Core Static Library
add_library(concurrent_allocator STATIC ${CMA_SOURCES} ${CMA_HEADERS})

target_include_directories(concurrent_allocator
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

# Threading Library Dependency
find_package(Threads REQUIRED)
target_link_libraries(concurrent_allocator PUBLIC Threads::Threads)

# Compiler Warning Flags
if(MSVC)
    target_compile_options(concurrent_allocator PRIVATE /W4)
else()
    target_compile_options(concurrent_allocator PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Target Alias
add_library(cma::concurrent_allocator ALIAS concurrent_allocator)

# Unit Testing & Benchmarks Option
option(CMA_BUILD_TESTS "Build unit tests and benchmarks" ON)

if(CMA_BUILD_TESTS)
    enable_testing()

    # Unit Test Target
    add_executable(allocator_tests tests/unit_tests.cpp)
    target_link_libraries(allocator_tests PRIVATE cma::concurrent_allocator)
    add_test(NAME AllocatorUnitTests COMMAND allocator_tests)

    # Benchmark Target
    add_executable(allocator_benchmarks tests/benchmark.cpp)
    target_link_libraries(allocator_benchmarks PRIVATE cma::concurrent_allocator)
endif()
