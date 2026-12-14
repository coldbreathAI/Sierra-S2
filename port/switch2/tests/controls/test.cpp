// Exercise the real Switch code paths of ControllerConfig.cpp and Pad.cpp.
// Only frontend, display text and vibration services are stand-ins.
#include "Core/SierraPad.h"
#include "Core/Pad.h"
#include "FrontEnd/Frontend.h"
#include "FrontEnd/menusystem.h"
#include "Text/messages.h"
#include "Text/text.h"
#include "Peds/PedIntelligence.h"
#include "win/win.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

CText TheText;
CText::CText() {}
CText::~CText() {}
void CKeyArray::Unload() {}
void CData::Unload() {}
char *CText::Get(const char *) { assert(false); return NULL; }
void CMessages::InsertNumberInString(char *, Int32, Int32, Int32, Int32, Int32, Int32, char *) { assert(false); }
CTaskSimpleUseGun *CPedIntelligence::GetTaskUseGun() const { return NULL; }
CTask *CTaskManager::GetSimplestActiveTask() const { return NULL; }
CSprite2d::CSprite2d() {}
CSprite2d::~CSprite2d() {}
CMenuManager FrontEndMenuManager;
CMenuManager::CMenuManager() {}
CMenuManager::~CMenuManager() {}
CJoySticks AllValidWinJoys;
CJoySticks::CJoySticks() {}
extern "C" void PortSwitchRumbleStop() {}
uint8 CMenuSystem::num_menus_in_use = 0;
void CMenuSystem::Initialise() { num_menus_in_use = 1; }
void CMenuSystem::SwitchOffMenu(uint8) { num_menus_in_use = 0; }
void AsciiToGxtChar(const Char *input, char *output) { strcpy(output, input); }
void CMessages::GxtStringCopy(char *dest, char *src, UInt16 maxLength)
{
    assert(strlen(src) < maxLength);
    strcpy(dest, src);
}
UInt16 CMessages::GetGxtStringLength(char *s) { return (UInt16)strlen(s); }

enum Context { Walk, Drive, Aim };
static CPad &press(Context mode, int button, int also = 0)
{
    CPad &p = *CPad::GetPad(0);
    p.OldState.Clear();
    p.NewState.Clear();
    CControllerConfigManager &m = ControlsManager;
    for (int b = button; b != 0; b = also, also = 0)
    {
        if (mode == Drive)
            m.AffectControllerStateOn_ButtonDown_Driving(b, JOY_STICK, p.NewState);
        else
        {
            m.AffectControllerStateOn_ButtonDown_FirstAndThirdPersonOnly(b, JOY_STICK, p.NewState);
            if (mode == Aim)
                m.AffectControllerStateOn_ButtonDown_FirstPersonOnly(b, JOY_STICK, p.NewState);
            else
                m.AffectControllerStateOn_ButtonDown_ThirdPersonOnly(b, JOY_STICK, p.NewState);
        }
        if (mode != Aim)
            m.AffectControllerStateOn_ButtonDown_VehicleAndThirdPersonOnly(b, JOY_STICK, p.NewState);
        m.AffectControllerStateOn_ButtonDown_AllStates(b, JOY_STICK, p.NewState);
    }
    return p;
}

static void prompt(e_ControllerAction action, const char *expected)
{
    char s[80];
    ControlsManager.GetGxtStringOfCommandKeys(action, s, sizeof(s));
    assert(!strcmp(s, expected));
}

