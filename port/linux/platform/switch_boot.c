#ifdef __SWITCH__
#include <SDL.h>
#include <GLES2/gl2.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <malloc.h>
#include <math.h>
#include <time.h>
#include <switch.h>

#ifndef __SWITCH2__
// Naikkan transfermem nvdrv dari default 8MB ke 16MB untuk cegah crash Mesa/Nouveau saat streaming/teleport
u32 __nx_nv_transfermem_size = 0x1000000;
#endif

extern void PortSwitchLog(const char *format, ...);

// ============================================================================
// Nintendo Switch HD Rumble Subsystem (libnx HidVibrationDeviceHandle)
// ============================================================================

enum
{
    SWITCH_RUMBLE_GENERIC      = 0,
    SWITCH_RUMBLE_WEAPON_LIGHT = 1,
    SWITCH_RUMBLE_WEAPON_HEAVY = 2,
    SWITCH_RUMBLE_EXPLOSION    = 3,
    SWITCH_RUMBLE_COLLISION    = 4,
    SWITCH_RUMBLE_OFFROAD      = 5,
};

enum
{
    VIB_TARGET_NONE      = 0,
    VIB_TARGET_HANDHELD  = 1,
    VIB_TARGET_FULLKEY   = 2,
    VIB_TARGET_JOY_DUAL  = 3,
    VIB_TARGET_JOY_LEFT  = 4,
    VIB_TARGET_JOY_RIGHT = 5,
};

static bool g_vibInited    = false;
static bool g_okHandheld   = false;
static bool g_okFullKey    = false;
static bool g_okJoyDual    = false;
static bool g_okJoyLeft    = false;
static bool g_okJoyRight   = false;

static HidVibrationDeviceHandle g_vibHandheld[2];
static HidVibrationDeviceHandle g_vibFullKey[2];
static HidVibrationDeviceHandle g_vibJoyDual[2];
static HidVibrationDeviceHandle g_vibJoyLeft[1];
static HidVibrationDeviceHandle g_vibJoyRight[1];

static int  g_activeTarget = VIB_TARGET_NONE;
static bool g_isVibrating  = false;
static int  g_nextHint     = SWITCH_RUMBLE_GENERIC;

static int      g_impProfile = SWITCH_RUMBLE_GENERIC;
static float    g_impIntensity = 0.0f;
static uint64_t g_impStartMs = 0;
static uint64_t g_impEndMs   = 0;

static float g_contLowAmp   = 0.0f;
static float g_contLowFreq  = 160.0f;
static float g_contHighAmp  = 0.0f;
static float g_contHighFreq = 320.0f;

static HidVibrationValue g_lastSentVal = { 0.0f, 160.0f, 0.0f, 320.0f };
static uint64_t          g_lastSendMs  = 0;

static uint64_t GetMonotonicMs(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000ull + (uint64_t)(ts.tv_nsec / 1000000L);
}

