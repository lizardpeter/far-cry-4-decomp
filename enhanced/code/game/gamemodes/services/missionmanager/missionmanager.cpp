#include "runtime/enhanced.h"

class CMissionManager {
public:
    void Cleanup();
};

// Has the assets of the running mission loaded. As far as Cleanup needs it.
struct MissionHacks {
    unsigned char m_unknown[0x18];
    bool m_isListening;  // to the mission manager; it asks to be told in its next update
    void* m_mission;     // +0x20
};
FC4_EXTERN MissionHacks* g_missionHacks __asm__("?ms_instance@HackManager@@1PEAV1@EA");

FC4_ORIGINAL(void, OriginalCleanup, "?Cleanup@CMissionManager@@QEAAXXZ", CMissionManager* self);

// P0171 (B0263). 1809D12D0
// All missions are deleted here, and nobody is told. HackManager reads its mission in every update.
void CMissionManager::Cleanup() {
    OriginalCleanup(this);
    if (g_missionHacks) {
        g_missionHacks->m_mission = nullptr;
        g_missionHacks->m_isListening = false;
    }
}
