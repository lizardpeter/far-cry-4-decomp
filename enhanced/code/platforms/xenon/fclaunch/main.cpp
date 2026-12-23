// P0003: there is no Uplay DLL check. RunGame calls VerifyUplayDll before anything else; the original looks up
// uplay_r1_loader64.dll in the process, compares its path and calls exit(-1) when it is missing or unreadable.
// Nothing else calls it, so it becomes a no-op and the game starts with no Uplay loader present.

// 1819A70F0
void VerifyUplayDll() {}
