#include "nfsc_guest_ram_map.h"

#include <string.h>

static int is_power_of_two(size_t value)
{
    return value && (value & (value - 1u)) == 0;
}

nfsc_guest_ram_result nfsc_guest_ram_map_shutdown(
    nfsc_guest_ram_map *m)
{
    if (!m)
        return NFSC_GUEST_RAM_INVALID_ARGUMENT;

    while (m->mapped_count) {
        uint32_t index = m->mapped_count - 1u;
        if (!m->host.unmap_view(m->host_context, m->views[index],
                                m->layout.ram_size))
            return NFSC_GUEST_RAM_HOST_FAILURE;
        m->views[index] = NULL;
        --m->mapped_count;
    }

    if (m->span_reserved) {
        if (!m->host.release_span(m->host_context, m->span_base,
                                  (size_t)m->layout.guest_span_size))
            return NFSC_GUEST_RAM_HOST_FAILURE;
        m->span_reserved = 0;
        m->span_base = NULL;
    }

    if (m->backing_created) {
        m->host.destroy_backing(m->host_context, m->backing);
        m->backing_created = 0;
        m->backing = NULL;
    }

    memset(&m->layout, 0, sizeof(m->layout));
    memset(&m->host, 0, sizeof(m->host));
    m->host_context = NULL;
    m->host_page_size = 0;
    return NFSC_GUEST_RAM_OK;
}

nfsc_guest_ram_result nfsc_guest_ram_map_init(
    nfsc_guest_ram_map *m, const nfsc_guest_ram_map_ops *host,
    void *context, uint32_t ram_size, uint32_t mirror_count,
    size_t host_page_size)
{
    uint32_t i;
    void *mapped = NULL;
    nfsc_guest_ram_result result;

    if (!m || !host || !host->reserve_span || !host->create_backing ||
        !host->map_view || !host->unmap_view || !host->release_span ||
        !host->destroy_backing || mirror_count > NFSC_GUEST_RAM_MAX_MIRRORS ||
        !is_power_of_two(host_page_size) || ram_size % host_page_size)
        return NFSC_GUEST_RAM_INVALID_ARGUMENT;

    memset(m, 0, sizeof(*m));
    result = nfsc_guest_ram_layout_init(&m->layout, ram_size, mirror_count);
    if (result != NFSC_GUEST_RAM_OK)
        return result;

    m->host = *host;
    m->host_context = context;
    m->host_page_size = host_page_size;

    if (m->layout.guest_span_size > SIZE_MAX)
        return NFSC_GUEST_RAM_INVALID_ARGUMENT;

    if (!m->host.reserve_span(m->host_context,
            (size_t)m->layout.guest_span_size, host_page_size,
            &m->span_base) || !m->span_base)
        return NFSC_GUEST_RAM_HOST_FAILURE;
    m->span_reserved = 1;

    if ((uintptr_t)m->span_base % host_page_size != 0)
        return nfsc_guest_ram_map_shutdown(m) == NFSC_GUEST_RAM_OK
            ? NFSC_GUEST_RAM_HOST_FAILURE : NFSC_GUEST_RAM_HOST_FAILURE;

    if (!m->host.create_backing(m->host_context, ram_size, &m->backing) ||
        !m->backing) {
        (void)nfsc_guest_ram_map_shutdown(m);
        return NFSC_GUEST_RAM_HOST_FAILURE;
    }
    m->backing_created = 1;

    for (i = 0; i <= mirror_count; ++i) {
        uintptr_t address = (uintptr_t)m->span_base +
                            (uintptr_t)i * (uintptr_t)ram_size;
        mapped = NULL;
        if (!m->host.map_view(m->host_context, m->backing, 0, ram_size,
                              (void *)address, &mapped) ||
            mapped != (void *)address) {
            (void)nfsc_guest_ram_map_shutdown(m);
            return NFSC_GUEST_RAM_HOST_FAILURE;
        }
        m->views[m->mapped_count++] = mapped;
    }

    return NFSC_GUEST_RAM_OK;
}
