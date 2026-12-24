// CTerminal: a player's place at the machine: the entity played, a viewport with its camera, and the controls. Player 1's
// is number 0.
#pragma once
#include "code/engine/input/inputcontroller.h"
#include "code/engine/terminal/terminalcameramonitor.h"
#include "code/graphicsdatabase/scenegraph/scenecamera.h"

class CSceneViewport;
class CStringID;
class ISerializableNode;
class ITerminalInputListener;

class CSceneViewportID {
public:
    __forceinline CSceneViewportID(const CSceneViewportID& other) : m_id(other.m_id) {}
    __forceinline bool operator==(const CSceneViewportID& other) const { return m_id == other.m_id; }

    uint32 m_id;  // our name
};

// code/engine/terminal/iterminal.h (our name for the file)
class ITerminal {
public:
    virtual unsigned char GetTerminalIndex() const = 0;
    virtual CInputController& GetInputController() = 0;
    virtual void AddInputListener(ITerminalInputListener* listener, const char* name) = 0;
    virtual TEntityHandle<CEntity> GetPlayer() const = 0;
    virtual CSceneObjectHandle<CSceneViewport> GetViewportHandle() const = 0;
    virtual CTerminalCameraMonitor& GetTerminalCameraMonitor() = 0;
    virtual void Update(unsigned long updateFlags) = 0;
    virtual ~ITerminal() {}
};

class CTerminal : public ITerminal {
public:
    unsigned char GetTerminalIndex() const override;
    CInputController& GetInputController() override;
    void AddInputListener(ITerminalInputListener* listener, const char* name) override;
    TEntityHandle<CEntity> GetPlayer() const override;
    CSceneObjectHandle<CSceneViewport> GetViewportHandle() const override;
    CTerminalCameraMonitor& GetTerminalCameraMonitor() override;
    void Update(unsigned long updateFlags) override;  // flags: CEngine's; 0x200 the listeners and camera, 0x1000 the input
    ~CTerminal() override;

    void Reset();
    void SetPlayer(TEntityHandle<CEntity> player);
    void SetCamera(TEntityHandle<CEntity> camera, bool unk);
    void SetCamera(CEntityArchetypeId archetype, bool unk);
    void SetPreviousCamera();
    void SetCameraFocus(EntityId entity);
    EntityId GetCameraEntityId() const;
    CSceneViewportID GetSceneViewportID() const;
    bool RemoveInputListener(ITerminalInputListener* listener);
    bool HasInputListener(const ITerminalInputListener* listener) const;
    void RegisterSignal(const CStringID& signal);
    void UnregisterSignal(const CStringID& signal);
    void SaveState(ISerializableNode* node) const;
    void LoadState(const ISerializableNode* node);

private:
    // Also an entity sink, to know its player come and go. (partial)
    class CTerminalImpl {
    public:
        struct SInputListeners {
            ITerminalInputListener* m_listener;  // our names
            const char* m_name;
        };

        virtual ~CTerminalImpl();

        char unk_0008[0x18 - 8];
        TEntityHandle<CEntity> m_player;  // our names
        unsigned char m_index;
        char unk_0021[0xDC - 0x21];
        CSceneObjectHandle<CSceneViewport> m_viewport;
        char unk_00E0[0xE8 - 0xE0];
        CSceneViewportID m_viewportId;
        CTerminalCameraMonitor m_cameraMonitor;
        char unk_01B0[8];
        alignas(8) unsigned char m_inputController[0x1CF0 - 0x1B8];  // CInputController
        ndVector<SInputListeners> m_inputListeners;
    };

    __forceinline CInputController& InputController() const {  // our name
        return *reinterpret_cast<CInputController*>(_pImpl->m_inputController);
    }

    CTerminalImpl* _pImpl;

    static __forceinline void CheckLayout() {
        FC4_OFFSET(CTerminalImpl, m_player, 0x18);
        FC4_OFFSET(CTerminalImpl, m_viewport, 0xDC);
        FC4_OFFSET(CTerminalImpl, m_viewportId, 0xE8);
        FC4_OFFSET(CTerminalImpl, m_cameraMonitor, 0xF0);
        FC4_OFFSET(CTerminalImpl, m_inputController, 0x1B8);
        FC4_OFFSET(CTerminalImpl, m_inputListeners, 0x1CF0);
    }
};
