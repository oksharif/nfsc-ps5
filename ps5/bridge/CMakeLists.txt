cmake_minimum_required(VERSION 3.16)
project(nfsc_xbox_guest_bridge C)

# Permit both standalone host CI and inclusion from the PS5 top-level build.
if(NOT TARGET nfsc_guest_memory_contract)
    add_subdirectory("${CMAKE_CURRENT_LIST_DIR}/../memory"
        "${CMAKE_CURRENT_BINARY_DIR}/memory")
endif()
if(NOT TARGET nfsc_recomp_runtime)
    add_subdirectory("${CMAKE_CURRENT_LIST_DIR}/../runtime"
        "${CMAKE_CURRENT_BINARY_DIR}/runtime")
endif()
if(NOT TARGET nfsc_xbox_nt_file)
    add_subdirectory("${CMAKE_CURRENT_LIST_DIR}/../host"
        "${CMAKE_CURRENT_BINARY_DIR}/host")
endif()

add_library(nfsc_xbox_guest_bridge STATIC
    nfsc_xbox_nt_bridge.c
    nfsc_xbox_nt_dispatch.c
    nfsc_xbox_nt_thunk.c
    nfsc_xbox_nt_recomp_adapter.c)
target_include_directories(nfsc_xbox_guest_bridge PUBLIC
    "${CMAKE_CURRENT_LIST_DIR}")
target_compile_features(nfsc_xbox_guest_bridge PUBLIC c_std_11)
target_link_libraries(nfsc_xbox_guest_bridge PUBLIC
    nfsc_guest_memory_contract nfsc_xbox_nt_file nfsc_recomp_runtime)
if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(nfsc_xbox_guest_bridge PRIVATE
        -Wall -Wextra -Werror -Wpedantic)
endif()

include(CTest)
if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING)
    add_executable(nfsc_xbox_guest_bridge_tests
        tests/test_xbox_nt_bridge.c)
    target_link_libraries(nfsc_xbox_guest_bridge_tests PRIVATE
        nfsc_xbox_guest_bridge)
    add_test(NAME xbox_nt_guest_bridge_contract
        COMMAND nfsc_xbox_guest_bridge_tests)
endif()
