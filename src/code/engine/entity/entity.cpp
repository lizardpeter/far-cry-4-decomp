// RegisterProperties isn't here yet: the component list's type handler isn't reconstructed.
#include "code/engine/entity/entity.h"
#include "code/core/math/quat.h"
#include "code/engine/entity/component/dualbindingcomponent.h"
#include "code/engine/entity/component/loadinginprogresscomponent.h"
#include "code/engine/entity/component/simpleanimationcomponent.h"
#include "code/engine/entity/entitylibrarymanager.h"
#include "code/engine/entity/entitymoveevent.h"
#include "code/engine/entity/entityrescontainer.h"
#include "code/engine/entity/entitysystem.h"
#include "code/engine/entity/entityupdatemanager.h"
#include "code/engine/mission/missionblockmanager.h"
#include "code/engine/mission/missioncomponent.h"
#include "code/engine/world/world.h"
#include "code/engineservices/events/eventbroadcaster.h"
#include "code/engineservices/events/eventforwarder.h"
#include "code/engineservices/resources/resourcemanager.h"
#include "code/engineservices/timer/budgettimer.h"

CNomadObjectDescriptorBSS CEntity::ms_descriptor;

// 1806FCB50  code/engine/entity/entity.cpp  Its line isn't known.
void CEntity::AddToSecto(int sector) { m_curSector = sector; }

// 180724C00  code/engine/entity/entity.cpp:50
const CNomadObjectDescriptor& CEntity::GetDescriptor() const {
    RegisterProperties();
    return ms_descriptor.Get();
}

// Inlined in the constructor. m_isBeingInitialized and m_highPrio are left as they were in memory.
__forceinline void CEntity::InternBoolInit() {
    m_internBool.m_updateFlags = EEntityUpdateFlags_None;
    m_internBool.m_bSleeping = true;
    m_internBool.m_bIsLoaded = false;
    m_internBool.m_bGarbage = false;
    m_internBool.m_bUserLocalBBox = false;
    m_internBool.m_bAlwaysLoaded = false;
    m_internBool.m_bIsVisible = true;
    m_internBool.m_isBound = false;
    m_internBool.m_shouldUpdate = true;
    m_internBool.m_initialized = false;
    m_internBool.m_isStatic = false;
    m_internBool.m_removing = false;
    m_internBool.m_isCurSectorNeedToBeUpdated = false;
    m_internBool.m_isInStartStopQueue = false;
    m_internBool.m_doNotRecycle = false;
    m_internBool.m_streamingTextureRes = true;
    m_internBool.m_hasDualComp = false;
    m_internBool.m_lockHiresCustom = false;
    m_internBool.m_useComponentLookup = false;
    m_internBool.m_isLargeEntity = false;
    m_internBool.m_isBeingSerialized = false;
    m_internBool.m_isSerialized = false;
    m_internBool.m_isBeingFinalizedOnFiber = false;
    m_internBool.m_isUpdateLimited = false;
    m_internBool.m_wasNeverReady = true;
}

// 180709830  code/engine/entity/entity.cpp:108
CEntity::CEntity()
    : m_curSector(-1), m_bindingComponent(nullptr), m_eventClients(nullptr), m_emptyComponentSlotsCnt(0),
      m_hierarchyLevel(0), m_awakeCounter(0) {
    m_vLocalBBox.m_min = m_vLocalBBox.m_max = ndVec_tpl<float, 3>(0, 0, 0);
    m_matrix.SetIdentity();
    m_matrix.SetRow(3, CWorld::GetInvalidPos());
    InternBoolInit();
    m_entityRes = new CEntityResContainer(this);
    m_entityRes->IncRef();
}

// 180717270  code/engine/entity/entity.cpp:121
CEntity::~CEntity() {
    Destroy();
    SetArchetype(nullptr);
    m_entityRes->DecRef();
}

// 1806FB600  code/engine/entity/entity.cpp:139
void CEntity::PreLoad() { m_internBool.m_isBeingSerialized = true; }

// 1806FDEA0  code/engine/entity/entity.cpp:144
void CEntity::PostLoad() {
    m_awakeCounter = 0;
    if (IsSleeping())
        CEntityUpdateManager::GetInstance()->UnregisterForUpdate(this, true);
    m_internBool.m_isBeingSerialized = false;
    m_internBool.m_isSerialized = true;
}

// 180717340  code/engine/entity/entity.cpp:151
void CEntity::DestroyForReload() {
    while (m_entityRes->GetLockDataCount() > 0)
        m_entityRes->UnlockResourceData();
    CWorld::GetInstance()->RemoveEntity(GetHandle());
    ShutDown();
    Destroy();
}

// Inlined: before a component goes.
__forceinline void CEntity::OnComponentRemoved(CEntityComponent* component) {
    component->SetUpdateFlags(EEntityUpdateFlags_None);
    if (m_bindingComponent == component) {
        m_bindingComponent->RemoveEntityBindings();
        m_bindingComponent = nullptr;
    }
}

