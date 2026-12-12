#include "nfsc_guest_memory.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

static void test_reservation_alignment(void)
{
    uint32_t base = 0, size = 0;
    assert(nfsc_guest_range_normalize(
        0x00123456u, 0x00002000u, NFSC_GUEST_RANGE_RESERVATION,
        &base, &size) == NFSC_GUEST_RANGE_OK);
    assert(base == 0x00120000u);
    assert(size == 0x00006000u);
}

static void test_commit_alignment(void)
{
    uint32_t base = 0, size = 0;
    assert(nfsc_guest_range_normalize(
        0x00123456u, 0x00001000u, NFSC_GUEST_RANGE_COMMIT,
        &base, &size) == NFSC_GUEST_RANGE_OK);
    assert(base == 0x00123000u);
    assert(size == 0x00002000u);
}

static void test_invalid_and_overflow(void)
{
    uint32_t base = 0, size = 0;
    assert(nfsc_guest_range_normalize(
        0, 0, NFSC_GUEST_RANGE_COMMIT, &base, &size)
        == NFSC_GUEST_RANGE_ZERO_SIZE);
    assert(nfsc_guest_range_normalize(
        0xFFFFFFF0u, 0x100u, NFSC_GUEST_RANGE_COMMIT, &base, &size)
        == NFSC_GUEST_RANGE_OVERFLOW);
    assert(nfsc_guest_range_normalize(
        0x7FFDF000u, 0x4000u, NFSC_GUEST_RANGE_COMMIT, &base, &size)
        == NFSC_GUEST_RANGE_OUT_OF_USER_SPACE);
}

static void test_ram_alias_window(void)
{
    const uint32_t ram = 64u * 1024u * 1024u;
    assert(!nfsc_guest_address_is_ram_alias(ram - 1u, ram, 28u));
    assert(nfsc_guest_address_is_ram_alias(ram, ram, 28u));
    assert(nfsc_guest_address_is_ram_alias(2u * ram, ram, 28u));
    assert(!nfsc_guest_address_is_ram_alias(29u * ram, ram, 28u));
}

int main(void)
{
    test_reservation_alignment();
    test_commit_alignment();
    test_invalid_and_overflow();
    test_ram_alias_window();
    puts("guest memory contract tests: PASS");
    return 0;
}
