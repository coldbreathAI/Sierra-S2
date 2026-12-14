// Run from the project root with python3 port/switch2/tests/check_options.py.
// Only display hooks and platform services are stubbed. The INI writer,
// switches, defaults and recovery code come from the production sources.
#include "platform.h"
#include "safe_replace.h"
#include "Core/SierraFixes.h"
#include "Core/SierraOptions.h"
#include "Core/SierraVisual.h"
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#define CHECK(test) do { if (!(test)) { \
    fprintf(stderr, "options.cpp:%d failed: %s\n", __LINE__, #test); exit(1); \
} } while (0)

const char *PortUserDirectory() { return "."; }
extern "C" void PortSwitchQuerySysInfo(int *, int *, double *, double *, double *) {}

static int appliedProfile = -1;
static int appliedMask = 0;
static int applications = 0;

void SierraVisual::SetProfile(int profile)
{
    CHECK(profile >= 0 && profile <= 2);
    appliedProfile = profile;
    ++applications;
}

void SierraFixes::Set(int index, bool enabled)
{
    CHECK(index >= 0 && index < Count);
    if (enabled) appliedMask |= 1 << index;
    else appliedMask &= ~(1 << index);
    ++applications;
}

static void expect(int profile, bool intro, int mask)
{
    CHECK(SierraOptions::Profile() == profile);
    CHECK(appliedProfile == profile);
    CHECK(SierraOptions::Intro() == intro);
    CHECK(appliedMask == mask);
}

// Fail the selected operation without changing permissions or mounting an SD.
static bool failFlush, failInstall, failRollback, failClose, failRead, failReadOpen;
static int faults;

// Use a real short/erroring stdio stream. Wrapping fread directly would
// miss the checked libc entry point used in some sanitizer builds.
static ssize_t shortRead(void *cookie, char *out, size_t size)
{
    FILE *source = static_cast<FILE *>(cookie);
    if (ftell(source) > 0) {
        ++faults;
        errno = EIO;
        return -1;
    }
    return fread(out, 1, size < 32 ? size : 32, source);
}
static int closeSource(void *cookie) { return fclose(static_cast<FILE *>(cookie)); }

extern "C" FILE *__real_fopen(const char *, const char *);
extern "C" FILE *__wrap_fopen(const char *path, const char *mode)
{
    if (failReadOpen && mode[0] == 'r' && !strcmp(path, "./settings.ini")) {
        ++faults;
        errno = EACCES;
        return NULL;
    }
    FILE *file = __real_fopen(path, mode);
    if (file && failRead && mode[0] == 'r' && !strcmp(path, "./settings.ini")) {
        cookie_io_functions_t callbacks = {shortRead, NULL, NULL, closeSource};
        FILE *stream = fopencookie(file, "r", callbacks);
        CHECK(stream);
        return stream;
    }
    return file;
}

extern "C" int __real_fclose(FILE *);
extern "C" int __wrap_fclose(FILE *file)
{
    const int result = __real_fclose(file);
    if (!failClose) return result;
    ++faults;
    errno = EIO;
    return EOF;
}

extern "C" int __real_fflush(FILE *);
extern "C" int __wrap_fflush(FILE *file)
{
    if (failFlush && file && file != stdout && file != stderr) {
        ++faults;
        errno = ENOSPC;
        return EOF;
    }
    return __real_fflush(file);
}

extern "C" int __real_rename(const char *, const char *);
extern "C" int __wrap_rename(const char *from, const char *to)
{
    if ((failInstall && !strcmp(from, "./settings.ini.new")) ||
        (failRollback && !strcmp(from, "./settings.ini.pending"))) {
        ++faults;
        errno = EIO;
        return -1;
    }
    return __real_rename(from, to);
}

static std::string cached(const char *key)
{
    char out[128];
    return PortSettingsGetString("Sierra", key, out, sizeof(out)) ? out : "<absent>";
}

static void rejectChange(int operation, int profile, bool intro, int mask)
{
    using namespace SierraOptions;
    const std::string p = cached("Profile"), in = cached("Intro"), m = cached("FixMask");
    const int before = applications;
    switch (operation) {
    case 0: CHECK(!CycleProfile(1)); break;
    case 1: CHECK(!ToggleIntro()); break;
    case 2: CHECK(!ToggleFix(1)); break;
    case 3: CHECK(!RestoreFixes()); break;
    default: CHECK(false);
    }
    CHECK(applications == before);
    CHECK(cached("Profile") == p && cached("Intro") == in && cached("FixMask") == m);
    expect(profile, intro, mask);
    Init();
    expect(profile, intro, mask);
}