// 180710B40  code/engine/entity/entity.cpp:165
void CEntity::Destroy() {
    m_internBool.m_initialized = false;
    m_componentLookUp = nullptr;
    m_internBool.m_useComponentLookup = false;
    for (CEntityComponent **i = m_components.End(), **begin = m_components.Begin(); i != begin;) {
        if (CEntityComponent* component = *--i)
            OnComponentRemoved(component);
    }
    for (; m_components.Size(); m_components.PopBack()) {
        if (CEntityComponent* component = m_components[m_components.Size() - 1]) {
            if (!CEntitySystem::GetInstance()->GetComponentFactory().InlineDelete(component))
                delete component;
        }
    }
    m_components.ClearAndFree();
    m_emptyComponentSlotsCnt = 0;
    if (GetUpdateFlags() != EEntityUpdateFlags_None) {
        CEntityUpdateManager::GetInstance()->UnregisterForUpdate(this, false);
        m_internBool.m_updateFlags = EEntityUpdateFlags_None;
    }
    m_entityRes->Clear();
    if (m_eventClients) {
        delete m_eventClients;
        m_eventClients = nullptr;
    }
    m_curSector = -1;
}

// 1806FDEF0  code/engine/entity/entity.cpp:224
void CEntity::MarkAsGarbage() {
    m_internBool.m_bGarbage = true;
    for (uint32 i = 0; i < m_components.Size(); i++) {
        if (m_components[i])
            m_components[i]->OnMarkAsGarbage();
    }
    for (uint32 i = 0; i < m_components.Size(); i++) {
        if (m_components[i])
            OnComponentRemoved(m_components[i]);
    }
    if (GetUpdateFlags() != EEntityUpdateFlags_None) {
        CEntityUpdateManager::GetInstance()->UnregisterForUpdate(this, false);
        m_internBool.m_updateFlags = EEntityUpdateFlags_None;
    }
}

// 1806FC7B0  code/engine/entity/entity.cpp:254
void CEntity::SetupEntityRes() { m_entityRes->Clear(); }

// 1807024C0  code/engine/entity/entity.cpp:262
void CEntity::GetBBox(ndVec_tpl<float, 3>& min, ndVec_tpl<float, 3>& max) const {
    CAABBox box = m_vLocalBBox;
    box.Transform(m_matrix);
    min = box.m_min;
    max = box.m_max;
}

// 1806FC7D0  code/engine/entity/entity.cpp:275
void CEntity::GetLocalBBox(ndVec_tpl<float, 3>& min, ndVec_tpl<float, 3>& max) const {
    min = m_vLocalBBox.m_min;
    max = m_vLocalBBox.m_max;
}

// 1806FC810  code/engine/entity/entity.cpp:283
void CEntity::SetLocalBBox(const ndVec_tpl<float, 3>& min, const ndVec_tpl<float, 3>& max, bool user) {
    if (m_internBool.m_bUserLocalBBox && !user)
        return;
    m_vLocalBBox.m_min = min;
    m_vLocalBBox.m_max = max;
    m_internBool.m_bUserLocalBBox = user;
}

// 1806FDFE0  code/engine/entity/entity.cpp:319
void CEntity::SetMatrix(const Matrix44_tpl<float>& matrix, CEntityComponent* component) {
    Matrix44_tpl<float> worldMatrix = matrix;
    if (IsBoundInline()) {
        m_bindingComponent->SetLocalMatrix(matrix);
        m_bindingComponent->GetWorldMatrix(worldMatrix);
    }
    if (!(m_matrix == worldMatrix)) {
        m_matrix = worldMatrix;
        OnEntityMove(component);
    }
}

// 1806FC860  code/engine/entity/entity.cpp:348
void CEntity::SetWorldMatrix(const Matrix44_tpl<float>& matrix) {
    m_matrix = matrix;
    OnEntityMove(nullptr);
}

// 180706500  code/engine/entity/entity.cpp:356
void CEntity::SetAngles(ndAngle3<float> angles) { SetAngles(angles, nullptr); }

// 180702580  code/engine/entity/entity.cpp:363
void CEntity::SetOrientation(const Gear::Quaternion4<float>& orientation, CEntityComponent* component) {
    SetMatrix(Matrix44_tpl<float>(orientation, IsBoundInline() ? m_bindingComponent->GetLocalPos() : m_matrix.GetRow(3)),
              component);
}

// 1806FE0D0  code/engine/entity/entity.cpp:380
void CEntity::SetPosAndAngles(const ndVec_tpl<float, 3>& pos, const ndAngle3<float>& angles, CEntityComponent* component) {
    Matrix44_tpl<float> matrix;
    matrix.SetRotationXYZ44(angles, pos);
    SetMatrix(matrix, component);
}

// 1806FE110  code/engine/entity/entity.cpp:390
void CEntity::SetPos(const ndVec_tpl<float, 3>& pos, CEntityComponent* component) {
    Matrix44_tpl<float> matrix = IsBoundInline() ? m_bindingComponent->GetLocalMatrix() : m_matrix;
    matrix.SetRow(3, pos);
    SetMatrix(matrix, component);
}

// 180702620  code/engine/entity/entity.cpp:409
void CEntity::SetAngles(const ndAngle3<float>& angles, CEntityComponent* component) {
    Matrix44_tpl<float> matrix;
    matrix.SetRotationXYZ44(angles, IsBoundInline() ? m_bindingComponent->GetLocalPos() : m_matrix.GetRow(3));
    SetMatrix(matrix, component);
}

// 18064F9A0  code/engine/entity/entity.cpp:427
ndAngle3<float> CEntity::GetAngles() const {
    ndAngle3<float> angles;
    angles.SetFromMatrix(m_matrix);
    return angles;
}

// 1806FE1D0  code/engine/entity/entity.cpp:441
Gear::Quaternion4<float> CEntity::GetOrientation() const { return ToQuaternion(m_matrix); }

