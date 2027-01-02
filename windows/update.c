#define UNICODE
#define _UNICODE
#define _CRT_SECURE_NO_WARNINGS
#include <fcntl.h>
#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include <bcrypt.h>
#include <shellapi.h>
#include <winhttp.h>

#ifndef BYM_VERSION
#define BYM_VERSION "0.0.0"
#endif
#ifndef BYM_REPO
#define BYM_REPO "harshabuddala/bloodytube"
#endif
#ifndef BYM_FEED
#define BYM_FEED "https://api.github.com/repos/" BYM_REPO "/releases/latest"
#endif
#ifndef BYM_FILES
#define BYM_FILES "https://github.com/" BYM_REPO "/releases/download/"
#endif

#define PAGE "https://github.com/" BYM_REPO "/releases/latest"
#define SETUP "BloodyTube-Setup.exe"
#define APP_MUTEX L"Local\\BloodyTube"
#define FEED_MOST (1 << 20)

typedef struct {
    char version[32], url[512], digest[65];
} Release;

typedef int (*Take)(const void *bytes, DWORD count, unsigned long long all, void *into);

static int get(const char *address, Take take, void *into) {
    wchar_t wide[600], host[256], path[600];
    if (!MultiByteToWideChar(CP_UTF8, 0, address, -1, wide, 600)) return 0;
    URL_COMPONENTS parts = { .dwStructSize = sizeof parts, .lpszHostName = host, .dwHostNameLength = 256, .lpszUrlPath = path, .dwUrlPathLength = 600 };
    if (!WinHttpCrackUrl(wide, 0, 0, &parts)) return 0;
    int good = 0;
    HINTERNET session = WinHttpOpen(L"BloodyTube", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, NULL, NULL, 0);
    HINTERNET server = session ? WinHttpConnect(session, host, parts.nPort, 0) : NULL;
    DWORD safety = parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET ask = server ? WinHttpOpenRequest(server, L"GET", path, NULL, NULL, NULL, safety) : NULL;
    DWORD status = 0, size = sizeof status;
    if (ask && WinHttpSendRequest(ask, NULL, 0, NULL, 0, 0, 0) && WinHttpReceiveResponse(ask, NULL)
        && WinHttpQueryHeaders(ask, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &status, &size, NULL) && status == 200) {
        wchar_t length[32] = L"";
        DWORD room = sizeof length;
        WinHttpQueryHeaders(ask, WINHTTP_QUERY_CONTENT_LENGTH, NULL, length, &room, NULL);
        unsigned long long all = _wcstoui64(length, NULL, 10);
        static char piece[1 << 16];
        DWORD count = 0;
        good = 1;
        while (good) {
            if (!WinHttpReadData(ask, piece, sizeof piece, &count)) good = 0;
            else if (!count) break;
            else good = take(piece, count, all, into);
        }
    }
    if (ask) WinHttpCloseHandle(ask);
    if (server) WinHttpCloseHandle(server);
    if (session) WinHttpCloseHandle(session);
    return good;
}

typedef struct {
    char *text;
    size_t length;
} Text;

static int keep(const void *bytes, DWORD count, unsigned long long all, void *into) {
    (void)all;
    Text *text = into;
    if (text->length + count >= FEED_MOST) return 0;
    memcpy(text->text + text->length, bytes, count);
    text->length += count;
    text->text[text->length] = 0;
    return 1;
}

static const char *field(const char *from, const char *name, char *out, size_t room) {
    char key[40];
    snprintf(key, sizeof key, "\"%s\"", name);
    const char *at = from ? strstr(from, key) : NULL;
    if (!at) return NULL;
    at += strlen(key);
    at += strspn(at, " \t\r\n:");
    if (*at != '"') return NULL;
    const char *end = strchr(++at, '"');
    if (!end || (size_t)(end - at) >= room) return NULL;
    memcpy(out, at, (size_t)(end - at));
    out[end - at] = 0;
    return end;
}

