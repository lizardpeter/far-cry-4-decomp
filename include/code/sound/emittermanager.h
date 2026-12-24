// CSoundEmitterManager: everything in the world that makes a sound. Only what is reconstructed.
#pragma once
#include "code/core/containers/vector.h"
#include "code/core/thread/critsection.h"

class ISoundEmitter {
public:
    virtual ~ISoundEmitter();
    virtual float GetOcclusionFactor();
    virtual const char* GetOcclusionZone();
    virtual void unk_18();
    virtual void unk_20();
    virtual void* GetRepository();  // our name
    virtual void UpdateOcclusion(float deltaTime);
    virtual void UpdateObstruction(float deltaTime);
};

struct SEmitter {
    ISoundEmitter* m_emitter;
    bool m_obstruct;
    ndVector<uint32> m_playingSounds;  // of ndSoundHandle, with room for four on the spot
    unsigned char unk_20[0x10];
};
FC4_SIZE(SEmitter, 0x30);

class CSoundEmitterManager {
public:
    virtual ~CSoundEmitterManager();
    void UpdateObstruction(float deltaTime);

private:
    static const uint32 MAX_EMITERS_TO_UPDATE = 5;

    friend struct CSoundEmitterManagerLayout;
    CCritSection m_mutex;
    uint32 m_lastUpdatedEmitterIndex;
    ndVector<SEmitter> m_emitters;
};
struct CSoundEmitterManagerLayout {
    FC4_OFFSET(CSoundEmitterManager, m_lastUpdatedEmitterIndex, 0x38);
    FC4_OFFSET(CSoundEmitterManager, m_emitters, 0x40);
};