// 1806FC890  code/engine/entity/entity.cpp:447
void CEntity::UpdateWorldMatrix(const Matrix44_tpl<float>& matrix, CEntityComponent* component) {
    if (!(m_matrix == matrix)) {
        m_matrix = matrix;
        OnEntityMove(component);
    }
}

// 1806FE1F0  code/engine/entity/entity.cpp:465
ndVec_tpl<float, 3> CEntity::GetLocalPos() const {
    return IsBoundInline() ? m_bindingComponent->GetLocalPos() : m_matrix.GetRow(3);
}

// 1806FE250  code/engine/entity/entity.cpp:479
void CEntity::SetLocalPos(const ndVec_tpl<float, 3>& pos) {
    if (IsBoundInline())
        m_bindingComponent->SetLocalPos(pos);
}

// Inlined: the entity whose place decides which sector this one is loaded with.
__forceinline const CEntity* CEntity::GetLogicalRoot() const {
    const CEntity* entity = this;
    while (entity->IsBoundInline() || entity->IsLogicalBoundInline()) {
        const CEntity* parent = entity->m_bindingComponent->GetParent().GetPtr();
        if (!parent)
            break;
        entity = parent;
    }
    return entity;
}

// 1806FE2A0  code/engine/entity/entity.cpp:489
ndVec_tpl<float, 3> CEntity::GetLogicalPos() const { return GetLogicalRoot()->m_matrix.GetRow(3); }

// 1807026C0  code/engine/entity/entity.cpp:517
int CEntity::GetLogicalSector() const {
    if (m_internBool.m_isLargeEntity) {
        const int sector = CWorld::GetInstance()->GetMetaSectorHelper()->GetMetaSectorId(GetHandle());
        return sector == -1 ? m_curSector : sector;
    }
    return CWorld::GetInstance()->GetSectorIdFromPos(GetLogicalRoot()->m_matrix.GetRow(3), true);
}

// 1807027E0  code/engine/entity/entity.cpp:537
ndAngle3<float> CEntity::GetLocalAngles() const {
    if (IsBoundInline())
        return m_bindingComponent->GetLocalAngles();
    ndAngle3<float> angles;
    angles.SetFromMatrix(m_matrix);
    return angles;
}

// 1806FE340  code/engine/entity/entity.cpp:551
void CEntity::SetLocalAngles(const ndAngle3<float>& angles) {
    if (IsBoundInline())
        m_bindingComponent->SetLocalAngles(angles);
}

// 1806FE390  code/engine/entity/entity.cpp:563
void CEntity::InternalInitStep1() {
    m_internBool.m_isBeingInitialized = true;
    for (uint32 i = 0; i < m_components.Size(); i++) {
        if (m_components[i]) {
            m_components[i]->ApplyDefaultUpdateFlag();
            m_components[i]->OnSpawn();
            CBudgetTimer::GetInstance()->CheckTimerFromFiber();
        }
    }
    ApplyDefaultUpdateFlag();
}

// 180709980  code/engine/entity/entity.cpp:603
void CEntity::Initialize() {
    InternalInitStep1();
    CEntitySystem::GetInstance()->OnEntityInitialize(GetHandle());
    m_internBool.m_isBeingInitialized = false;
    m_internBool.m_initialized = true;
    m_internBool.m_useComponentLookup = true;
}

// 1806FC910  code/engine/entity/entity.cpp:611
void CEntity::SetEntityRes(CResourceContainer* resources) {
    m_entityRes->Clear();
    m_entityRes->CopyChildren(resources);
}

// 1806FE430  code/engine/entity/entity.cpp:618
void CEntity::Reset() {
    m_internBool.m_bGarbage = false;
    for (uint32 i = 0; i < m_components.Size(); i++) {
        if (m_components[i])
            m_components[i]->Reset();
    }
    CEntityUpdateManager::GetInstance()->UnregisterForUpdate(this, true);
    CEntityUpdateManager::GetInstance()->RegisterForUpdate(this, true);
}

// 1806FC950  code/engine/entity/entity.cpp:634
void CEntity::SetSleep(bool sleep) {
    if (IsSleeping() == sleep)
        return;
    m_internBool.m_bSleeping = sleep;
    if (sleep && m_awakeCounter == 0)
        CEntityUpdateManager::GetInstance()->UnregisterForUpdate(this, true);
    else
        CEntityUpdateManager::GetInstance()->RegisterForUpdate(this, true);
}

// 1806FC9C0  code/engine/entity/entity.cpp:655
bool CEntity::IsBound() const { return IsBoundInline(); }

// 1806FC9F0  code/engine/entity/entity.cpp:677
bool CEntity::IsLogicalBound() const { return IsLogicalBoundInline(); }

// 1806FCA20  code/engine/entity/entity.cpp:690
void CEntity::Update(float, EEntityUpdateFlags) {
    if (m_awakeCounter != 0 && --m_awakeCounter == 0 && IsSleeping())
        CEntityUpdateManager::GetInstance()->UnregisterForUpdate(this, true);
}

// 1806FE4B0  code/engine/entity/entity.cpp:705
void CEntity::ShutDown() {
    for (uint32 i = 0; i < m_components.Size(); i++) {
        if (m_components[i])
            m_components[i]->ShutDown();
    }
}

// 1806FCA60  code/engine/entity/entity.cpp:732
bool CEntity::IsOkToUpdate() const {
    return !IsGarbage() && !IsRemoving() && m_internBool.m_bIsLoaded && (!IsSleeping() || m_awakeCounter != 0) &&
           ShouldUpdate();
}

