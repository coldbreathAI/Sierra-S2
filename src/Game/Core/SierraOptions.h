#pragma once

// Settings are applied by the game thread only, after committing to disk.
namespace SierraOptions {
void Init();
int Profile();
int ActiveProfile();
void SetEditionMount(bool available, bool active);
bool PendingProfile();
bool Intro();
bool Sharp();
bool ToggleSharp();
bool CycleProfile(int direction);
bool ToggleIntro();
bool ToggleFix(int index);
bool RestoreFixes();
}
