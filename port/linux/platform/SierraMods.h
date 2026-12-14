#pragma once

#include <stdio.h>
#include <sys/types.h>

namespace SierraMods {
// Init once at the data root, before starting the game and its reader threads.
// The menu only writes the next boot's selection. Mounted paths stay immutable.
void Init(int profile = 1);
// Counts describe installed, compatible destinations even in other profiles.
// LightingActive is false if a normal mod overrides the edition's table.
int EditionTextures();
int EditionModels();
bool EditionLighting();
bool EditionLightingActive();
bool EditionActive();
bool EditionAvailable();
bool EditionPartial();
int Count();
const char *Name(int index);
bool Enabled(int index);
bool Active(int index);
int Files(int index);
enum Kind { Textures = 1, Lighting = 2, Data = 4, Models = 8 };
unsigned Kinds(int index);
bool AtLimit();
bool Toggle(int index);
bool DisableAll();
bool Blocked();
bool Pending();

// Read-only platform hooks. NULL means use the original file.
const char *Override(const char *name);
int ImageSlot(const char *name);
FILE *OpenDirectory(const char *name);
void ReadAsset(int slot, unsigned sector, void *buffer, size_t &bytes, off_t &offset);
}
