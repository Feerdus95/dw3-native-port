/* On a hard disk every small read waits for the head (15 ms each, up to 70), and a fight's first ones come one after the other, the game
   standing still. There the game's small files are read once in the background, when it starts, so that Windows has them in memory when
   the game asks. An SSD needs none of it. Kept apart from files.c: windows.h and platform.h clash. */
#include <windows.h>
#include <winioctl.h>
#include <stdio.h>
#include <stdlib.h>

#define SMALL (512 * 1024) /* the fights', the models', the texts': 80 MB of the disc's 880. The big ones are music and movies, which stream */

/* 1 when the disk DIR (UTF-8) is on has a head to move. Asked once: the game's data doesn't change disk */
int disk_seeks(const char *dir) {
    static int known = -1;
    WCHAR w[1200], root[1200], vol[64];
    STORAGE_PROPERTY_QUERY q = {StorageDeviceSeekPenaltyProperty, PropertyStandardQuery, {0}};
    DEVICE_SEEK_PENALTY_DESCRIPTOR d = {0};
    DWORD got;
    HANDLE h;

    if (known >= 0) {
        return known;
    }
    known = 0;
    if (MultiByteToWideChar(CP_UTF8, 0, dir, -1, w, 1200) && GetVolumePathNameW(w, root, 1200) && GetVolumeNameForVolumeMountPointW(root, vol, 64)) {
        vol[lstrlenW(vol) - 1] = 0; /* the volume itself, not its root folder */
        h = CreateFileW(vol, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        if (h != INVALID_HANDLE_VALUE) {
            known = DeviceIoControl(h, IOCTL_STORAGE_QUERY_PROPERTY, &q, sizeof q, &d, sizeof d, &got, NULL) && got >= sizeof d && d.IncursSeekPenalty;
            CloseHandle(h);
        }
    }
    return known;
}

/* The small files of DIR read, behind any other read of the disk: how many; their bytes added to *BYTES */
static int read_folder(const char *dir, char *buf, long long *bytes) {
    WCHAR w[1200], path[1500];
    WIN32_FIND_DATAW f;
    HANDLE find;
    int n = 0;

    if (!MultiByteToWideChar(CP_UTF8, 0, dir, -1, w, 1200)) {
        return 0;
    }
    _snwprintf(path, 1500, L"%ls/*.bin", w);
    find = FindFirstFileW(path, &f);
    if (find == INVALID_HANDLE_VALUE) {
        return 0;
    }
    do {
        FILE_IO_PRIORITY_HINT_INFO low = {IoPriorityHintLow};
        DWORD got = 0;
        HANDLE h;

        if (f.nFileSizeHigh != 0 || f.nFileSizeLow > SMALL) {
            continue;
        }
        _snwprintf(path, 1500, L"%ls/%ls", w, f.cFileName);
        h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
        if (h != INVALID_HANDLE_VALUE) {
            SetFileInformationByHandle(h, FileIoPriorityHintInfo, &low, sizeof low);
            n += ReadFile(h, buf, SMALL, &got, NULL) != 0;
            *bytes += got;
            CloseHandle(h);
        }
    } while (FindNextFileW(find, &f));
    FindClose(find);
    return n;
}

static char s_data[1100];

static DWORD WINAPI reader(void *unused) {
    static const char *const FOLDERS[] = {"files", "generated", "custom", "mods", "retrad"};
    ULONGLONG t = GetTickCount64();
    char *buf = malloc(SMALL), dir[1200];
    long long bytes = 0;
    int n = 0, i;

    (void)unused;
    for (i = 0; buf != NULL && i < 5; i++) {
        snprintf(dir, sizeof dir, "%s/%s", s_data, FOLDERS[i]);
        n += read_folder(dir, buf, &bytes);
    }
    free(buf);
    fprintf(stderr, "readahead: %d files, %.0f MB in %.1f s\n", n, bytes / 1e6, (double)(GetTickCount64() - t) / 1000);
    return 0;
}

/* The game is up: its small files into memory, if DATA (the data folder) is on a hard disk */
void readahead_start(const char *data) {
    HANDLE h;

    if (!disk_seeks(data)) {
        return;
    }
    snprintf(s_data, sizeof s_data, "%s", data);
    h = CreateThread(NULL, 0, reader, NULL, 0, NULL);
    if (h != NULL) {
        SetThreadPriority(h, THREAD_PRIORITY_BELOW_NORMAL);
        CloseHandle(h);
    }
}