static int numbers(const char *text, unsigned long out[4]) {
    memset(out, 0, 4 * sizeof *out);
    for (int i = 0; i < 4; i++) {
        size_t digits = strspn(text, "0123456789");
        if (!digits || digits > 6) return 0;
        out[i] = strtoul(text, NULL, 10);
        text += digits;
        if (!*text) return i > 0;
        if (*text++ != '.') return 0;
    }
    return 0;
}

static int newer(const char *version) {
    unsigned long theirs[4], mine[4];
    if (!numbers(version, theirs) || !numbers(BYM_VERSION, mine)) return 0;
    for (int i = 0; i < 4; i++)
        if (theirs[i] != mine[i]) return theirs[i] > mine[i];
    return 0;
}

static void read_setup(const char *feed, Release *release) {
    char name[128], digest[80];
    for (const char *at = feed; (at = field(at, "name", name, sizeof name));) {
        if (strcmp(name, SETUP)) continue;
        if (!field(at, "digest", digest, sizeof digest) || strncmp(digest, "sha256:", 7) || strlen(digest) != 71) return;
        if (!field(at, "browser_download_url", release->url, sizeof release->url)) return;
        if (strncmp(release->url, BYM_FILES, strlen(BYM_FILES))) return;
        strcpy(release->digest, digest + 7);
        return;
    }
}

static int latest(Release *release) {
    static char feed[FEED_MOST];
    Text text = { feed, 0 };
    char tag[40];
    memset(release, 0, sizeof *release);
    if (!get(BYM_FEED, keep, &text) || !field(feed, "tag_name", tag, sizeof tag)) return 0;
    const char *version = tag[0] == 'v' ? tag + 1 : tag;
    unsigned long parts[4];
    if (!numbers(version, parts)) return 0;
    snprintf(release->version, sizeof release->version, "%s", version);
    read_setup(feed, release);
    return 1;
}

static int staged(wchar_t *out, size_t room) {
    wchar_t home[MAX_PATH];
    DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", home, MAX_PATH);
    if (!length || length >= MAX_PATH) return 0;
    _snwprintf(out, room, L"%ls\\bloodytube", home);
    CreateDirectoryW(out, NULL);
    _snwprintf(out, room, L"%ls\\bloodytube\\update", home);
    CreateDirectoryW(out, NULL);
    _snwprintf(out, room, L"%ls\\bloodytube\\update\\" SETUP, home);
    return 1;
}

static int has_digest(const wchar_t *path, const char *wanted) {
    FILE *file = _wfopen(path, L"rb");
    if (!file) return 0;
    BCRYPT_ALG_HANDLE kind = NULL;
    BCRYPT_HASH_HANDLE hash = NULL;
    unsigned char sum[32];
    char hex[65];
    static unsigned char piece[1 << 16];
    size_t count;
    int good = !BCryptOpenAlgorithmProvider(&kind, BCRYPT_SHA256_ALGORITHM, NULL, 0) && !BCryptCreateHash(kind, &hash, NULL, 0, NULL, 0, 0);
    while (good && (count = fread(piece, 1, sizeof piece, file))) good = !BCryptHashData(hash, piece, (ULONG)count, 0);
    good = good && !BCryptFinishHash(hash, sum, sizeof sum, 0);
    for (int i = 0; good && i < 32; i++) snprintf(hex + 2 * i, 3, "%02x", sum[i]);
    if (hash) BCryptDestroyHash(hash);
    if (kind) BCryptCloseAlgorithmProvider(kind, 0);
    fclose(file);
    return good && !strcmp(hex, wanted);
}

static int say(const char *word, const char *version) {
    printf(version ? "%s %s\n" : "%s\n", word, version);
    return fflush(stdout) ? 1 : 0;
}

static int check(void) {
    Release release;
    wchar_t path[MAX_PATH * 2];
    if (!latest(&release) || !staged(path, MAX_PATH * 2)) return 1;
    if (!newer(release.version)) {
        DeleteFileW(path);
        return say("none", NULL);
    }
    if (!release.digest[0]) return say("manual", release.version);
    return say(has_digest(path, release.digest) ? "ready" : "offer", release.version);
}

typedef struct {
    FILE *file;
    unsigned long long got, told;
} Download;

