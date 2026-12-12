#include "nfsc_xbox_path.h"

#include <ctype.h>
#include <string.h>

static int is_forbidden(unsigned char c)
{
    return c < 0x20 || c == 0x7f || c == ':' || c == '*' ||
           c == '?' || c == '"' || c == '<' || c == '>' || c == '|';
}

int nfsc_xbox_path_parse(const char *input,
                         char *drive_out,
                         char *relative_out,
                         size_t relative_capacity)
{
    const char *p;
    size_t used = 0;

    if (!input || !drive_out || !relative_out || relative_capacity == 0)
        return -1;

    relative_out[0] = '\0';
    if (!isalpha((unsigned char)input[0]) || input[1] != ':' ||
        (input[2] != '/' && input[2] != '\\'))
        return -1;

    *drive_out = (char)toupper((unsigned char)input[0]);
    p = input + 3;

    /* Reject device/UNC syntax and empty paths are allowed as drive roots. */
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
        if (length == 0 || (length == 1 && start[0] == '.') ||
            (length == 2 && start[0] == '.' && start[1] == '.'))
            return -1;

        if (used && used + 1 >= relative_capacity)
            return -2;
        if (used) {
            relative_out[used++] = '/';
        }
        if (length >= relative_capacity - used)
            return -2;
        memcpy(relative_out + used, start, length);
        used += length;
        relative_out[used] = '\0';
    }

    return 0;
}
