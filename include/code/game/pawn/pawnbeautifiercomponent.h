// code/game/pawn/pawnbeautifiercomponent.h (partial)
#pragma once
#include "code/engine/entity/entity.h"

namespace Gear {
class SacRBTreeBase {
public:
    struct TreeNodeBase {
        TreeNodeBase* m_left;
        TreeNodeBase* m_right;
        TreeNodeBase* m_parent;
        uint32 m_color;

        static TreeNodeBase* Successor(TreeNodeBase* node);
    };
};
}  // namespace Gear

namespace BeautifierMaths {
struct SFlagWithTransition {
    bool m_active;
    float m_ratio;
    float m_easeRatio;  // 0 to 1: how much of it applies
    float m_duration;
    int m_easeType;
    bool m_isInTransition;
};
struct SProceduralTransformModifier {
    ndVec_tpl<float, 3> m_position;
    ndAngle3<float> m_rotation;
    SFlagWithTransition m_activeFlag;
};
}  // namespace BeautifierMaths

class CPawnBeautifierComponent : public CEntityComponent {
public:
    struct CameraModifierNode : Gear::SacRBTreeBase::TreeNodeBase {  // our name
        CStringID m_name;
        BeautifierMaths::SProceduralTransformModifier m_modifier;
    };

    static const SHierarchyInfo* GetClassHierarchyInfo();
    template <class T> T* GetContextBeautifier();  // the one of the pawn's current context, if it is a T

    // An ndMap by name; its end node, whose left is the first one.
    __forceinline Gear::SacRBTreeBase::TreeNodeBase* FirstCameraModifier() { return m_cameraAdditiveModifiersEnd.m_left; }
    __forceinline Gear::SacRBTreeBase::TreeNodeBase* EndOfCameraModifiers() { return &m_cameraAdditiveModifiersEnd; }

private:
    char unk_18[0x10];
    Gear::SacRBTreeBase::TreeNodeBase m_cameraAdditiveModifiersEnd;

    static __forceinline void CheckLayout() {
        FC4_OFFSET(CPawnBeautifierComponent, m_cameraAdditiveModifiersEnd, 0x28);
        FC4_OFFSET(CameraModifierNode, m_modifier, 0x24);
    }
};
