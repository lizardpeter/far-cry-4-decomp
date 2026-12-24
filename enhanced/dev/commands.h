// Commands for testing the game from outside (docs/enhanced-build.md, "Commands").
#pragma once

// Engine thread, once a frame. With commands=1 in fc4_enhanced.ini, runs the lines of fc4_command.txt next to the game's
// exe, if there is one, and deletes it.
void RunDevCommands();
