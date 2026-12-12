/*
 * Need for Speed: Carbon — native PS5 bootstrap (scaffold only).
 *
 * This verifies that a native process can start, display a visible diagnostic,
 * and create its application-data directory. It does not start the Xbox game,
 * allocate direct memory, load an XBE, or claim to be a launchable release.
 */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

typedef struct nfsc_notification {
    char reserved[45];
    char message[3075];
} nfsc_notification_t;

extern int sceKernelSendNotificationRequest(int, nfsc_notification_t *, size_t, int);

static int notify(const char *message)
{
    nfsc_notification_t note;
    memset(&note, 0, sizeof(note));
    snprintf(note.message, sizeof(note.message), "NFSC Native: %s", message);
    return sceKernelSendNotificationRequest(0, &note, sizeof(note), 0);
}

static int ensure_directory(const char *path)
{
    if (mkdir(path, 0777) == 0 || errno == EEXIST) {
        struct stat st;
        return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
    }
    return 0;
}

int main(int argc, char **argv)
{
    int data_ok;
    (void)argc;
    (void)argv;

    (void)notify("native bootstrap started");
    data_ok = ensure_directory("/data/nfsc");
    if (!data_ok) {
        (void)notify("cannot create /data/nfsc; see debug log");
        return 2;
    }

    (void)notify("bootstrap OK; game runtime is not linked yet");
    return 0;
}
