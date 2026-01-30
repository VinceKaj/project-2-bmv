cmake_minimum_required(VERSION 3.16)
project(Velox-ML LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Path to velox's bundled deps
list(PREPEND CMAKE_MODULE_PATH "/velox/CMake")

# path to velox's include dirs
include_directories(
    "/velox"
)

# Finding packages
find_package(Boost REQUIRED COMPONENTS context)
find_package(gflags COMPONENTS shared)

# Seting folly linking directory to bundled one
set(FOLLY_INCLUDE_DIR "/usr/local/include")
set(FOLLY_LIBRARY "/velox/deps-download/folly/_build/libfolly.a")


# Static velox libraries
link_directories(
    "/velox/_build/release/lib"
    "/velox/_build/release/velox/vector/tests/utils"
    "/velox/_build/release/velox/tpch/gen/dbgen"
    "/velox/_build/release/velox/exec/tests/utils"
)

# Target
add_executable(query query.cpp tpchQueryLibrary.cpp tpchTableSchema.cpp imdbTableSchema.cpp joinOrderLibrary.cpp JoinablePlanBuilder.cpp planSerialization2.cpp)

# Enable compile flags for ARM - same as in CMakeCache.txt of bundled Folly library
target_compile_options(query PRIVATE -march=armv8-a+crc+crypto -DFOLLY_CFG_NO_COROUTINES)

target_link_libraries(query PRIVATE
    # Velox static libraries #
    velox_exec_test_lib
    velox_vector_test_lib
    velox
    dbgen

    # Folly with dependencies #
    ${FOLLY_LIBRARY}
    Boost::context
    double-conversion
    event
    lzma
    z
    bz2
    zstd
    lz4
    unwind
    snappy

    # Other dependencies #
    duckdb
    thrift
    arrow
    simdjson
    stemmer
    fmt
    crypto
    re2
    glog
    gflags
    gtest
    
    # pthread #
    pthread
)