// 1806FE510  code/engine/entity/entity.cpp:743
void CEntity::SetShouldUpdate(bool shouldUpdate) {
    m_internBool.m_shouldUpdate = shouldUpdate;
    if (!shouldUpdate || IsVisible()) {
        for (uint32 i = 0, count = m_components.Size(); i < count; i++) {
            if (m_components[i])
                m_components[i]->SetIsActiveInTheEditor(m_internBool.m_shouldUpdate);
        }
    }
    if (shouldUpdate)
        CEntityUpdateManager::GetInstance()->RegisterForUpdate(this, true);
    else
        CEntityUpdateManager::GetInstance()->UnregisterForUpdate(this, true);
}

// Inlined in AddAndInitComponent and RemoveComponent too.
__forceinline bool CEntity::IsLoadedInline() const {
    if (m_internBool.m_isBeingFinalizedOnFiber)
        return CBudgetTimer::GetInstance()->IsOnFiber();
    return m_internBool.m_bIsLoaded;
}

// 1806FB610  code/engine/entity/entity.cpp:767
bool CEntity::IsLoaded() const { return IsLoadedInline(); }

// 1806FE5D0  code/engine/entity/entity.cpp:780
void CEntity::InternalFinalizeStep1() {
    if (IsGarbage())
        return;
    if (CBudgetTimer::GetInstance()->IsOnFiber())
        m_internBool.m_isBeingFinalizedOnFiber = true;  // loaded for the fiber, not yet for anyone else
    else
        m_internBool.m_bIsLoaded = true;
    for (uint32 i = 0; i < m_components.Size(); i++) {
        if (m_components[i]) {
            m_components[i]->FinalizeLoad();
            CBudgetTimer::GetInstance()->CheckTimerFromFiber();
        }
    }
    for (uint32 i = 0; i < m_components.Size(); i++) {
        if (m_components[i])
            m_components[i]->Finalize();
        CBudgetTimer::GetInstance()->CheckTimerFromFiber();
    }
    m_internBool.m_isBeingFinalizedOnFiber = false;
    m_internBool.m_bIsLoaded = true;
}

// 1807099C0  code/engine/entity/entity.cpp:829
void CEntity::InternalFinalizeStep2() {
    CEntitySystem::GetInstance()->OnEntityFinalize(GetHandle());
    ComputeHierarchyLevel();
    if (m_eventClients)
        m_eventClients->OnEvent(CEntityFinalizeEvent(GetHandle()));
    CEntityUpdateManager::GetInstance()->RegisterForUpdate(this, true);
}

// 180709AC0  code/engine/entity/entity.cpp:846
bool CEntity::FinalizeLoad() {
    InternalFinalizeStep1();
    InternalFinalizeStep2();
    return m_internBool.m_bIsLoaded;
}

// 1806FE6B0  code/engine/entity/entity.cpp:856
void CEntity::PreUnload() {
    for (uint32 i = 0; i < m_components.Size(); i++) {
        if (m_components[i])
            m_components[i]->PreUnload();
    }
    UnloadAsynchData();
}

// 180709AF0  code/engine/entity/entity.cpp:870
void CEntity::UnloadAsynchData() {
    if (!m_internBool.m_bIsLoaded)
        return;
    CEntitySystem::GetInstance()->OnEntityUnload(GetHandle());
    for (uint32 i = 0; i < m_components.Size(); i++) {
        if (m_components[i])
            m_components[i]->UnloadAsynchData();
    }
    CEntityUpdateManager::GetInstance()->UnregisterForUpdate(this, true);
    m_internBool.m_bIsLoaded = false;
    m_internBool.m_wasNeverReady = true;
}

// 1806FCAA0  code/engine/entity/entity.cpp:897
void CEntity::Awake() {
    if (m_awakeCounter == 0)
        CEntityUpdateManager::GetInstance()->RegisterForUpdate(this, true);
    m_awakeCounter = kAwakeUpdates;
}

// 18071D250  code/engine/entity/entity.cpp:908
void CEntity::Bind(EntityId child, const CStringID& boneName, unsigned int id, bool keepTransform, unsigned int flags) {
    TEntityHandle<CEntity> entity = CEntitySystem::GetInstance()->GetEntity(child);
    Bind(entity, boneName, id, keepTransform, flags);
}

// Inlined: the entity's dual binding, which replaces the single one when there is none yet.
__forceinline CDualBindingComponent* CEntity::GetOrCreateDualBinding() {
    CDualBindingComponent* binding = GetComponent<CDualBindingComponent>();
    if (!binding) {
        binding = static_cast<CDualBindingComponent*>(
            CEntitySystem::GetInstance()->GetComponentFactory().CreateObject(CDualBindingComponent::GetClassTypeId()));
        binding->InitDualBinding(m_bindingComponent);
        RemoveComponent(m_bindingComponent, false);
        AddAndInitComponent(binding);
    }
    return binding;
}

