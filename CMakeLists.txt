cmake_minimum_required(VERSION 3.14)
project(vibra_mini VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED True)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(MSVC)
    # TODO: fix warnings
    # set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /W4 /WX")
else()
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Werror -Wextra -pedantic -fno-strict-aliasing")
endif()
include_directories(${CMAKE_SOURCE_DIR}/lib)

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    if(MSVC)
        set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /Od /Zi")
    else()
        set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O0 -g")
    endif()
else()
    if(MSVC)
        set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /O2")
    else()
        set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O2")
    endif()
endif()

# build verbose output
# set(CMAKE_VERBOSE_MAKEFILE ON)

# enable profiling
option(ENABLE_PROFILING "Enable profiling with -pg flag" OFF)
if(ENABLE_PROFILING)
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -pg")
endif()

include(CTest)
include(CheckIncludeFileCXX)

if(UNIX)
    find_package(CURL REQUIRED)
else()
    find_package(CURL QUIET)
endif()

check_include_file_cxx("json-c/json.h" VIBRA_HAVE_JSON_C_HEADER)
if(VIBRA_HAVE_JSON_C_HEADER)
    find_library(JSON_C_LIBRARY NAMES json-c)
endif()
if(UNIX AND (NOT VIBRA_HAVE_JSON_C_HEADER OR NOT JSON_C_LIBRARY))
    message(FATAL_ERROR "json-c is required on Unix builds. Install libjson-c-dev.")
endif()

add_subdirectory(lib)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

if(UNIX)
    add_executable(autostream-vibra
        daemon/main.cpp
        daemon/socket_server.cpp
    )
    target_link_libraries(autostream-vibra PRIVATE vibra_core)
    install(TARGETS autostream-vibra RUNTIME DESTINATION bin)
endif()
