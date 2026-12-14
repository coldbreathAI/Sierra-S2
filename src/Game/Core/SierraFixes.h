#pragma once

// Stable settings order. These affect rendering only.
namespace SierraFixes
{
    enum
    {
        MissionTitle = 0,
        MissionResult,
        MissionHelp,
        MapCursor,
        Count
    };

    bool Enabled(int index);
    void Set(int index, bool enabled);
}
