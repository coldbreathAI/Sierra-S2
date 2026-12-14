#include "platform.h"
#include "Core/SierraOptions.h"
#include "Core/SierraFixes.h"
#include "Core/SierraVisual.h"

bool SierraCommitOption(const char *key, int value);

namespace SierraOptions {
namespace {
const int all = (1 << SierraFixes::Count) - 1;
int profile = 1, activeProfile = 1, mask = all;
bool hasEdition = false, mounted = false;
bool intro = true, sharp = false;
int Read(const char *name, int fallback, int top)
{
    char s[32];
    if (!PortSettingsGetString("Sierra", name, s, sizeof(s)) || !*s)
        return fallback;
    int n = 0;
    for (int i = 0; s[i]; ++i) {
        if (i >= 3 || s[i] < '0' || s[i] > '9') return fallback;
        n = n * 10 + (s[i] - '0');
        if (n > top) return fallback;
    }
    return n;
}
void SetMask(int m)
{
    mask = m;
    for (int i = 0; i < SierraFixes::Count; ++i)
        SierraFixes::Set(i, (m & (1 << i)) != 0);
}
bool ChangeMask(int m)
{
    if (!SierraCommitOption("FixMask", m)) return false;
    SetMask(m);
    return true;
}
}
void Init()
{
    hasEdition = mounted = false;
    activeProfile = profile = Read("Profile", 1, 2);
    sharp = Read("SharpPS2", 0, 1) != 0;
    intro = Read("Intro", 1, 1) != 0;
    SetMask(Read("FixMask", all, all));
    SierraVisual::SetProfile(profile);
}
int Profile() { return profile; }
int ActiveProfile() { return activeProfile; }
void SetEditionMount(bool available, bool active)
{
    hasEdition = available;
    mounted = active;
}
bool PendingProfile() { return activeProfile != profile; }
bool Intro() { return intro; }
bool Sharp() { return sharp; }
bool ToggleSharp()
{
    if (!SierraCommitOption("SharpPS2", !sharp)) return false;
    sharp = !sharp;
    return true;
}
bool CycleProfile(int direction)
{
    const int next = (profile + (direction < 0 ? 2 : 1)) % 3;
    if (!SierraCommitOption("Profile", next)) return false;
    profile = next;
    // Never mix live PC clumps with the PS2 material and lighting pipeline.
    // The streamer, TXD cache and timecycle must all start with the same set.
    if (!hasEdition || ((next == 2) == mounted)) {
        activeProfile = next;
        SierraVisual::SetProfile(activeProfile);
    }
    return true;
}
bool ToggleIntro()
{
    if (!SierraCommitOption("Intro", !intro)) return false;
    intro = !intro;
    return true;
}
bool ToggleFix(int i)
{
    return i >= 0 && i < SierraFixes::Count && ChangeMask(mask ^ (1 << i));
}
bool RestoreFixes() { return ChangeMask(all); }
}
