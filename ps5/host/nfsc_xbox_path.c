#include "nfsc_xbox_path.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

static int is_forbidden(unsigned char c)
{
    return c < 0x20 || c == 0x7f || c == ':' || c == '*' ||
           c == '?' || c == '"' || c == '<' || c == '>' || c == '|';
}

static int append_text(char *out, size_t capacity, size_t *used,
                       const char *text)
{
    size_t length = strlen(text);
    if (length >= capacity - *used)
        return -2;
    memcpy(out + *used, text, length);
    *used += length;
    out[*used] = '\0';
    return 0;
}

static int append_path_part(char *out, size_t capacity, size_t *used,
                            const char *part)
{
    if (!part || !part[0])
        return 0;
    if (*used && out[*used - 1] != '/') {
        if (*used + 1 >= capacity)
            return -2;
        out[(*used)++] = '/';
        out[*used] = '\0';
    }
    return append_text(out, capacity, used, part);
}

static int normalize_tail(const char *input, char *out, size_t capacity)
{
    const char *p = input;
    size_t used = 0;
    if (!input || !out || capacity == 0)
        return -1;
    out[0] = '\0';

    while (*p) {
        const char *start;
        size_t length;
        while (*p == '/' || *p == '\\')
            ++p;
        if (!*p)
            break;
        start = p;
        while (*p && *p != '/' && *p != '\\') {
            if (is_forbidden((unsigned char)*p))
                return -1;
            ++p;
        }
        length = (size_t)(p - start);
        if (!length || (length == 1 && start[0] == '.') ||
            (length == 2 && start[0] == '.' && start[1] == '.'))
            return -1;
        if (used && used + 1 >= capacity)
            return -2;
        if (used)
            out[used++] = '/';
        if (length >= capacity - used)
            return -2;
        memcpy(out + used, start, length);
        used += length;
        out[used] = '\0';
    }
    return 0;
}

static int valid_relative_path(const char *relative)
{
    char normalized[1024];
    int result = normalize_tail(relative, normalized, sizeof(normalized));
    if (result != 0)
        return 0;
    return strcmp(normalized, relative) == 0;
}

static int map_root(const char *base, const char *subdir,
                    const char *relative, char *out, size_t capacity)
{
    size_t used = 0, root_length;
    if (!base || !base[0] || !relative || !out || capacity == 0)
        return -1;
    out[0] = '\0';
    root_length = strlen(base);
    while (root_length > 1 && base[root_length - 1] == '/')
        --root_length;
    if (root_length >= capacity)
        return -2;
    memcpy(out, base, root_length);
    used = root_length;
    out[used] = '\0';
    if (append_path_part(out, capacity, &used, subdir) != 0 ||
        append_path_part(out, capacity, &used, relative) != 0)
        return -2;
    return 0;
}

static int prefix_length_ci(const char *input, const char *prefix)
{
    size_t i;
    for (i = 0; prefix[i]; ++i) {
        if (!input[i] ||
            tolower((unsigned char)input[i]) !=
            tolower((unsigned char)prefix[i]))
            return 0;
    }
    return (int)i;
}

int nfsc_xbox_path_parse(const char *input, char *drive_out,
                         char *relative_out, size_t relative_capacity)
{
    int result;
    if (!input || !drive_out || !relative_out || relative_capacity == 0)
        return -1;
    relative_out[0] = '\0';

    /* NT object-manager prefix used by some Xbox kernel callers. */
    if (input[0] == '\\' && input[1] == '?' &&
        input[2] == '?' && input[3] == '\\')
        input += 4;

    if (!isalpha((unsigned char)input[0]) || input[1] != ':' ||
        (input[2] != '/' && input[2] != '\\'))
        return -1;
    *drive_out = (char)toupper((unsigned char)input[0]);
    result = normalize_tail(input + 3, relative_out, relative_capacity);
    return result;
}

int nfsc_xbox_path_map(char drive, const char *relative,
                       const char *game_root, const char *save_root,
                       char *host_out, size_t host_capacity)
{
    const char *base = NULL;
    const char *subdir = NULL;
    char normalized_drive;
    if (!relative || !game_root || !save_root || !host_out ||
        host_capacity == 0 || !valid_relative_path(relative))
        return -1;
    normalized_drive = (char)toupper((unsigned char)drive);
    switch (normalized_drive) {
        case 'C': case 'D': case 'Y':
            base = game_root;
            break;
        case 'T':
            base = save_root; subdir = "TitleData";
            break;
        case 'U':
            base = save_root; subdir = "UserData";
            break;
        case 'Z':
            base = save_root; subdir = "Cache";
            break;
        default:
            return -3;
    }
    return map_root(base, subdir, relative, host_out, host_capacity);
}

int nfsc_xbox_device_path_map(const char *input,
                             const char *game_root, const char *save_root,
                             char *host_out, size_t host_capacity)
{
    static const char cdrom_prefix[] = "\\Device\\CdRom0\\";
    static const char partition_prefix[] = "\\Device\\Harddisk0\\Partition";
    int prefix, digit;
    const char *tail;
    char relative[1024];
    char image_name[32];
    int result;

    if (!input || !game_root || !save_root || !host_out || !host_capacity)
        return -1;
    prefix = prefix_length_ci(input, cdrom_prefix);
    if (prefix) {
        result = normalize_tail(input + prefix, relative, sizeof(relative));
        if (result != 0)
            return result;
        return map_root(game_root, NULL, relative, host_out, host_capacity);
    }

    prefix = prefix_length_ci(input, partition_prefix);
    if (!prefix)
        return -3;
    tail = input + prefix;
    if (*tail < '0' || *tail > '5')
        return -3;
    digit = *tail++ - '0';

    if (*tail == '\0' || *tail == '/' || *tail == '\\\\') {
        if (*tail == '\0') {
            (void)snprintf(image_name, sizeof(image_name),
                           "Partition%d.img", digit);
            return map_root(save_root, NULL, image_name,
                            host_out, host_capacity);
        }
        ++tail;
        result = normalize_tail(tail, relative, sizeof(relative));
        if (result != 0)
            return result;
        if (digit == 1 || digit == 2)
            return map_root(game_root, NULL, relative,
                            host_out, host_capacity);
        if (digit >= 3)
            return map_root(save_root, "Cache", relative,
                            host_out, host_capacity);
        return -3;
    }
    return -3;
}
