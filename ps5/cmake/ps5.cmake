# Cross-compilation toolchain using the official installed PayloadSDK wrappers.
# The wrappers supply the PS5 target triple, sysroot, startup objects and libraries.
# Configure with:
#   cmake -S ps5 -B build/ps5 -G Ninja \
#     -DCMAKE_TOOLCHAIN_FILE=ps5/cmake/ps5.cmake \
#     -DPS5_PAYLOAD_SDK=/path/to/ps5-payload-sdk \
#     -DNFSC_VALIDATE_CARBON_SOURCES=OFF

set(CMAKE_SYSTEM_NAME FreeBSD)
set(CMAKE_SYSTEM_VERSION 9)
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
foreach(required
    "${PS5_PAYLOAD_SDK}/target/include"
    "${PS5_PAYLOAD_SDK}/bin/prospero-clang"
    "${PS5_PAYLOAD_SDK}/bin/prospero-lld")
    if(NOT EXISTS "${required}")
        message(FATAL_ERROR "Required PayloadSDK path does not exist: ${required}")
    endif()
endforeach()

set(PS5_PAYLOAD_SDK "${PS5_PAYLOAD_SDK}" CACHE PATH
    "Installed public PS5 PayloadSDK" FORCE)

set(CMAKE_C_COMPILER "${PS5_PAYLOAD_SDK}/bin/prospero-clang" CACHE FILEPATH
    "PayloadSDK PS5 C compiler wrapper" FORCE)
set(CMAKE_CXX_COMPILER "${PS5_PAYLOAD_SDK}/bin/prospero-clang++" CACHE FILEPATH
    "PayloadSDK PS5 C++ compiler wrapper" FORCE)
set(CMAKE_LINKER "${PS5_PAYLOAD_SDK}/bin/prospero-lld" CACHE FILEPATH
    "PayloadSDK PS5 linker" FORCE)
set(CMAKE_AR "${PS5_PAYLOAD_SDK}/bin/prospero-ar" CACHE FILEPATH
    "PayloadSDK PS5 archiver" FORCE)
set(CMAKE_RANLIB "${PS5_PAYLOAD_SDK}/bin/prospero-ranlib" CACHE FILEPATH
    "PayloadSDK PS5 ranlib" FORCE)

set(CMAKE_FIND_ROOT_PATH "${PS5_PAYLOAD_SDK}/target")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES PS5_PAYLOAD_SDK)
