#pragma once

#include "controllerconfig.h"

// SDL -> DirectInput already uses the following physical ordering in window_sdl2.cpp:
// 1..4 = A (east), B (south), Y (west), X (north), 5..8 = ZL, ZR, L, R,
// 9..12 = Minus, left click, right click, Plus, 13..16 = up, right, down, left.
// Plus is the pause event, separate from the gameplay binding table.
// Positions follow the original PS2 manual, pages 03-04:
// https://media-rockstargames-com.akamaized.net/rockstargames-newsite/img/manuals/en_us/GTATrilogy_GTASA_PS2_Manual_M01.pdf
namespace SierraPad
{
struct Binding
{
    e_ControllerAction action;
    eJOY_BUTTONS button;
    eJOY_BUTTONS previous;
};

// Keep the previous column solely to recognize an untouched 0.1-0.3 installation.
// In particular, ZL/ZR no longer control the pedals, and R cannot force a sideways
// glance while the player is using the handbrake. L is contextual in CPad.
static const Binding defaults[] = {
    { PED_FIREWEAPON,                   JOYBUTTON_ONE,       JOYBUTTON_SIX },
    { VEHICLE_FIREWEAPON,               JOYBUTTON_ONE,       JOYBUTTON_TWO },
    { PED_SPRINT,                       JOYBUTTON_TWO,       JOYBUTTON_TWO },
    { VEHICLE_ACCELERATE,               JOYBUTTON_TWO,       JOYBUTTON_SIX },
    { PED_JUMPING,                      JOYBUTTON_THREE,     JOYBUTTON_ONE },
    { VEHICLE_BRAKE,                    JOYBUTTON_THREE,     JOYBUTTON_FIVE },
    { VEHICLE_ENTER_EXIT,               JOYBUTTON_FOUR,      JOYBUTTON_THREE },
    { PED_CYCLE_WEAPON_LEFT,            JOYBUTTON_FIVE,      JOYBUTTON_SEVEN },
    { PED_SNIPER_ZOOM_IN,               JOYBUTTON_FIVE,      JOYBUTTON_EIGHT },
    { VEHICLE_LOOKLEFT,                 JOYBUTTON_FIVE,      JOYBUTTON_SEVEN },
    { PED_CYCLE_WEAPON_RIGHT,           JOYBUTTON_SIX,       JOYBUTTON_EIGHT },
    { PED_SNIPER_ZOOM_OUT,              JOYBUTTON_SIX,       JOYBUTTON_SEVEN },
    { VEHICLE_LOOKRIGHT,                JOYBUTTON_SIX,       JOYBUTTON_EIGHT },
    { PED_ANSWER_PHONE,                 JOYBUTTON_SEVEN,     JOYBUTTON_SEVEN },
    { PED_FIREWEAPON_ALT,               JOYBUTTON_SEVEN,     JOYBUTTON_TEN },
    { PED_CENTER_CAMERA_BEHIND_PLAYER,  JOYBUTTON_SEVEN,     NO_JOYBUTTONS },
    { VEHICLE_FIREWEAPON_ALT,           JOYBUTTON_SEVEN,     JOYBUTTON_FOUR },
    { PED_LOCK_TARGET,                  JOYBUTTON_EIGHT,     JOYBUTTON_FIVE },
    { VEHICLE_HANDBRAKE,                JOYBUTTON_EIGHT,     JOYBUTTON_EIGHT },
    { CAMERA_CHANGE_VIEW_ALL_SITUATIONS,JOYBUTTON_NINE,      JOYBUTTON_NINE },
    { PED_DUCK,                         JOYBUTTON_TEN,       JOYBUTTON_FOUR },
    { VEHICLE_HORN,                     JOYBUTTON_TEN,       JOYBUTTON_TEN },
    { PED_LOOKBEHIND,                   JOYBUTTON_ELEVEN,    JOYBUTTON_ELEVEN },
    { TOGGLE_SUBMISSIONS,               JOYBUTTON_ELEVEN,    JOYBUTTON_ELEVEN },
    { GROUP_CONTROL_FWD,                JOYBUTTON_THIRTEEN,  JOYBUTTON_THIRTEEN },
    { VEHICLE_RADIO_STATION_UP,         JOYBUTTON_THIRTEEN,  JOYBUTTON_THIRTEEN },
    { CONVERSATION_YES,                 JOYBUTTON_FOURTEEN,  JOYBUTTON_FOURTEEN },
    { GROUP_CONTROL_BWD,                JOYBUTTON_FIFTHTEEN, JOYBUTTON_FIFTHTEEN },
    { VEHICLE_RADIO_STATION_DOWN,       JOYBUTTON_FIFTHTEEN, JOYBUTTON_FIFTHTEEN },
    { CONVERSATION_NO,                  JOYBUTTON_SIXTEEN,   JOYBUTTON_SIXTEEN }
};
static const unsigned count = sizeof(defaults) / sizeof(defaults[0]);

static inline void SetDefaults(CControllerConfigManager &manager)
{
    for (int a = 0; a < NUM_OF_CONTROLLER_ACTIONS; ++a)
        manager.ClearSettingsAssociatedWithAction((e_ControllerAction)a, JOY_STICK);
    for (unsigned i = 0; i < count; ++i)
        manager.SetControllerKeyAssociatedWithAction(defaults[i].action, defaults[i].button, JOY_STICK);
}

// Match *every* action, including unbound ones. A single user change, addition
// or removal is enough to preserve a customized layout, regardless of INI flags.
static inline bool Upgrade(CControllerConfigManager &manager)
{
    unsigned prior[NUM_OF_CONTROLLER_ACTIONS] = {};
    for (unsigned i = 0; i < count; ++i)
        prior[defaults[i].action] = defaults[i].previous;
    bool empty = true;
    bool stock = true;
    for (int a = 0; a < NUM_OF_CONTROLLER_ACTIONS; ++a)
    {
        const unsigned key = manager.ConfigurationForAction[a][JOY_STICK].m_uiActionInitiator;
        empty &= key == NO_JOYBUTTONS;
        stock &= key == prior[a];
    }
    if (!empty && !stock)
        return false;
    manager.InitDefaultControlConfigJoyPad(JOYBUTTON_SIXTEEN);
    return true;
}
}
