# Cross-compilation toolchain for a locally installed public PS5 PayloadSDK.
# Configure with:
#   cmake -S ps5 -B build/ps5 -G Ninja \
#     -DCMAKE_TOOLCHAIN_FILE=ps5/cmake/ps5.cmake \
#     -DPS5_PAYLOAD_SDK=/path/to/installed/ps5-payload-sdk
#
# This file does not download an SDK, compiler, or proprietary Sony component.

set(CMAKE_SYSTEM_NAME FreeBSD)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

if(NOT DEFINED PS5_PAYLOAD_SDK OR PS5_PAYLOAD_SDK STREQUAL "")
    if(DEFINED ENV{PS5_PAYLOAD_SDK})
        set(PS5_PAYLOAD_SDK "$ENV{PS5_PAYLOAD_SDK}")
    else()
        message(FATAL_ERROR "Set PS5_PAYLOAD_SDK to an installed public PayloadSDK")
    endif()
endif()

get_filename_component(PS5_PAYLOAD_SDK "${PS5_PAYLOAD_SDK}" ABSOLUTE)
if(NOT IS_DIRECTORY "${PS5_PAYLOAD_SDK}/target/include")
    message(FATAL_ERROR
        "PS5_PAYLOAD_SDK must contain target/include: ${PS5_PAYLOAD_SDK}")
endif()

set(PS5_PAYLOAD_SDK "${PS5_PAYLOAD_SDK}" CACHE PATH
    "Installed public PS5 PayloadSDK" FORCE)
set(CMAKE_SYSROOT "${PS5_PAYLOAD_SDK}")
set(CMAKE_C_COMPILER_TARGET x86_64-sie-ps5)
set(CMAKE_CXX_COMPILER_TARGET x86_64-sie-ps5)

if(NOT CMAKE_C_COMPILER)
    find_program(_PS5_CLANG clang REQUIRED)
    set(CMAKE_C_COMPILER "${_PS5_CLANG}" CACHE FILEPATH "PS5 C compiler")
endif()
if(NOT CMAKE_CXX_COMPILER)
    find_program(_PS5_CLANGXX clang++ REQUIRED)
    set(CMAKE_CXX_COMPILER "${_PS5_CLANGXX}" CACHE FILEPATH "PS5 C++ compiler")
endif()

set(CMAKE_C_FLAGS_INIT
    "-isystem ${PS5_PAYLOAD_SDK}/target/include -fno-stack-protector -fno-plt -femulated-tls -fdenormal-fp-math=ieee")
set(CMAKE_CXX_FLAGS_INIT
    "-isystem ${PS5_PAYLOAD_SDK}/target/include/c++/v1 ${CMAKE_C_FLAGS_INIT}")

set(CMAKE_FIND_ROOT_PATH "${PS5_PAYLOAD_SDK}/target")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES PS5_PAYLOAD_SDK)
