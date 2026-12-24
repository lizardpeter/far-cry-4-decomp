#include "code/game/weapons/weaponfirebulletstrategy.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(void, OriginalUpdate, "?Update@CWeaponFireBulletStrategy@@UEAAXM@Z", CWeaponFireBulletStrategy* self, float deltaTime);

// The consoles' frame, for which the spread was set up: a shot's spread stays at its peak until the end of one.
constexpr float CONSOLE_FRAME = 1.0f / 30.0f;

// P0100. 180D80F10
// A shot widens the spread at one speed, and from its peak it narrows again at another. The original starts to narrow with
// the frame after the one that reached the peak, so at 30 fps only 33 ms after the shot, at 500 fps after 10 ms.
// Here it is after 33 ms at any frame rate: at the end of the frame that the peak would have been reached in at 30 fps.
void CWeaponFireBulletStrategy::Update(float deltaTime) {
    float desired = m_bulletSpreadFactor.m_desired, effective = m_bulletSpreadFactor.m_effective;
    float age = m_weapon->m_pImpl->m_timeSinceLastShoot;  // at the end of this frame
    float expansion = m_properties->m_shootingSpreadExpansionSpeed;
    bool isAtPeak = __builtin_fabsf(desired - effective) < 0.001f;
    if (desired == 0.0f || age > 1.0f || !m_weapon->GetWielder() || (!isAtPeak && (desired < effective || expansion <= 0.0f)))
        return OriginalUpdate(this, deltaTime);

    float start = age > deltaTime ? age - deltaTime : 0.0f;
    float reached = isAtPeak ? start : start + (desired - effective) / expansion;
    if (reached > age)
        return OriginalUpdate(this, deltaTime);
    int frames = (int)__builtin_ceilf(reached / CONSOLE_FRAME - 0.01f);
    if (!isAtPeak && frames < 1)
        frames = 1;
    float end = frames * CONSOLE_FRAME;
    float narrowing = age - (end > start ? end : start);
    if (narrowing < 0.0f)
        narrowing = 0.0f;
    if (__builtin_fabsf(narrowing - (isAtPeak ? deltaTime : 0.0f)) < 0.00001f)
        return OriginalUpdate(this, deltaTime);  // which does just that

    float speed = m_properties->m_shootingSpreadContractionSpeed;
    float spread = desired - narrowing * speed;
    spread = spread > 0.0f ? spread : 0.0f;
    // The original's step then ends at `spread`, before it works out the spread of the next shot from it.
    m_bulletSpreadFactor.m_desired = spread;
    m_bulletSpreadFactor.m_effective = spread + deltaTime * speed;
    OriginalUpdate(this, deltaTime);
    m_bulletSpreadFactor.m_desired = narrowing > 0.0f ? 0.0f : desired;
    m_bulletSpreadFactor.m_effective = spread;
}
