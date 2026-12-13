cmake_minimum_required(VERSION 3.16)
project(nfsc_recomp_runtime_contract C)

add_library(nfsc_recomp_runtime STATIC
    nfsc_recomp_runtime.c
    nfsc_runtime_platform.c)
target_include_directories(nfsc_recomp_runtime PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(nfsc_recomp_runtime PUBLIC c_std_11)
if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(nfsc_recomp_runtime PRIVATE
        -Wall -Wextra -Werror -Wpedantic)
endif()

include(CTest)
if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING)
    add_executable(nfsc_recomp_runtime_tests tests/test_recomp_runtime.c)
    target_link_libraries(nfsc_recomp_runtime_tests PRIVATE nfsc_recomp_runtime)
    add_test(NAME recomp_runtime_contract COMMAND nfsc_recomp_runtime_tests)

    add_executable(nfsc_runtime_platform_tests
        tests/test_runtime_platform.c)
    target_link_libraries(nfsc_runtime_platform_tests PRIVATE nfsc_recomp_runtime)
    add_test(NAME runtime_platform_contract COMMAND nfsc_runtime_platform_tests)
endif()
