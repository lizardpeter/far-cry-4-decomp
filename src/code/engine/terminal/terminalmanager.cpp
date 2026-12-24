// Finding and updating the terminals. Creating them isn't reconstructed yet.
#include "code/engine/terminal/terminalmanager.h"

// 180801C40  code/engine/terminal/terminalmanager.cpp:199
CTerminal* CTerminalManager::GetTerminal(unsigned int index) {
    return index < m_terminals.Size() ? m_terminals[index] : nullptr;
}

// 180801D00  code/engine/terminal/terminalmanager.cpp:281
TEntityHandle<CEntity> CTerminalManager::GetTerminalFocus(unsigned int index) {
    if (index < m_terminals.Size())
        return m_terminals[index]->GetPlayer();
    return TEntityHandle<CEntity>();
}

// 1808069B0  code/engine/terminal/terminalmanager.cpp:293
bool CTerminalManager::IsFocusedOn(EntityId id) { return GetTerminalFocusedOnEntity(id) != nullptr; }

// 1808069D0  code/engine/terminal/terminalmanager.cpp:299
bool CTerminalManager::IsFocusedOn(const TEntityHandle<CEntity>& entity) { return IsFocusedOn(entity.GetId()); }

// 180801D50  code/engine/terminal/terminalmanager.cpp:305
CTerminal* CTerminalManager::GetTerminalFocusedOnEntity(EntityId id) {
    for (uint32 i = 0; i < m_terminals.Size(); i++) {
        if (m_terminals[i]->GetPlayer().GetId() == id)
            return m_terminals[i];
    }
    return nullptr;
}

// 180801DF0  code/engine/terminal/terminalmanager.cpp:319
void CTerminalManager::Update(unsigned long updateFlags) {
    for (uint32 i = 0; i < m_terminals.Size(); i++)
        m_terminals[i]->Update(updateFlags);
    for (uint32 i = 0; i < m_additionalTerminals.Size(); i++)
        m_additionalTerminals[i]->Update(updateFlags);
    m_viewportCache->Update();
}
