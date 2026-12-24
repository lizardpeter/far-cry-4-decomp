// CDualBindingComponent: a binding with a second one beside it, for the player's hands and what they hold, which are drawn
// in first person and in third (partial).
#pragma once
#include "code/engine/entity/component/bindingcomponent.h"

class CDualBindingComponent : public CBindingComponent {
    DECLARE_NOMAD_OBJECT(CDualBindingComponent, CBindingComponent)

    void InitDualBinding(CBindingComponent* binding);  // takes over the entity's single one
    void BindDual(TEntityHandle<CEntity> child, const CStringID& boneName, uint32 meshIndex, bool keepTransform);
    void UnbindDual(EntityId child);
    void SetDualWorldMatrix(const Matrix44_tpl<float>& matrix);
    __forceinline bool IsDualBound() const { return m_isDualBound; }

private:
    bool m_defaultUpdateFlagSetter;  // an empty object, whose constructor asks for updates
    bool m_isDualBound;

    static __forceinline void CheckLayout() { FC4_OFFSET(CDualBindingComponent, m_isDualBound, 0x101); }
};
