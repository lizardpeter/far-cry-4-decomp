// CBindingComponent: an entity's place in a hierarchy, its parent and its children. An entity without one is on its own.
#pragma once
#include "code/core/math/matrix.h"
#include "code/core/containers/vector.h"
#include "code/engine/entity/component/entitycomponent.h"

class CEntityMoveEvent;

class CBindingComponent : public CEntityComponent {
    DECLARE_NOMAD_OBJECT(CBindingComponent, CEntityComponent)

    enum EPhysBindingType { None, Animated, ExternalConstraint, ExternalBinding };
    enum EBindingApplyType {  // what of the parent's movement a child takes
        BindingApplyType_RotationOnly,
        BindingApplyType_PositionOnly,
        BindingApplyType_RotationAndPosition,
        BindingApplyType_RotationAndPositionFollowTerrain,
        BindingApplyType_ZDirectionAndPosition,
        BindingApplyType_Invalid,
        BindingApplyType_Count,
    };

    ~CBindingComponent() override;

    bool CanBeInsertedIntoCluster() const override;
    bool FinalizeLoad() override;
    void Finalize() override;
    CEventClientDef* PrivateGetEventClientDef() override;
    virtual void Update(float deltaTime, EEntityUpdateFlags updateFlags);
    virtual void RemoveEntityBindings();     // from the parent and all children
    virtual void RemoveFromParentBinding();

    void Bind(TEntityHandle<CEntity> child, const CStringID& boneName, uint32 meshIndex, bool keepTransform);
    void Unbind(EntityId child);

    void SetLocalPos(ndVec_tpl<float, 3> pos);
    ndVec_tpl<float, 3> GetLocalPos() const;
    void SetLocalAngles(ndAngle3<float> angles);
    ndAngle3<float> GetLocalAngles() const;
    void SetLocalMatrix(const Matrix44_tpl<float>& matrix);
    __forceinline const Matrix44_tpl<float>& GetLocalMatrix() const { return m_localMatrix; }
    void GetWorldMatrix(Matrix44_tpl<float>& matrix);
    void GetBindingOffsetTransform(Matrix44_tpl<float>& transform);

    bool IsBound() const;
    __forceinline bool IsLogicalBind() const { return m_logicalBind; }
    __forceinline EBindingApplyType GetBindingApplyType() const { return m_bindingApplyType; }
    TEntityHandle<CEntity> GetParent() const;
    EntityId GetParentId() const;
    __forceinline TEntityHandle<CEntity>* BeginChild() { return m_bindingList.Begin(); }
    __forceinline TEntityHandle<CEntity>* EndChild() { return m_bindingList.End(); }

protected:
    virtual void CopyAndCleanOther(CBindingComponent* other);

public:  // protected in the original; public here so that inlined callers can be written

    bool m_precisePosition;
    uint32 m_dirtyFrameCounter;
    EPhysBindingType m_physBindingType;
    void* m_physBindingConstraint;  // CPhysExternalConstraint*
    TEntityHandle<CEntity> m_parent;
    int m_boneIndex;  // of the parent's skeleton
    CStringID m_boneName;
    uint32 m_meshIndex;
    ndVector<TEntityHandle<CEntity>> m_bindingList;  // the children; an ndPool in the original
    __declspec(align(16)) Matrix44_tpl<float> m_parentMatrix;
    Matrix44_tpl<float> m_localMatrix;  // in the parent's or the bone's space
    void* m_skeleton;                   // CSkeletonObject*
    bool m_logicalBind;  // the parent counts for loading and sectors, but doesn't move the entity
    bool m_isBound;
    EBindingApplyType m_bindingApplyType;
    void* m_parentFinalizeBlocker[2];  // CSmartResourcePtr<CResourceWatch>

    static __forceinline void CheckLayout() {
        FC4_OFFSET(CBindingComponent, m_bindingList, 0x48);
        FC4_OFFSET(CBindingComponent, m_localMatrix, 0xA0);
        FC4_OFFSET(CBindingComponent, m_logicalBind, 0xE8);
        FC4_OFFSET(CBindingComponent, m_bindingApplyType, 0xEC);
    }
};
FC4_SIZE(CBindingComponent, 0x100);