int main()
{
    FrontEndMenuManager.m_ControlMethod = CONTROL_METHOD_JOYPAD;
    CControllerConfigManager &m = ControlsManager;
    // 0.3.0's 29 assignments, in e_ControllerAction order, independent of the migration table.
    const unsigned old[NUM_OF_CONTROLLER_ACTIONS] = {
        6,10,8,7,0,0,0,0,8,7,3,9,1,2,11,4,7,0,2,4,0,0,0,0,6,5,13,15,0,10,11,8,
        0,0,7,8,0,0,0,0,0,0,0,0,0,5,0,14,16,13,15
    };
    assert(SierraPad::Upgrade(m));
    assert(!SierraPad::Upgrade(m));
    for (int i = 0; i < NUM_OF_CONTROLLER_ACTIONS; ++i)
    {
        m.ClearSettingsAssociatedWithAction((e_ControllerAction)i, JOY_STICK);
        if (old[i])
            m.SetControllerKeyAssociatedWithAction((e_ControllerAction)i, old[i], JOY_STICK);
    }
    for (int i = 0; i < NUM_OF_CONTROLLER_ACTIONS; ++i)
    {
        CControllerConfig &c = m.ConfigurationForAction[i][JOY_STICK];
        c.m_uiActionInitiator = old[i] ? 0 : 7;
        assert(!SierraPad::Upgrade(m));
        c.m_uiActionInitiator = old[i];
    }
    const unsigned forward = m.ConfigurationForAction[GO_FORWARD][KEYBOARD].m_uiActionInitiator;
    assert(SierraPad::Upgrade(m));
    assert(!SierraPad::Upgrade(m));
    assert(m.ConfigurationForAction[GO_FORWARD][KEYBOARD].m_uiActionInitiator == forward);
    m.InitDefaultControlConfigJoyPad(16);
    assert(!SierraPad::Upgrade(m));

    assert(press(Walk, 1).NewState.ButtonCircle);
    assert(press(Walk, 2).GetSprint());
    assert(press(Walk, 3).GetJump());
    assert(press(Walk, 4).GetExitVehicle());
    assert(press(Walk, 5).CycleWeaponLeftJustDown());
    assert(press(Walk, 6).CycleWeaponRightJustDown());
    assert(press(Walk, 7).GetForceCameraBehindPlayer());
    assert(press(Walk, 7).GetDisplayVitalStats(NULL));
    assert(!press(Walk, 15).GetDisplayVitalStats(NULL));
    assert(press(Walk, 8).GetTarget());
    assert(press(Walk, 9).CycleCameraModeJustDown());
    assert(press(Walk, 10).GetDuck());
    assert(press(Walk, 11).GetLookBehindForPed());
    assert(press(Walk, 13).NewState.DPadUp);
    assert(press(Walk, 14).NewState.DPadRight);
    assert(press(Walk, 15).NewState.DPadDown);
    assert(press(Walk, 16).NewState.DPadLeft);
    assert(press(Walk, 8, 5).ShiftTargetLeftJustDown());
    assert(press(Walk, 8, 6).ShiftTargetRightJustDown());
    assert(press(Aim, 5).SniperZoomIn());
    assert(press(Aim, 6).SniperZoomOut());
    assert(press(Aim, 8, 1).GetTarget() && CPad::GetPad(0)->NewState.ButtonCircle);

    assert(press(Drive, 1).GetCarGunFired() == 1);
    assert(press(Drive, 2).GetAccelerate() == 255);
    assert(press(Drive, 3).GetBrake() == 255);
    assert(press(Drive, 4).GetExitVehicle());
    assert(!press(Drive, 5).GetBrake() && CPad::GetPad(0)->NewState.LeftShoulder2);
    assert(!press(Drive, 6).GetAccelerate() && CPad::GetPad(0)->NewState.RightShoulder2);
    assert(press(Drive, 5, 6).GetLookBehindForCar());
    assert(press(Drive, 7).GetCarGunFired() == 2 && CPad::GetPad(0)->NewState.LeftShoulder1);
    assert(press(Drive, 8).GetHandBrake() && !CPad::GetPad(0)->NewState.RightShoulder2);
    assert(press(Drive, 10).GetHorn());
    assert(press(Drive, 11).NewState.ShockButtonR);
    assert(press(Drive, 13).NewState.DPadUp);
    assert(press(Drive, 15).NewState.DPadDown);
    assert(!press(Drive, 2).GetCarGunFired());

    CPad &p = *CPad::GetPad(0);
    p.PCTempJoyState.Clear();
    m.UpdateJoyInConfigMenus_ButtonDown(1, 0);
    assert(p.PCTempJoyState.ButtonCross && !p.PCTempJoyState.ButtonCircle);
    p.PCTempJoyState.Clear();
    m.UpdateJoyInConfigMenus_ButtonDown(2, 0);
    assert(p.PCTempJoyState.ButtonTriangle && !p.PCTempJoyState.ButtonCross);
    prompt(PED_SPRINT, "~o~");
    prompt(VEHICLE_ENTER_EXIT, "~t~");
    prompt(PED_JUMPING, "~q~");
    prompt(PED_FIREWEAPON, "~x~");
    prompt(PED_CYCLE_TARGET_LEFT, "~m~");
    prompt(PED_CYCLE_TARGET_RIGHT, "~v~");
    prompt(VEHICLE_LOOKBEHIND, "~m~ + ~v~");
    prompt(PED_CENTER_CAMERA_BEHIND_PLAYER, "~k~");
    CMenuSystem::Initialise();
    prompt(PED_SPRINT, "~x~");
    prompt(VEHICLE_ENTER_EXIT, "~o~");
    CMenuSystem::SwitchOffMenu(0);
    puts("PS2 pad checks passed (stock migration, custom maps, walking, driving, zoom, menus and prompts).");
}
