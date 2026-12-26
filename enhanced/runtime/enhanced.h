// For files under enhanced/: a function defined there with an original function's signature replaces it in the game.
#pragma once
#include "fc4.h"

// The original of a function that is replaced, to be called from its replacement:
//     FC4_ORIGINAL(void, OriginalFoo, "?Foo@CBar@@QEAAXH@Z", CBar* self, int value);
// The build refuses this if the original's first instructions can't be moved.
#define FC4_ORIGINAL(ret, alias, decorated, ...) \
    extern "C" __declspec(dllimport) ret alias(__VA_ARGS__) __asm__("original$" decorated)

// Whether a patch of records/patches.tsv is on in fc4_enhanced.ini, as all are unless they are switched off there.
bool EnhancedPatchOn(const wchar_t* patch);

// A line in fc4_enhanced.log, in EnhancedFolder().
void EnhancedLog(const char* text);
void EnhancedLog(const char* text, uint64 hex);
// <game>\Saved, with a backslash at its end: the one folder for everything the game keeps. Nothing is written anywhere else on the PC (docs/saved.md).
const wchar_t* EnhancedFolder();
// Whether that folder can be written to.
bool EnhancedCanSave();
