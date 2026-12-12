#include "nfsc_xbox_path.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void expect_ok(const char *input, char drive, const char *relative)
{
    char actual_drive = 0, actual_path[128];
    assert(nfsc_xbox_path_parse(input, &actual_drive,
                                actual_path, sizeof(actual_path)) == 0);
    assert(actual_drive == drive);
    assert(strcmp(actual_path, relative) == 0);
}
static void expect_map(char drive, const char *relative, const char *expected)
{
    char actual[256];
    assert(nfsc_xbox_path_map(drive, relative, "/app/game/",
                              "/app/saves", actual, sizeof(actual)) == 0);
    assert(strcmp(actual, expected) == 0);
}
static void expect_device(const char *input, const char *expected)
{
    char actual[256];
    assert(nfsc_xbox_device_path_map(input, "/app/game", "/app/saves",
                                     actual, sizeof(actual)) == 0);
    assert(strcmp(actual, expected) == 0);
}
int main(void)
{
    char drive = 0, path[8], mapped[8];
    expect_ok("d:\\cars\\career.dat", 'D', "cars/career.dat");
    expect_ok("T:/CACHE//TEMP.BIN", 'T', "CACHE/TEMP.BIN");
    expect_ok("Z:\\", 'Z', "");
    expect_ok("D:\\cars\\", 'D', "cars");
    expect_ok("\\??\\D:\\cars\\default.xbe", 'D', "cars/default.xbe");

    expect_map('D', "cars/career.dat", "/app/game/cars/career.dat");
    expect_map('C', "default.xip", "/app/game/default.xip");
    expect_map('Y', "", "/app/game");
    expect_map('T', "profile.dat", "/app/saves/TitleData/profile.dat");
    expect_map('U', "save.dat", "/app/saves/UserData/save.dat");
    expect_map('Z', "tmp.bin", "/app/saves/Cache/tmp.bin");

    expect_device("\\Device\\CdRom0\\cars\\track.bin",
                  "/app/game/cars/track.bin");
    expect_device("\\Device\\Harddisk0\\Partition1\\cars\\track.bin",
                  "/app/game/cars/track.bin");
    expect_device("\\Device\\Harddisk0\\Partition2\\default.xip",
                  "/app/game/default.xip");
    expect_device("\\Device\\Harddisk0\\Partition4\\temp.bin",
                  "/app/saves/Cache/temp.bin");
    expect_device("\\Device\\Harddisk0\\Partition0",
                  "/app/saves/Partition0.img");

    assert(nfsc_xbox_path_parse("../escape", &drive, path, sizeof(path)) == -1);
    assert(nfsc_xbox_path_parse("D:relative.dat", &drive, path, sizeof(path)) == -1);
    assert(nfsc_xbox_path_parse("D:\\cars\\..\\secret", &drive, path, sizeof(path)) == -1);
    assert(nfsc_xbox_path_parse("D:\\cars\\a:b", &drive, path, sizeof(path)) == -1);
    assert(nfsc_xbox_path_parse("D:\\cars\\bad?.dat", &drive, path, sizeof(path)) == -1);
    assert(nfsc_xbox_path_parse("D:\\longfilename", &drive, path, sizeof(path)) == -2);
    assert(nfsc_xbox_path_map('E', "x", "/game", "/save", mapped, sizeof(mapped)) == -3);
    assert(nfsc_xbox_path_map('D', "../escape", "/game", "/save", mapped, sizeof(mapped)) == -1);
    assert(nfsc_xbox_path_map('D', "long/path/name", "/game", "/save", mapped, sizeof(mapped)) == -2);
    assert(nfsc_xbox_device_path_map("\\Device\\Harddisk0\\Partition9",
                                     "/game", "/save", mapped, sizeof(mapped)) == -3);
    assert(nfsc_xbox_device_path_map("\\Device\\CdRom0\\..\\escape",
                                     "/game", "/save", mapped, sizeof(mapped)) == -1);

    puts("Xbox path contract tests passed");
    return 0;
}