// 18071A5A0  code/engine/entity/entity.cpp:914
void CEntity::Bind(TEntityHandle<CEntity> child, const CStringID& boneName, unsigned int id, bool keepTransform,
                   unsigned int flags) {
    if (!child.GetPtr() || child.GetPtr()->IsGarbage())
        return;
    CInternalBool& childBool = child.GetPtr()->m_internBool;
    if ((childBool.m_initialized || childBool.m_isBeingInitialized) && !childBool.m_isBound)
        childBool.m_isBound = true;

    CBindingComponent* binding;
    CBindingComponent* childBinding;
    if (HasDualComponent()) {
        CDualBindingComponent* dual = GetOrCreateDualBinding();
        childBinding = child.GetPtr()->GetOrCreateDualBinding();
        if (flags & eBind_Dual) {
            if (!child.GetPtr()->HasDualComponent()) {
                if (auto* animation = child.GetPtr()->GetComponent<CSimpleAnimationComponent, 3>())
                    animation->CreateDualComponent(GetHandle());
            }
            dual->BindDual(child, boneName, id, keepTransform);
        }
        binding = dual;
    } else {
        binding = m_bindingComponent ? m_bindingComponent : CreateBindingComponent();
        childBinding = child.GetPtr()->m_bindingComponent;
        if (!childBinding)
            childBinding = child.GetPtr()->CreateBindingComponent();
    }
    // Not to its own parent, and nothing that has one already.
    if (flags & eBind_Normal && (!binding->m_isBound || binding->GetParentId() != child.GetPtr()->GetId()) &&
        !childBinding->m_isBound) {
        binding->Bind(child, boneName, id, keepTransform);
        ComputeHierarchyLevel();
    }
}

// 18071A830  code/engine/entity/entity.cpp:1007
bool CEntity::Unbind(EntityId child, unsigned int flags) {
    TEntityHandle<CEntity> entity = CEntitySystem::GetInstance()->GetEntity(child);
    if (!entity.GetPtr() || !entity.GetPtr()->m_internBool.m_isBound || !m_bindingComponent)
        return false;
    TEntityHandle<CEntity>* found = m_bindingComponent->BeginChild();
    for (TEntityHandle<CEntity>* end = m_bindingComponent->EndChild(); found != end; ++found) {
        if (*found == entity)
            break;
    }
    if (found == m_bindingComponent->EndChild())
        return false;
    entity.GetPtr()->m_internBool.m_isBound = false;
    if (flags & eBind_Dual && HasDualComponent()) {
        if (CDualBindingComponent* dual = GetComponent<CDualBindingComponent>())
            dual->UnbindDual(child);
    }
    if (flags & eBind_Normal)
        m_bindingComponent->Unbind(child);
    ComputeHierarchyLevel();
    return true;
}

// 180702830  code/engine/entity/entity.cpp:1043
void CEntity::SetIsVisible(bool visible) {
    if (IsVisible() == visible)
        return;
    m_internBool.m_bIsVisible = visible;
    for (CEntityComponent **i = m_components.Begin(), **end = m_components.End(); i != end; ++i) {
        if (*i)
            (*i)->SetIsVisible(visible);
    }
}

// 180710D60  code/engine/entity/entity.cpp:1065
CEntityComponent* CEntity::CreateComponent(const CStringID& type) {
    CEntityComponent* component = CEntitySystem::GetInstance()->GetComponentFactory().InlineCreateObject(type);
    if (component)
        AddAndInitComponent(component);
    return component;
}

// 180710DD0  code/engine/entity/entity.cpp:1101
CEntityComponent* CEntity::CreateComponentFromFactory(CStringID type) const {
    return CEntitySystem::GetInstance()->GetComponentFactory().InlineCreateObject(type);
}

// 180709BA0  code/engine/entity/entity.cpp:1106
void CEntity::AddComponent(CEntityComponent* component) {
    if (CBindingComponent* binding = DynamicCast<CBindingComponent>(component))
        m_bindingComponent = binding;
    if (m_emptyComponentSlotsCnt == 0) {
        m_components.Add(component);
    } else {
        CEntityComponent** slot = m_components.Begin();
        for (CEntityComponent** end = m_components.End(); slot != end && *slot; ++slot) {
        }
        *slot = component;
        m_emptyComponentSlotsCnt--;
    }
    CEntityUpdateManager::GetInstance()->RegisterForUpdate(component);
    m_componentLookUp = nullptr;
}

// 180709C80  code/engine/entity/entity.cpp:1140
void CEntity::AddAndInitComponent(CEntityComponent* component) {
    component->SetEntity(GetHandle());
    AddComponent(component);
    component->Init();
    if (IsLoadedInline() && component->CanFinalizeOnLoad())
        component->Finalize();
}

// 180710E20  code/engine/entity/entity.cpp:1154
void CEntity::RemoveComponent(CEntityComponent* component, bool now) {
    if (!component)
        return;
    CEntityComponent** slot = m_components.Begin();
    CEntityComponent** end = m_components.End();
    while (slot != end && *slot != component)
        ++slot;
    if (slot == end)
        return;
    *slot = nullptr;
    const unsigned int updateFlags = component->GetUpdateFlags();
    OnComponentRemoved(component);
    m_componentLookUp = nullptr;
    if (IsLoadedInline())
        component->UnloadAsynchData();
    component->ShutDown();
    // An update may be going on, with this component still to come.
    if (now || updateFlags == EEntityUpdateFlags_None) {
        if (!CEntitySystem::GetInstance()->GetComponentFactory().Delete(component))
            delete component;
    } else {
        CEntitySystem::GetInstance()->AddComponentPendingRemove(component);
    }
    m_emptyComponentSlotsCnt++;
}

// 1807028B0  code/engine/entity/entity.cpp:1204
void CEntity::RemoveNullComponents() {
    CEntityComponent** end = m_components.End();
    CEntityComponent** kept = m_components.Begin();
    while (kept != end && *kept)
        ++kept;
    for (CEntityComponent** i = kept; i != end; ++i) {
        if (*i)
            *kept++ = *i;
    }
    m_components.LessItemsNative(kept, end - kept);
    m_emptyComponentSlotsCnt = 0;
}