static float ClampF(float v, float lo, float hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static void SendToTarget(int target, const HidVibrationValue *val)
{
    HidVibrationValue pair[2];
    pair[0] = *val;
    pair[1] = *val;

    switch (target) {
    case VIB_TARGET_HANDHELD:
        if (g_okHandheld)
            hidSendVibrationValues(g_vibHandheld, pair, 2);
        break;
    case VIB_TARGET_FULLKEY:
        if (g_okFullKey)
            hidSendVibrationValues(g_vibFullKey, pair, 2);
        break;
    case VIB_TARGET_JOY_DUAL:
        if (g_okJoyDual)
            hidSendVibrationValues(g_vibJoyDual, pair, 2);
        break;
    case VIB_TARGET_JOY_LEFT:
        if (g_okJoyLeft)
            hidSendVibrationValues(g_vibJoyLeft, pair, 1);
        break;
    case VIB_TARGET_JOY_RIGHT:
        if (g_okJoyRight)
            hidSendVibrationValues(g_vibJoyRight, pair, 1);
        break;
    default:
        break;
    }
}

static int SelectActiveVibTarget(void)
{
    u32 sNo1 = hidGetNpadStyleSet(HidNpadIdType_No1);
    u32 sHh  = hidGetNpadStyleSet(HidNpadIdType_Handheld);

    // Wireless / USB Player 1 takes priority when connected (Docked, Tabletop, or ProCon in Handheld)
    if ((sNo1 & HidNpadStyleTag_NpadFullKey) && g_okFullKey)
        return VIB_TARGET_FULLKEY;
    if ((sNo1 & HidNpadStyleTag_NpadJoyDual) && g_okJoyDual)
        return VIB_TARGET_JOY_DUAL;
    if ((sHh & HidNpadStyleTag_NpadHandheld) && g_okHandheld)
        return VIB_TARGET_HANDHELD;
    if ((sNo1 & HidNpadStyleTag_NpadJoyLeft) && g_okJoyLeft)
        return VIB_TARGET_JOY_LEFT;
    if ((sNo1 & HidNpadStyleTag_NpadJoyRight) && g_okJoyRight)
        return VIB_TARGET_JOY_RIGHT;
    if (appletGetOperationMode() == AppletOperationMode_Handheld && g_okHandheld)
        return VIB_TARGET_HANDHELD;
    return VIB_TARGET_NONE;
}

void PortSwitchRumbleInit(void)
{
    if (g_vibInited)
        return;
    g_vibInited = true;

    Result rcHh = hidInitializeVibrationDevices(g_vibHandheld, 2, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld);
    Result rcFk = hidInitializeVibrationDevices(g_vibFullKey,  2, HidNpadIdType_No1,      HidNpadStyleTag_NpadFullKey);
    Result rcJd = hidInitializeVibrationDevices(g_vibJoyDual,  2, HidNpadIdType_No1,      HidNpadStyleTag_NpadJoyDual);
    Result rcJl = hidInitializeVibrationDevices(g_vibJoyLeft,  1, HidNpadIdType_No1,      HidNpadStyleTag_NpadJoyLeft);
    Result rcJr = hidInitializeVibrationDevices(g_vibJoyRight, 1, HidNpadIdType_No1,      HidNpadStyleTag_NpadJoyRight);

    g_okHandheld = R_SUCCEEDED(rcHh);
    g_okFullKey  = R_SUCCEEDED(rcFk);
    g_okJoyDual  = R_SUCCEEDED(rcJd);
    g_okJoyLeft  = R_SUCCEEDED(rcJl);
    g_okJoyRight = R_SUCCEEDED(rcJr);

    HidVibrationValue neutral = { 0.0f, 160.0f, 0.0f, 320.0f };
    SendToTarget(VIB_TARGET_HANDHELD,  &neutral);
    SendToTarget(VIB_TARGET_FULLKEY,   &neutral);
    SendToTarget(VIB_TARGET_JOY_DUAL,  &neutral);
    SendToTarget(VIB_TARGET_JOY_LEFT,  &neutral);
    SendToTarget(VIB_TARGET_JOY_RIGHT, &neutral);

    PortSwitchLog("[HDRumble] Initialized handles: handheld=%d fullkey=%d joydual=%d joyL=%d joyR=%d",
                  g_okHandheld ? 1 : 0, g_okFullKey ? 1 : 0, g_okJoyDual ? 1 : 0,
                  g_okJoyLeft ? 1 : 0, g_okJoyRight ? 1 : 0);
}

void PortSwitchRumbleHint(int profile)
{
    g_nextHint = profile;
}

void PortSwitchRumbleStop(void)
{
    g_impIntensity = 0.0f;
    g_impEndMs     = 0;
    g_contLowAmp   = 0.0f;
    g_contHighAmp  = 0.0f;
    g_nextHint     = SWITCH_RUMBLE_GENERIC;

    if (!g_vibInited)
        return;

    HidVibrationValue neutral = { 0.0f, 160.0f, 0.0f, 320.0f };
    if (g_isVibrating || g_activeTarget != VIB_TARGET_NONE) {
        SendToTarget(VIB_TARGET_HANDHELD,  &neutral);
        SendToTarget(VIB_TARGET_FULLKEY,   &neutral);
        SendToTarget(VIB_TARGET_JOY_DUAL,  &neutral);
        SendToTarget(VIB_TARGET_JOY_LEFT,  &neutral);
        SendToTarget(VIB_TARGET_JOY_RIGHT, &neutral);
    }
    g_lastSentVal = neutral;
    g_isVibrating = false;
}

void PortSwitchRumbleTrigger(int profile, float intensity, int durationMs)
{
    if (!g_vibInited)
        PortSwitchRumbleInit();

    if (profile < 0)
        profile = g_nextHint;
    g_nextHint = SWITCH_RUMBLE_GENERIC;

    if (intensity <= 0.001f || durationMs <= 0) {
        g_impIntensity = 0.0f;
        g_impEndMs = 0;
        return;
    }

    intensity = ClampF(intensity, 0.05f, 1.0f);

    // Clamp per-profile duration so rapid gunshots stay crisp while heavy impacts resonate cleanly
    switch (profile) {
    case SWITCH_RUMBLE_WEAPON_LIGHT:
        if (durationMs < 40) durationMs = 40;
        if (durationMs > 85) durationMs = 85;
        break;
    case SWITCH_RUMBLE_WEAPON_HEAVY:
        if (durationMs < 130) durationMs = 130;
        if (durationMs > 210) durationMs = 210;
        break;
    case SWITCH_RUMBLE_EXPLOSION:
        if (durationMs < 240) durationMs = 240;
        if (durationMs > 380) durationMs = 380;
        break;
    case SWITCH_RUMBLE_COLLISION:
        if (durationMs < 95)  durationMs = 95;
        if (durationMs > 260) durationMs = 260;
        break;
    case SWITCH_RUMBLE_OFFROAD:
        if (durationMs < 45)  durationMs = 45;
        if (durationMs > 110) durationMs = 110;
        break;
    default:
        if (durationMs < 50)  durationMs = 50;
        if (durationMs > 300) durationMs = 300;
        break;
    }

    uint64_t now = GetMonotonicMs();

    // Let fresh weapon shots re-trigger immediately for crisp per-bullet cadence; otherwise keep stronger impulse
    bool isWeapon = (profile == SWITCH_RUMBLE_WEAPON_LIGHT || profile == SWITCH_RUMBLE_WEAPON_HEAVY);
    if (now < g_impEndMs && !isWeapon) {
        float rem = (float)(g_impEndMs - now) / (float)(g_impEndMs > g_impStartMs ? (g_impEndMs - g_impStartMs) : 1);
        float curEff = g_impIntensity * ClampF(rem, 0.0f, 1.0f);
        // Do not let subtle off-road bumps override an active explosion or crash thud
        if (profile == SWITCH_RUMBLE_OFFROAD && g_impProfile != SWITCH_RUMBLE_OFFROAD && curEff > 0.12f)
            return;
        if (intensity < curEff * 0.85f)
            return;
    }

    g_impProfile   = profile;
    g_impIntensity = intensity;
    g_impStartMs   = now;
    g_impEndMs     = now + (uint64_t)durationMs;
}

void PortSwitchRumbleSetContinuous(float lowAmp, float lowFreq, float highAmp, float highFreq)
{
    g_contLowAmp   = ClampF(lowAmp, 0.0f, 0.35f);
    g_contLowFreq  = ClampF(lowFreq, 45.0f, 220.0f);
    g_contHighAmp  = ClampF(highAmp, 0.0f, 0.25f);
    g_contHighFreq = ClampF(highFreq, 160.0f, 500.0f);
}

void PortSwitchRumbleUpdate(int allowVibration)
{
    if (!g_vibInited)
        PortSwitchRumbleInit();

    if (!allowVibration) {
        if (g_isVibrating || g_impEndMs != 0 || g_contLowAmp > 0.0f || g_contHighAmp > 0.0f)
            PortSwitchRumbleStop();
        return;
    }

    uint64_t now = GetMonotonicMs();
    static uint64_t s_lastTargetCheckMs = 0;
    int target = g_activeTarget;
    if (target == VIB_TARGET_NONE || (now - s_lastTargetCheckMs) >= 250) {
        target = SelectActiveVibTarget();
        s_lastTargetCheckMs = now;
    }
    if (target != g_activeTarget) {
        if (g_activeTarget != VIB_TARGET_NONE) {
            HidVibrationValue neutral = { 0.0f, 160.0f, 0.0f, 320.0f };
            SendToTarget(g_activeTarget, &neutral);
        }
        g_activeTarget = target;
    }

    if (target == VIB_TARGET_NONE)
        return;

    float impLowAmp = 0.0f, impLowFreq = 160.0f;
    float impHighAmp = 0.0f, impHighFreq = 320.0f;

    if (now < g_impEndMs && g_impEndMs > g_impStartMs && g_impIntensity > 0.0f) {
        float env = (float)(g_impEndMs - now) / (float)(g_impEndMs - g_impStartMs);
        env = ClampF(env, 0.0f, 1.0f);
        float fastEnv = env * env;
        float s = g_impIntensity;

        switch (g_impProfile) {
        case SWITCH_RUMBLE_WEAPON_LIGHT:
            // Sharp high-frequency snap + tight mid-low kick per shot
            impLowFreq  = 170.0f;
            impLowAmp   = (0.20f + 0.26f * s) * fastEnv;
            impHighFreq = 340.0f + 40.0f * s;
            impHighAmp  = (0.42f + 0.38f * s) * fastEnv;
            break;
        case SWITCH_RUMBLE_WEAPON_HEAVY:
            // Punchy shotgun / sniper / launcher low-frequency recoil + crisp initial crack
            impLowFreq  = 105.0f;
            impLowAmp   = (0.55f + 0.32f * s) * env;
            impHighFreq = 235.0f;
            impHighAmp  = (0.42f + 0.30f * s) * fastEnv;
            break;
        case SWITCH_RUMBLE_EXPLOSION:
            // Deep sub-resonant boom sweeping slightly downward as blast settles
            impLowFreq  = 68.0f + 22.0f * env;
            impLowAmp   = 0.90f * s * env;
            impHighFreq = 185.0f;
            impHighAmp  = 0.48f * s * fastEnv;
            break;
        case SWITCH_RUMBLE_COLLISION:
            // Heavy low-frequency impact thud scaled by crash intensity
            impLowFreq  = 86.0f + 26.0f * s;
            impLowAmp   = (0.26f + 0.62f * s) * env;
            impHighFreq = 205.0f;
            impHighAmp  = (0.14f + 0.36f * s) * fastEnv;
            break;
        case SWITCH_RUMBLE_OFFROAD:
            // Tactile low-frequency suspension & rough terrain rumble
            impLowFreq  = 68.0f + 42.0f * s;
            impLowAmp   = (0.06f + 0.22f * s) * env;
            impHighFreq = 190.0f;
            impHighAmp  = (0.02f + 0.07f * s) * fastEnv;
            break;
        default:
            impLowFreq  = 130.0f;
            impLowAmp   = (0.18f + 0.56f * s) * env;
            impHighFreq = 260.0f;
            impHighAmp  = (0.14f + 0.38f * s) * env;
            break;
        }
    } else {
        g_impEndMs = 0;
        g_impIntensity = 0.0f;
    }

    // Mix transient impulse with continuous vehicle engine / off-road layer
    HidVibrationValue out;
    if (impLowAmp >= g_contLowAmp) {
        out.amp_low  = ClampF(impLowAmp, 0.0f, 0.92f);
        out.freq_low = impLowAmp > 0.004f ? impLowFreq : 160.0f;
    } else {
        out.amp_low  = ClampF(g_contLowAmp, 0.0f, 0.92f);
        out.freq_low = g_contLowFreq;
    }

    if (impHighAmp >= g_contHighAmp) {
        out.amp_high  = ClampF(impHighAmp, 0.0f, 0.88f);
        out.freq_high = impHighAmp > 0.004f ? impHighFreq : 320.0f;
    } else {
        out.amp_high  = ClampF(g_contHighAmp, 0.0f, 0.88f);
        out.freq_high = g_contHighFreq;
    }

    // Clear continuous state for next frame (re-fed every active gameplay frame by CPad::Update)
    g_contLowAmp  = 0.0f;
    g_contHighAmp = 0.0f;

    bool activeNow = (out.amp_low > 0.004f || out.amp_high > 0.004f);
    if (!activeNow) {
        if (g_isVibrating) {
            HidVibrationValue neutral = { 0.0f, 160.0f, 0.0f, 320.0f };
            SendToTarget(target, &neutral);
            g_lastSentVal = neutral;
            g_isVibrating = false;
            g_lastSendMs  = now;
        }
        return;
    }

    float dLow  = fabsf(out.amp_low  - g_lastSentVal.amp_low);
    float dHigh = fabsf(out.amp_high - g_lastSentVal.amp_high);
    float dFLow = fabsf(out.freq_low - g_lastSentVal.freq_low);
    if (!g_isVibrating || ((now - g_lastSendMs) >= 50 && (dLow > 0.012f || dHigh > 0.012f || dFLow > 4.0f || (now - g_lastSendMs) >= 100))) {
        SendToTarget(target, &out);
        g_lastSentVal = out;
        g_isVibrating = true;
        g_lastSendMs  = now;
    }
}

void PortSwitchQuerySysInfo(int *outAppletType, int *outDocked,
                            double *outFreeMB, double *outUsedMB, double *outTotalMB)
{
    u64 totalMem = 0, usedMem = 0;
    svcGetInfo(&totalMem, InfoType_TotalMemorySize, CUR_PROCESS_HANDLE, 0);
    svcGetInfo(&usedMem, InfoType_UsedMemorySize, CUR_PROCESS_HANDLE, 0);
    struct mallinfo mi = mallinfo();
    u64 freeArena = mi.fordblks > 0 ? (u64)mi.fordblks : 0;
    u64 unmapped = totalMem > usedMem ? (totalMem - usedMem) : 0;
    u64 freeBytes = unmapped + freeArena;
    u64 usedBytes = totalMem > freeBytes ? (totalMem - freeBytes) : usedMem;
    if (outAppletType)
        *outAppletType = (int)appletGetAppletType();
    if (outDocked)
        *outDocked = (appletGetOperationMode() == AppletOperationMode_Console) ? 1 : 0;
    if (outFreeMB)
        *outFreeMB = (double)freeBytes / (1024.0 * 1024.0);
    if (outUsedMB)
        *outUsedMB = (double)usedBytes / (1024.0 * 1024.0);
    if (outTotalMB)
        *outTotalMB = (double)totalMem / (1024.0 * 1024.0);
}

// Keep the game loading path free of fixed sleeps or diagnostic splash screens.
void PortSwitchBootSplashGL(void *sdlWindow)
{
    PortSwitchRumbleStop();
    if (!sdlWindow) return;
    glClearColor(0.f, 0.f, 0.f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT);
    SDL_GL_SwapWindow((SDL_Window *)sdlWindow);
}

void PortSwitchShutdownSplashGL(void *sdlWindow)
{
    (void)sdlWindow;
    PortSwitchRumbleStop();
}

// Reached before SDL or EGL takes ownership of the display.
void SierraMissingFile(const char *file)
{
    if (!consoleInit(NULL)) return;
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);
    printf("\n\n    GTA SAN ANDREAS     /     SIERRA S2\n\n");
    if (file) printf("    Could not open %s\n\n", file);
    else printf("    Startup failed. Check user/sierra.log and stderr.txt.\n\n");
    printf("    Copy the entire switch folder to the root of your SD card.\n");
    printf("    Make sure your game files are in /switch/SierraSA/\n");
    printf("    Keep the user folder. It contains your saved games.\n\n");
    printf("    Press B or + to exit.\n");
    while (appletMainLoop()) {
        padUpdate(&pad);
        if (padGetButtonsDown(&pad) & (HidNpadButton_B | HidNpadButton_Plus)) break;
        consoleUpdate(NULL);
    }
    consoleExit(NULL);
}
#endif
