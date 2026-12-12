#include "nfsc_xbox_path.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void expect_ok(const char *input, char drive, const char *relative)
{
    char actual_drive = 0;
    char actual_path[128];
    assert(nfsc_xbox_path_parse(input, &actual_drive,
                                actual_path, sizeof(actual_path)) == 0);
    assert(actual_drive == drive);
    assert(strcmp(actual_path, relative) == 0);
}

int main(void)
{
    char drive = 0;
    char path[8];

    expect_ok("d:\\cars\\career.dat", 'D', "cars/career.dat");
    expect_ok("T:/CACHE//TEMP.BIN", 'T', "CACHE/TEMP.BIN");
    expect_ok("Z:\\", 'Z', "");
    expect_ok("D:\\cars\\", 'D', "cars");

    assert(nfsc_xbox_path_parse("../escape", &drive, path, sizeof(path)) == -1);
    assert(nfsc_xbox_path_parse("D:relative.dat", &drive, path, sizeof(path)) == -1);
    assert(nfsc_xbox_path_parse("D:\\cars\\..\\secret", &drive, path, sizeof(path)) == -1);
    assert(nfsc_xbox_path_parse("D:\\cars\\a:b", &drive, path, sizeof(path)) == -1);
    assert(nfsc_xbox_path_parse("D:\\cars\\bad?.dat", &drive, path, sizeof(path)) == -1);
    assert(nfsc_xbox_path_parse("D:\\longfilename", &drive, path, sizeof(path)) == -2);

    puts("Xbox path contract tests passed");
    return 0;
}