// 1807173C0  code/engine/entity/entity.cpp:1213
CEntityComponent* CEntity::GetComponent(const CStringID& type) const {
    if (!m_internBool.m_useComponentLookup)
        return GetComponentNoLookup(type);
    if (!m_componentLookUp)
        m_componentLookUp = CEntityComponentLookUpManager::GetComponentLookUp(m_components);
    return m_componentLookUp->GetComponent(type, m_components);
}

// 1806FE710  code/engine/entity/entity.cpp:1230
CEntityComponent* CEntity::GetComponentNoLookup(const CStringID& type) const {
    for (uint32 i = 0; i < m_components.Size(); i++) {
        CEntityComponent* component = m_components[i];
        if (component && component->GetHierarchyInfo()->IsAKindOf(type))
            return component;
    }
    return nullptr;
}

// 1806FE7B0  code/engine/entity/entity.cpp:1244
void CEntity::UpdateSector() { CWorld::GetInstance()->UpdateEntitySector(GetHandle(), false); }

// 1806FE7E0  code/engine/entity/entity.cpp:1279
int CEntity::AddResource(const CPathID& id, const CStringID& type) {
    CSmartResourcePtr<CResource> resource = CResourceManager::GetInstance()->GetResource(id, type);
    if (!resource.IsValid())
        return 0;
    m_entityRes->AddResource(resource.GetPtr());
    return 1;
}

// 1806FE880  code/engine/entity/entity.cpp:1291
int CEntity::AddResource(const char* path, const CStringID& type) {
    CSmartResourcePtr<CResource> resource = CResourceManager::GetInstance()->GetResource(CPathID(path), type);
    if (!resource.IsValid())
        return 0;
    m_entityRes->AddResource(resource.GetPtr());
    return 1;
}

// 1806FB640  code/engine/entity/entity.cpp:1297
void CEntity::AddEventClient(CEventClientBase* client) {
    if (!m_eventClients)
        m_eventClients = new CEventBroadcaster;
    m_eventClients->RegisterClient(client);
}

// 180709D10  code/engine/entity/entity.cpp:1307
void CEntity::RemoveEventClient(CEventClientBase* client) {
    if (!m_eventClients)
        return;
    m_eventClients->UnregisterClient(client);
    if (m_eventClients->ClientCount() == 0) {
        delete m_eventClients;
        m_eventClients = nullptr;
    }
}

// 180702960  code/engine/entity/entity.cpp:1321
uint64 CEntity::GetArchetypeId() const {
    if (!m_archetypeResId.IsValid())
        return 0;
    CSmartResourcePtr<CEntityArchetypeRes> archetype =
        CResourceManager::GetInstance()->GetResource<CEntityArchetypeRes>(m_archetypeResId);
    if (archetype->IsLoaded() && !archetype->IsLoadFail(false))
        return archetype->GetArchetypeId().m_id;
    return CEntityLibraryManager::GetInstance()->GetArchetypeIdFromArchetypeRes(archetype).m_id;
}

// 180706510  code/engine/entity/entity.cpp:1340
void CEntity::SetArchetype(CPathID id) {
    if (id.IsValid()) {
        CSmartResourcePtr<CEntityArchetypeRes> archetype =
            CResourceManager::GetInstance()->InlineGetResource<CEntityArchetypeRes>(id);
        if (archetype.IsValid())
            SetArchetype(archetype.GetPtr());
    } else if (m_archetypeResId.IsValid()) {
        CSmartResourcePtr<CEntityArchetypeRes> archetype =
            CResourceManager::GetInstance()->GetResource<CEntityArchetypeRes>(m_archetypeResId);
        archetype->UnlockResourceData();
        archetype->DecRef();
        m_archetypeResId = CPathID();
    }
}

// 180702A40  code/engine/entity/entity.cpp:1363
void CEntity::SetArchetype(CEntityArchetypeRes* archetype) {
    const CPathID oldId = m_archetypeResId;
    if ((archetype ? archetype->GetID() : CPathID()) == oldId)
        return;
    if (archetype) {
        m_archetypeResId = archetype->GetID();
        archetype->IncRef();
        archetype->LockResourceData();
    } else {
        m_archetypeResId = CPathID();
    }
    if (oldId.IsValid()) {
        CEntityArchetypeRes* old = CResourceManager::GetInstance()->InlineGetResource<CEntityArchetypeRes>(oldId).GetPtr();
        old->UnlockResourceData();
        old->DecRef();
    }
}

// 180717480  code/engine/entity/entity.cpp:1392
void CEntity::OnEvent(const CBaseEvent& event) {
    if (IsGarbage() || IsRemoving())
        return;
    CEventForwarder forwarder;
    if (m_internBool.m_useComponentLookup) {
        if (!m_componentLookUp)
            m_componentLookUp = CEntityComponentLookUpManager::GetComponentLookUp(m_components);
        CSmartPtr<CEntityComponentLookUp> lookUp = m_componentLookUp;  // a component may be added while it is in use
        forwarder.SetClient(this, &lookUp->GetEventMap());
        forwarder.OnEvent(event);
    } else {
        for (CEntityComponent **i = m_components.Begin(), **end = m_components.End(); i != end; ++i) {
            if (*i) {
                CEventClient client;
                client.SetClient(reinterpret_cast<CEventClientDef::UnknownType*>(*i), (*i)->PrivateGetEventClientDef());
                client.OnEvent(event);
            }
        }
    }
    if (m_eventClients)
        m_eventClients->OnEvent(event);
}