static int land(const void *bytes, DWORD count, unsigned long long all, void *into) {
    Download *download = into;
    if (fwrite(bytes, 1, count, download->file) != count) return 0;
    download->got += count;
    unsigned long long percent = all ? download->got * 100 / all : 0;
    if (percent == download->told) return 1;
    download->told = percent;
    printf("%llu\n", percent);
    return !fflush(stdout);
}

static int fetch(void) {
    Release release;
    wchar_t path[MAX_PATH * 2];
    if (!latest(&release) || !staged(path, MAX_PATH * 2)) return 1;
    if (!newer(release.version) || !release.digest[0]) return 1;
    Download download = { .file = _wfopen(path, L"wb") };
    if (!download.file) return 1;
    int good = get(release.url, land, &download);
    good = !fclose(download.file) && good && has_digest(path, release.digest);
    if (good) return say("ready", release.version);
    DeleteFileW(path);
    return 1;
}

static int launch(const wchar_t *program, wchar_t *line, DWORD wait) {
    STARTUPINFOW start = { .cb = sizeof start };
    PROCESS_INFORMATION started;
    if (!CreateProcessW(program, line, NULL, NULL, FALSE, DETACHED_PROCESS, NULL, NULL, &start, &started)) return 0;
    if (wait) WaitForSingleObject(started.hProcess, wait);
    CloseHandle(started.hThread);
    CloseHandle(started.hProcess);
    return 1;
}

static int install(void) {
    Release release;
    wchar_t setup[MAX_PATH * 2], self[MAX_PATH], copy[MAX_PATH * 2], line[MAX_PATH * 4];
    if (!latest(&release) || !staged(setup, MAX_PATH * 2)) return 1;
    if (!newer(release.version) || !release.digest[0] || !has_digest(setup, release.digest)) return 1;
    DWORD length = GetModuleFileNameW(NULL, self, MAX_PATH);
    if (!length || length >= MAX_PATH) return 1;
    _snwprintf(copy, MAX_PATH * 2, L"%ls.run.exe", setup);
    if (!CopyFileW(self, copy, FALSE)) return 1;
    wchar_t *name = wcsrchr(self, L'\\');
    if (!name) return 1;
    *name = 0;
    _snwprintf(line, MAX_PATH * 4, L"\"%ls\" run %hs \"%ls\"", copy, release.digest, self);
    return launch(copy, line, 0) ? say("done", NULL) : 1;
}

static int app_open(void) {
    HANDLE door = OpenMutexW(SYNCHRONIZE, FALSE, APP_MUTEX);
    if (door) CloseHandle(door);
    return door != NULL;
}

static int finish(const char *digest, const wchar_t *folder) {
    wchar_t setup[MAX_PATH * 2], app[MAX_PATH * 2], line[MAX_PATH * 3];
    for (int i = 0; i < 300 && app_open(); i++) Sleep(200);
    if (app_open() || !staged(setup, MAX_PATH * 2) || !has_digest(setup, digest)) return 1;
    _snwprintf(line, MAX_PATH * 3, L"\"%ls\" /VERYSILENT /SUPPRESSMSGBOXES /NORESTART", setup);
    int good = launch(setup, line, 600000);
    _snwprintf(app, MAX_PATH * 2, L"%ls\\BloodyTube.exe", folder);
    _snwprintf(line, MAX_PATH * 3, L"\"%ls\"", app);
    return launch(app, line, 0) && good ? 0 : 1;
}

static int page(void) { return (INT_PTR)ShellExecuteW(NULL, L"open", L"" PAGE, NULL, NULL, SW_SHOWNORMAL) > 32 ? 0 : 1; }

int main(int argc, char **argv) {
    (void)_setmode(_fileno(stdout), _O_BINARY);
    const char *verb = argc == 2 ? argv[1] : "";
    if (argc == 4 && !strcmp(argv[1], "run")) {
        int count = 0;
        wchar_t **words = CommandLineToArgvW(GetCommandLineW(), &count);
        return words && count == 4 ? finish(argv[2], words[3]) : 2;
    }
    if (!strcmp(verb, "check")) return check();
    if (!strcmp(verb, "fetch")) return fetch();
    if (!strcmp(verb, "install")) return install();
    return !strcmp(verb, "page") ? page() : 2;
}
