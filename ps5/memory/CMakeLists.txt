cmake_minimum_required(VERSION 3.16)
project(nfsc_guest_memory_contract C)

include(CTest)

add_library(nfsc_guest_memory_contract STATIC
    nfsc_guest_memory.c
    nfsc_guest_memory_access.c
    nfsc_guest_memory_resolver.c
    nfsc_guest_memory_host.c
    nfsc_guest_ram.c
    nfsc_guest_ram_map.c)
target_include_directories(nfsc_guest_memory_contract PUBLIC
    "${CMAKE_CURRENT_LIST_DIR}")

if(BUILD_TESTING)
    add_executable(nfsc_guest_memory_tests
        tests/test_guest_memory.c)
    target_link_libraries(nfsc_guest_memory_tests PRIVATE
        nfsc_guest_memory_contract)
    add_test(NAME guest_range_contract COMMAND nfsc_guest_memory_tests)

    add_executable(nfsc_guest_memory_access_tests
        tests/test_guest_memory_access.c)
    target_link_libraries(nfsc_guest_memory_access_tests PRIVATE
        nfsc_guest_memory_contract)
    add_test(NAME guest_memory_access_contract
        COMMAND nfsc_guest_memory_access_tests)

    add_executable(nfsc_guest_memory_host_tests
        tests/test_guest_memory_host.c)
    target_link_libraries(nfsc_guest_memory_host_tests PRIVATE
        nfsc_guest_memory_contract)
    add_test(NAME guest_host_adapter_contract COMMAND nfsc_guest_memory_host_tests)

    add_executable(nfsc_guest_ram_tests
        tests/test_guest_ram.c)
    target_link_libraries(nfsc_guest_ram_tests PRIVATE
        nfsc_guest_memory_contract)
    add_test(NAME guest_ram_mirror_contract COMMAND nfsc_guest_ram_tests)

    add_executable(nfsc_guest_ram_map_tests
        tests/test_guest_ram_map.c)
    target_link_libraries(nfsc_guest_ram_map_tests PRIVATE
        nfsc_guest_memory_contract)
    add_test(NAME guest_ram_map_lifecycle COMMAND nfsc_guest_ram_map_tests)
endif()

if(BUILD_TESTING)
    add_executable(nfsc_guest_memory_resolver_tests
        tests/test_guest_memory_resolver.c)
    target_link_libraries(nfsc_guest_memory_resolver_tests PRIVATE
        nfsc_guest_memory_contract)
    add_test(NAME guest_memory_resolver_contract
        COMMAND nfsc_guest_memory_resolver_tests)
endif()
