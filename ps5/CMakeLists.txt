cmake_minimum_required(VERSION 3.24)

# Configuration skeleton only. The Carbon game/runtime source sets are not
# linked yet; see docs/UPSTREAM_PINS.md and docs/PS5_RUNTIME_BOUNDARY.md.
project(nfsc_ps5_port LANGUAGES C)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "FreeBSD" OR
   NOT CMAKE_C_COMPILER MATCHES "prospero-clang$")
    message(FATAL_ERROR "Use the PayloadSDK toolchain: -DCMAKE_TOOLCHAIN_FILE=ps5/cmake/ps5.cmake")
endif()

if(NOT PS5_PAYLOAD_SDK OR NOT IS_DIRECTORY "${PS5_PAYLOAD_SDK}/target/include")
    message(FATAL_ERROR "PS5_PAYLOAD_SDK must point to an installed public PayloadSDK")
endif()

set(NFSC_SOURCE_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." CACHE PATH
    "Carbon source checkout used for the port")
set(NFSC_XBOXRECOMP_DIR "${NFSC_SOURCE_ROOT}/xboxrecomp" CACHE PATH
    "Carbon's xboxrecomp toolkit")
set(NFSC_GEN_DIR "" CACHE PATH
    "Local generated Carbon C directory; never commit this directory")

option(NFSC_VALIDATE_CARBON_SOURCES
    "Require a local Carbon source checkout (disable for standalone probes)" ON)

if(NFSC_VALIDATE_CARBON_SOURCES)
    foreach(required
        "${NFSC_SOURCE_ROOT}/src/main.c"
        "${NFSC_SOURCE_ROOT}/src/recomp_manual.c"
        "${NFSC_XBOXRECOMP_DIR}/CMakeLists.txt")
        if(NOT EXISTS "${required}")
            message(FATAL_ERROR "Required Carbon source path does not exist: ${required}")
        endif()
    endforeach()
endif()

if(NFSC_GEN_DIR AND NOT EXISTS "${NFSC_GEN_DIR}/recomp_funcs.h")
    message(FATAL_ERROR "NFSC_GEN_DIR is set but recomp_funcs.h is missing: ${NFSC_GEN_DIR}")
endif()

# Portable guest-address arithmetic is isolated from the PS5 host mapper.
# It can be built and tested on a normal development host without the PS5 SDK.
include(CTest)
add_library(nfsc_guest_memory_contract STATIC
    memory/nfsc_guest_memory.c)
target_include_directories(nfsc_guest_memory_contract PUBLIC
    "${CMAKE_CURRENT_LIST_DIR}/memory")
if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING)
    add_executable(nfsc_guest_memory_tests
        memory/tests/test_guest_memory.c)
    target_link_libraries(nfsc_guest_memory_tests PRIVATE
        nfsc_guest_memory_contract)
    add_test(NAME nfsc_guest_memory_contract
        COMMAND nfsc_guest_memory_tests)
endif()

# Keep the target graph explicit while PS5 host adapters are implemented.
# No game executable is created by this skeleton. This avoids accidentally
# compiling desktop/POSIX or Switch glue into a PS5 binary.
add_library(nfsc_game_contract INTERFACE)
target_include_directories(nfsc_game_contract INTERFACE
    "${NFSC_SOURCE_ROOT}/src"
    "${NFSC_XBOXRECOMP_DIR}/include")
if(NFSC_GEN_DIR)
    target_include_directories(nfsc_game_contract INTERFACE "${NFSC_GEN_DIR}")
endif()

add_library(nfsc_ps5_host_contract INTERFACE)
add_library(nfsc_ps5_runtime_contract INTERFACE)
add_library(nfsc_ps5_app_contract INTERFACE)

target_link_libraries(nfsc_ps5_app_contract INTERFACE
    nfsc_game_contract
    nfsc_ps5_host_contract
    nfsc_ps5_runtime_contract)

# Native application bootstrap scaffold. Compile-only until native linking,
# SDK imports and SELF signing are validated; this does not produce an app.
add_library(nfsc_ps5_native_objects OBJECT
    app/native_start.c
    app/main_ps5.c)
target_compile_definitions(nfsc_ps5_native_objects PRIVATE
    NFSC_BUILD_TARGET_FIRMWARE="13.60")
target_compile_options(nfsc_ps5_native_objects PRIVATE
    -O2 -fno-stack-protector -fno-plt -femulated-tls
    -ffunction-sections -fdata-sections)
# A read-only runtime probe for the user's firmware 13.60 console.
# It intentionally avoids unverified kernel exports and memory mutations.
add_executable(nfsc_ps5_capability_probe
    probe/nfsc_ps5_capability_probe.c)
target_compile_definitions(nfsc_ps5_capability_probe PRIVATE
    NFSC_BUILD_TARGET_FIRMWARE="13.60"
    NFSC_PAYLOAD_SDK_COMMIT="4122b714c7e7a9449d403812b9d640bf7a55af3f")

add_custom_target(nfsc_ps5_configure
    COMMAND ${CMAKE_COMMAND} -E echo
        "PS5 toolchain and Carbon source paths validated; native link is not implemented yet."
    VERBATIM)

message(STATUS "Carbon source root: ${NFSC_SOURCE_ROOT}")
message(STATUS "Carbon xboxrecomp: ${NFSC_XBOXRECOMP_DIR}")
message(STATUS "Carbon generated C: ${NFSC_GEN_DIR}")
message(STATUS "PS5 target: ${CMAKE_C_COMPILER_TARGET}")
message(STATUS "Native bootstrap object target is compile-only; no ELF/SELF or installable app is produced.")

# PS5 probe cross-build is validated by .github/workflows/ps5-probe.yml.

# Re-run the SDK-backed probe workflow after CI path corrections.

# CI runner image provides the pinned PS5 SDK build dependencies.

# Revalidate the Ninja generator command after CI correction.
