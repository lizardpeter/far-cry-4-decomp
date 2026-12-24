// CTerminalManager: the terminals: one for each player at this machine, and what isn't a player's.
#pragma once
#include "code/engine/terminal/terminal.h"
#include "code/engine/terminal/viewportcache.h"

class CSceneViewportList;

class CTerminalManager {
public:
    class CTerminalLifetimeListener;

    static __forceinline CTerminalManager* GetInstance() { return ms_instance; }

    bool CreateTerminals(unsigned int count);
    void DestroyTerminals(unsigned int count);
    void Update(unsigned long updateFlags);

    __forceinline unsigned int GetTerminalCount() const { return m_terminals.Size(); }
    __forceinline CTerminal* GetFirstTerminal() const { return m_terminals.Size() ? m_terminals[0] : nullptr; }  // our name
    CTerminal* GetTerminal(unsigned int index);  // null when there is none
    CTerminal* GetTerminal(const CSceneViewportID& viewport);
    bool TerminalExists(const CSceneViewportID& viewport) const;
    TEntityHandle<CEntity> GetTerminalFocus(unsigned int index);  // its player
    CTerminal* GetTerminalFocusedOnEntity(EntityId id);           // the one whose player that is
    bool IsFocusedOn(const TEntityHandle<CEntity>& entity);
    bool IsFocusedOn(EntityId id);
    const CViewportCache& GetViewportCache();

    bool OnCameraUnloaded(CCameraComponent* camera);
    bool RemoveInputListener(ITerminalInputListener* listener);
    void PauseAllVibration(bool pause);
    void EnableExtendedViewports(bool enable);
    void AddTerminalLifetimeListener(CTerminalLifetimeListener* listener);
    void RemoveTerminalLifetimeListener(CTerminalLifetimeListener* listener);

protected:
    CTerminalManager();
    virtual ~CTerminalManager();

    FC4_EXTERN_MEMBER CTerminalManager* ms_instance;

private:
    void NotifyTerminalEnabled(unsigned int index, bool enabled);

    ndVector<CTerminal*> m_terminals;
    CSceneObjectHandle<CSceneViewportList> m_viewportListHandle;
    uint32 m_nbPlayersToCreate;
    CViewportCache* m_viewportCache;
    ndVector<CTerminalLifetimeListener*> m_terminalLifetimeListeners;
    bool m_isExtendedViewportsEnabled;
    ndVec_tpl<float, 2> m_originalTerminalSize;
    ndVector<ITerminal*> m_additionalTerminals;
    bool m_usingMarketingTerminal;

    static __forceinline void CheckLayout() {
        FC4_OFFSET(CTerminalManager, m_viewportCache, 0x20);
        FC4_OFFSET(CTerminalManager, m_isExtendedViewportsEnabled, 0x38);
        FC4_OFFSET(CTerminalManager, m_additionalTerminals, 0x48);
        FC4_OFFSET(CTerminalManager, m_usingMarketingTerminal, 0x58);
    }
};