// 180702B70  code/engine/entity/entity.cpp:1457
void CEntity::GetResourceDep(CResourceContainer* container, EResourceDep dep) {
    if (!container)
        return;
    if (dep != eResourceDep_ExportNextGenOnly) {
        container->CopyChildren(m_entityRes);
        if (m_archetypeResId.IsValid())
            container->AddResource(
                CResourceManager::GetInstance()->GetResource<CEntityArchetypeRes>(m_archetypeResId).GetPtr());
    }
    for (uint32 i = 0; i < m_components.Size(); i++) {
        if (m_components[i])
            m_components[i]->GetResourceDep(container, dep);
    }
}

// 1806FCAF0  code/engine/entity/entity.cpp:1483
void CEntity::SetUpdateFlags(unsigned int updateFlags) {
    if (GetUpdateFlags() == updateFlags)
        return;
    if (GetUpdateFlags() != EEntityUpdateFlags_None)
        CEntityUpdateManager::GetInstance()->UnregisterForUpdate(this, false);
    m_internBool.m_updateFlags = updateFlags;
    if (updateFlags != EEntityUpdateFlags_None)
        CEntityUpdateManager::GetInstance()->RegisterForUpdate(this, false);
}

// 1806FE930  code/engine/entity/entity.cpp:1498
void CEntity::SetAlwaysLoaded(bool alwaysLoaded) {
    if (alwaysLoaded == IsAlwaysLoaded())
        return;
    m_internBool.m_bAlwaysLoaded = alwaysLoaded;
    CWorld::GetInstance()->OnAlwaysLoadedChange(GetHandle());
}

// 18071A9B0  code/engine/entity/entity.cpp:1509
CStringID CEntity::GetCategoryId() const {
    CStringID categoryId = CMissionComponent::DefaultCategory();
    if (m_internBool.m_isBeingSerialized) {
        if (auto* loading = GetComponent<CLoadingInProgressComponent>())
            categoryId = loading->GetLayerID().m_categoryId;
    } else if (auto* mission = GetComponent<CMissionComponent>()) {
        if (mission->HasValidEntityLoadCategory())
            categoryId = mission->GetEntityLoadCategory();
    }
    return categoryId;
}

// 18071AA30  code/engine/entity/entity.cpp:1533
uint64 CEntity::GetEntityLayerId() const {
    const uint64 layerId = CMissionBlockManager::GetInstance()->GetDefaultMBlockLayerId();
    if (m_internBool.m_isBeingSerialized) {
        if (auto* loading = GetComponent<CLoadingInProgressComponent>())
            return loading->GetLayerID().m_layerId;
    } else if (auto* mission = GetComponent<CMissionComponent>()) {
        if (mission->HasValidMissionLayer())
            return mission->GetMissionLayerId();
    }
    return layerId;
}

// 18071AAC0  code/engine/entity/entity.cpp:1557
void CEntity::GetCategoryAndLayerId(CStringID& categoryId, uint64& layerId) const {
    CStringID category = CMissionComponent::DefaultCategory();
    uint64 layer = CMissionBlockManager::GetInstance()->GetDefaultMBlockLayerId();
    if (m_internBool.m_isBeingSerialized) {
        if (auto* loading = GetComponent<CLoadingInProgressComponent>()) {
            category = loading->GetLayerID().m_categoryId;
            layer = loading->GetLayerID().m_layerId;
        }
    } else if (auto* mission = GetComponent<CMissionComponent>()) {
        if (mission->HasValidEntityLoadCategory())
            category = mission->GetEntityLoadCategory();
        if (mission->HasValidMissionLayer())
            layer = mission->GetMissionLayerId();
    }
    categoryId = category;
    layerId = layer;
}

// 1806FCB60  code/engine/entity/entity.cpp:1633
void CEntity::RemoveFromSecto(int sector) { m_curSector = m_curSector == sector ? -1 : m_curSector; }

// 1806FE980  code/engine/entity/entity.cpp:1641
TEntityHandle<CEntity> CEntity::GetHierarchyRoot() {
    TEntityHandle<CEntity> root = GetHandle();
    for (;;) {
        CBindingComponent* binding = root.GetPtr()->m_bindingComponent;
        if (!binding || !binding->GetParent().GetPtr())
            return root;
        root = binding->GetParent();
    }
}

// 180706670  code/engine/entity/entity.cpp:1657
void CEntity::GetHierarchyEntities(ndVector<TEntityHandle<CEntity>>& entities) {
    entities.InlinePushBack(GetHandle());
    if (CBindingComponent* binding = m_bindingComponent) {
        for (TEntityHandle<CEntity>* i = binding->BeginChild(); i != binding->EndChild(); ++i) {
            TEntityHandle<CEntity> child = *i;
            if (child.GetPtr())
                child.GetPtr()->GetHierarchyEntities(entities);
        }
    }
}

// 1806FB690  code/engine/entity/entity.cpp:1674
unsigned int CEntity::GetHierarchyLevel() { return m_hierarchyLevel; }

