#include "nfsc_xbox_path.h"
#include <ctype.h>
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

static int valid_relative_path(const char *relative)
{
    const char *p = relative;
    if (!p)
        return 0;
    if (!*p)
        return 1;
    if (*p == '/' || *p == '\\')
        return 0;

    while (*p) {
        const char *start = p;
        size_t length;
        while (*p && *p != '/' && *p != '\\') {
            if (is_forbidden((unsigned char)*p))
                return 0;
            ++p;
        }
        length = (size_t)(p - start);
        if (!length || (length == 1 && start[0] == '.') ||
            (length == 2 && start[0] == '.' && start[1] == '.'))
            return 0;
        if (*p == '\\')
            return 0;
        if (*p == '/') {
            ++p;
            if (!*p)
                return 0;
        }
    }
    return 1;
}

int nfsc_xbox_path_parse(const char *input, char *drive_out,
                         char *relative_out, size_t relative_capacity)
{
    const char *p;
    size_t used = 0;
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
    p = input + 3;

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
        if (used && used + 1 >= relative_capacity)
            return -2;
        if (used)
            relative_out[used++] = '/';
        if (length >= relative_capacity - used)
            return -2;
        memcpy(relative_out + used, start, length);
        used += length;
        relative_out[used] = '\0';
    }
    return 0;
}

int nfsc_xbox_path_map(char drive, const char *relative,
                       const char *game_root, const char *save_root,
                       char *host_out, size_t host_capacity)
{
    const char *base = NULL;
    const char *subdir = NULL;
    size_t used = 0, root_length;
    char normalized_drive;

    if (!relative || !game_root || !save_root || !host_out ||
        host_capacity == 0 || !valid_relative_path(relative))
        return -1;
    host_out[0] = '\0';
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
    if (!base[0])
        return -1;
    root_length = strlen(base);
    while (root_length > 1 && base[root_length - 1] == '/')
        --root_length;
    if (root_length >= host_capacity)
        return -2;
    memcpy(host_out, base, root_length);
    used = root_length;
    host_out[used] = '\0';

    if (append_path_part(host_out, host_capacity, &used, subdir) != 0 ||
        append_path_part(host_out, host_capacity, &used, relative) != 0)
        return -2;
    return 0;
}