int main(int argc, char **argv)
{
    using namespace SierraOptions;
    CHECK(argc == 5);
    // The launcher creates this sentinel only in its private temporary directory.
    FILE *marker = fopen(".sierra-options-test", "r");
    CHECK(marker != NULL);
    fclose(marker);
    const std::string mode = argv[1];
    const int profile = atoi(argv[2]), mask = atoi(argv[4]);
    const bool intro = atoi(argv[3]) != 0;
#ifdef __SWITCH__
    // paths.cpp performs this before the first load on the console.
    SierraFiles::Disk disk;
    failRollback = mode == "read-pending";
    CHECK(SierraFiles::recover(disk, "./settings.ini") != failRollback);
#endif
    if (mode.find("read-") == 0) {
        failRead = mode == "read-short";
        failReadOpen = mode == "read-denied";
        failClose = mode == "read-close";
        Init();
        expect(1, true, 15);
        CHECK(!CycleProfile(1) && !ToggleIntro());
        PortSettingsSetString("Other", "Keep", "should not persist");
        CHECK(cached("Profile") == "<absent>");
        if (mode == "read-huge") return 0;
        CHECK(faults > 0);
        failRead = failReadOpen = failClose = failRollback = false;
#ifdef __SWITCH__
        CHECK(SierraFiles::recover(disk, "./settings.ini"));
#endif
        Init();
        expect(profile, intro, mask);
        return 0;
    }
    Init();
    CHECK(applications == 1 + SierraFixes::Count);
    expect(profile, intro, mask);
    if (mode == "read") return 0;
    if (mode == "invalid") {
        CHECK(!ToggleFix(-1) && !ToggleFix(SierraFixes::Count));
        CHECK(!ToggleFix(INT_MIN) && !ToggleFix(INT_MAX));
        CHECK(applications == 1 + SierraFixes::Count);
        expect(profile, intro, mask);
        return 0;
    }
    if (mode == "cycle") {
        expect(1, true, 15);
        SetEditionMount(true, false);
        CHECK(CycleProfile(1) && Profile() == 2 && PendingProfile());
        CHECK(ActiveProfile() == 1 && appliedProfile == 1);
        CHECK(CycleProfile(-1) && !PendingProfile() && Profile() == 1);
        CHECK(CycleProfile(1));
        Init();
        SetEditionMount(true, true);
        CHECK(CycleProfile(1) && Profile() == 0 && PendingProfile());
        CHECK(CycleProfile(1) && Profile() == 1 && PendingProfile());
        CHECK(appliedProfile == 2 && ActiveProfile() == 2);
        CHECK(CycleProfile(1) && Profile() == 2 && !PendingProfile());
        CHECK(CycleProfile(-1));
        Init();
        expect(1, true, 15);
        const int steps[] = {2, 0, 1, 0, 2, 1, 2};
        for (int i = 0; i < 7; ++i) {
            CHECK(CycleProfile(i >= 3 && i < 6 ? -1 : 1));
            expect(steps[i], true, 15);
        }
        CHECK(!Sharp() && ToggleSharp() && Sharp());
        CHECK(cached("SharpPS2") == "1");
        CHECK(ToggleSharp() && !Sharp());
        CHECK(ToggleIntro());
        // A Gray code visits all 16 masks, one real toggle per transition.
        int last = 15;
        for (int i = 1; i < 16; ++i) {
            const int next = 15 ^ i ^ (i >> 1);
            int bit = 0;
            while ((1 << bit) != (next ^ last)) ++bit;
            CHECK(ToggleFix(bit));
            expect(2, false, next);
            last = next;
        }
        CHECK(ToggleFix(0));
        expect(2, false, 6);
        return 0;
    }
    if (mode == "restore") {
        CHECK(RestoreFixes());
        expect(profile, intro, 15);
        return 0;
    }
    failFlush = mode == "flush";
    failClose = mode == "close";
    failInstall = mode == "install" || mode == "defer";
    failRollback = mode == "defer";
    CHECK(failFlush || failClose || failInstall || mode == "open");
    const int attempts = failRollback ? 1 : 4;
    for (int i = 0; i < attempts; ++i) rejectChange(i, profile, intro, mask);
    if (!failRollback) {
        char original[64], after[64];
        const bool present = PortSettingsGetString("Other", "Keep", original, sizeof(original));
        PortSettingsSetString("Other", "Keep", "new");
        PortSettingsSetInt("Other", "NewInt", 7);
        CHECK(PortSettingsGetString("Other", "Keep", after, sizeof(after)) == present);
        CHECK(!present || !strcmp(original, after));
        CHECK(!PortSettingsGetString("Other", "NewInt", after, sizeof(after)));
    }
    CHECK(faults == (mode == "open" ? 0 : attempts + (failRollback ? 1 : 2)));
    return 0;
}
