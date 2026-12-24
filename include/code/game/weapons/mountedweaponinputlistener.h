// code/game/weapons/mountedweaponinputlistener.h (partial): aims the mounted weapon the player uses.
#pragma once
#include "code/game/pawn/pawninputlistener.h"

class CActionValue;

class CMountedWeaponInputListener : public ITerminalInputListener {
public:
    virtual void Execute(const CActionValue& actionValue, SContext& context);
    virtual void UpdateTerminalListener(SContext& context, bool preInputDriverUpdate);

    char unk_8[0x10];
    CMountedWeapon* m_mountedWeapon;
    float m_lookLR;  // half turns a second, for the mouse too
    float m_lookUD;
    float m_lookLRSource;  // before the weapon's sensitivity
    float m_lookUDSource;
    float m_lookStickX;
    float m_lookStickY;
};
FC4_OFFSET(CMountedWeaponInputListener, m_mountedWeapon, 0x18);
FC4_OFFSET(CMountedWeaponInputListener, m_lookStickY, 0x34);
