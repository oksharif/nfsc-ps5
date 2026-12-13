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
    memory/nfsc_guest_memory.c
    memory/nfsc_guest_memory_access.c
    memory/nfsc_guest_memory_resolver.c
    memory/nfsc_guest_ram.c
    memory/nfsc_guest_ram_map.c)
target_include_directories(nfsc_guest_memory_contract PUBLIC
    "${CMAKE_CURRENT_LIST_DIR}/memory")
if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING)
    add_executable(nfsc_guest_memory_tests
        memory/tests/test_guest_memory.c)
    target_link_libraries(nfsc_guest_memory_tests PRIVATE
        nfsc_guest_memory_contract)
    add_test(NAME nfsc_guest_memory_contract
        COMMAND nfsc_guest_memory_tests)

    add_executable(nfsc_guest_memory_access_tests
        memory/tests/test_guest_memory_access.c)
    target_link_libraries(nfsc_guest_memory_access_tests PRIVATE
        nfsc_guest_memory_contract)
    add_test(NAME nfsc_guest_memory_access_contract
        COMMAND nfsc_guest_memory_access_tests)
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
# The Xbox path parser is platform-independent and is the first concrete
# filesystem boundary shared by host tests and the eventual PS5 backend.
add_subdirectory(host)
add_subdirectory(runtime)
add_subdirectory(bridge)
target_link_libraries(nfsc_ps5_host_contract INTERFACE
    nfsc_xbox_path nfsc_xbox_guest_bridge)
add_library(nfsc_ps5_runtime_contract INTERFACE)
target_link_libraries(nfsc_ps5_runtime_contract INTERFACE nfsc_recomp_runtime)

# Carbon-specific compatibility is a consumer of the title-neutral runtime
# and host contracts; no NFSU2 title layer is part of this target graph.
add_library(nfsc_carbon_compat_contract INTERFACE)
target_link_libraries(nfsc_carbon_compat_contract INTERFACE
    nfsc_xbox_guest_bridge nfsc_recomp_runtime nfsc_xbox_path)

add_library(nfsc_ps5_app_contract INTERFACE)

target_link_libraries(nfsc_ps5_app_contract INTERFACE
    nfsc_game_contract
    nfsc_ps5_host_contract
    nfsc_ps5_runtime_contract
    nfsc_carbon_compat_contract)

# Native app bootstrap objects. These alone are not a launchable application.
add_library(nfsc_ps5_native_objects OBJECT
    app/native_start.c
    app/main_ps5.c)
target_compile_definitions(nfsc_ps5_native_objects PRIVATE
    NFSC_BUILD_TARGET_FIRMWARE="13.60")
target_compile_options(nfsc_ps5_native_objects PRIVATE
    -O2 -fno-stack-protector -fno-plt -femulated-tls
    -ffunction-sections -fdata-sections)

# Isolated linker smoke test: exercises the native _start entry and SDK linker
# script without pulling in the PayloadSDK's payload CRT/default libraries.
# Its stub main/runtime are deliberately test-only and never enter the game.
add_executable(nfsc_ps5_native_link_smoke
    app/native_start.c
    app/link_smoke_stubs.c)
target_compile_options(nfsc_ps5_native_link_smoke PRIVATE
    -O2 -fno-stack-protector -fno-plt -femulated-tls
    -ffunction-sections -fdata-sections)
target_link_options(nfsc_ps5_native_link_smoke PRIVATE
    -nostartfiles -nodefaultlibs
    -Wl,-e,_start
    -Wl,--no-dynamic-linker)
set_target_properties(nfsc_ps5_native_link_smoke PROPERTIES
    OUTPUT_NAME "nfsc_native_link_smoke"
    SUFFIX ".elf")

# A read-only runtime probe for the user's firmware 13.60 console.
# It intentionally avoids unverified kernel exports and memory mutations.
add_executable(nfsc_ps5_capability_probe
    probe/nfsc_ps5_capability_probe.c)
target_compile_definitions(nfsc_ps5_capability_probe PRIVATE
    NFSC_BUILD_TARGET_FIRMWARE="13.60"
    NFSC_PAYLOAD_SDK_COMMIT="4122b714c7e7a9449d403812b9d640bf7a55af3f")

add_custom_target(nfsc_ps5_configure
    COMMAND ${CMAKE_COMMAND} -E echo
        "PS5 toolchain and Carbon source paths validated; full native app link is not implemented."
    VERBATIM)

message(STATUS "Carbon source root: ${NFSC_SOURCE_ROOT}")
message(STATUS "Carbon xboxrecomp: ${NFSC_XBOXRECOMP_DIR}")
message(STATUS "Carbon generated C: ${NFSC_GEN_DIR}")
message(STATUS "PS5 target: ${CMAKE_C_COMPILER_TARGET}")
message(STATUS "Native app bootstrap is compile-only; linker smoke test is separate and is not a game executable.")

# PS5 probe and linker smoke builds are validated by .github/workflows/ps5-probe.yml.
