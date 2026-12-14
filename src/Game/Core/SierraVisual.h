#pragma once

namespace SierraVisual
{
    // Game thread, before loading or from the menu. 0 = PC, 1 = Sierra, 2 = PS2.
    void SetProfile(int profile);
    bool UsesConsoleFilter();
    bool ConsoleGlowEnabled();
}