// 180702C90  code/engine/entity/entity.cpp:1679
void CEntity::ComputeHierarchyLevel() {
    CBindingComponent* binding = m_bindingComponent;
    unsigned char level = 0;
    if (binding && binding->GetParent().GetPtr())
        level = binding->GetParent().GetPtr()->m_hierarchyLevel + 1;
    if (level != m_hierarchyLevel) {
        // The lists are by level, so that a parent has moved before its children are updated.
        CEntityUpdateManager::GetInstance()->UnregisterForUpdate(this, true);
        m_hierarchyLevel = level;
        CEntityUpdateManager::GetInstance()->RegisterForUpdate(this, true);
    }
    if (binding) {
        for (TEntityHandle<CEntity>* i = binding->BeginChild(); i != binding->EndChild(); ++i) {
            TEntityHandle<CEntity> child = *i;
            if (child.GetPtr())
                child.GetPtr()->ComputeHierarchyLevel();
        }
    }
}

// 1806FCB80  code/engine/entity/entity.cpp:1711
void CEntity::SetRemoving(bool removing) {
    if (IsRemoving() == removing)
        return;
    m_internBool.m_removing = removing;
    if (removing)
        CEntityUpdateManager::GetInstance()->UnregisterForUpdate(this, true);
    else
        CEntityUpdateManager::GetInstance()->RegisterForUpdate(this, true);
}

// 1807176A0  code/engine/entity/entity.cpp:1723
void CEntity::CreateAndSetupComponentsFromSource(const ndVector<CStringID>& types, const TEntityHandle<CEntity>& source,
                                                 TEntityHandle<CEntity> target) {
    for (const CStringID *type = types.Begin(), *end = types.End(); type != end; ++type) {
        CEntityComponent* original = source.GetPtr()->GetComponent(*type);
        if (!original)
            continue;
        CEntity* entity = target.GetPtr();
        CEntityComponent* component = CEntitySystem::GetInstance()->GetComponentFactory().InlineCreateObject(*type);
        if (component) {
            entity->AddAndInitComponent(component);
            component->SetDynamic(false);
            component->SetupDynamicFromSource(original);
        }
    }
}

// 1806FEA50  code/engine/entity/entity.cpp:1742
unsigned int CEntity::GetResourceCount() const { return m_entityRes->NbChildren(); }

// 1806FB6A0  code/engine/entity/entity.cpp:1747
void CEntity::SetResourceCount(unsigned int count) { m_entityRes->Reserve(count); }

// 1806FEA60  code/engine/entity/entity.cpp:1752
bool CEntity::PreSave() {
    bool changed = false;
    for (uint32 i = 0; i < m_components.Size(); i++) {
        if (m_components[i])
            changed |= m_components[i]->PreSave();
    }
    return changed;
}

// 1806FEAE0  code/engine/entity/entity.cpp:1767
void CEntity::Validate(CBaseErrorReport_Legacy& report) {
    for (uint32 i = 0; i < m_components.Size(); i++) {
        if (m_components[i])
            m_components[i]->Validate(report);
    }
}

// 180710F80  code/engine/entity/entity.cpp:1778
CBindingComponent* CEntity::CreateBindingComponent() {
    CEntityComponent* binding =
        CEntitySystem::GetInstance()->GetComponentFactory().InlineCreateObject(CBindingComponent::GetClassTypeId());
    AddAndInitComponent(binding);
    return static_cast<CBindingComponent*>(binding);
}

// 180702DD0  code/engine/entity/entity.cpp:1803
void CEntity::OnEntityMove(CEntityComponent* component) {
    CDualBindingComponent* dual = DynamicCast<CDualBindingComponent>(m_bindingComponent);
    if (dual && !dual->IsDualBound())
        dual->SetDualWorldMatrix(m_matrix);
    CEntityMoveEvent event;
    event.SetComponentToIgnore(component);
    OnEvent(event);
    CWorld::GetInstance()->UpdateEntitySector(GetHandle(), false);
    if (m_awakeCounter == 0)
        CEntityUpdateManager::GetInstance()->RegisterForUpdate(this, true);
    m_awakeCounter = kAwakeUpdates;
}

// 180709D70  code/engine/entity/entity.cpp:1824
void CEntity::OnRegisterForUpdate() {
    if (m_internBool.m_wasNeverReady) {
        m_internBool.m_wasNeverReady = false;
        CEntitySystem::GetInstance()->OnEntityReady(GetHandle());
    }
}

// --- code/engine/entity/entity.h: what the original has out of line

// 1805DFB40  code/engine/entity/entity.h:131
void CEntity::SetPos(ndVec_tpl<float, 3> pos) { SetPos(pos, nullptr); }

// 1805E1DF0  code/engine/entity/entity.h:200
CEntityComponent* CEntity::GetComponentByIndex(unsigned int index) { return m_components[index]; }

// 180640F00  code/engine/entity/entity.h:216
CPathID CEntity::GetArchetypeResId() const { return m_archetypeResId; }

// 1806FB860  code/engine/entity/entity.h:260
void CEntity::SetIsLargeEntity(bool large) { m_internBool.m_isLargeEntity = large; }

// 1806FB880  code/engine/entity/entity.h:313
bool CEntity::GetIsLargeEntity() const { return m_internBool.m_isLargeEntity; }

// 1806FB890  code/engine/entity/entity.h:326
void CEntity::SetIsStatic(bool isStatic) { m_internBool.m_isStatic = isStatic; }

// 1806FB8B0  code/engine/entity/entity.h:327
bool CEntity::GetIsStatic() const { return m_internBool.m_isStatic; }

// 1807073B0  code/engine/entity/entity.h:338
void CEntity::SetArchetypeResId(CPathID id) { SetArchetype(id); }
