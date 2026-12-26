"""Pair selected statics with the PC MAP, including their guards and atexit callbacks."""
from external import STATIC, Coff


def locals_for(fn, block, guard, objects, callbacks=()):
    """Clang 18 names these block 1 and guard 1. The PC compiler numbered them in the original unity build."""
    names = {f"?$S1@?1?{fn}@4IA": f"?$S{guard}@?{block}?{fn}@4IA"}
    for name, kind in objects.items():
        names[f"?{name}@?1?{fn}@4{kind}"] = f"?{name}@?{block}?{fn}@4{kind}"
    for name in callbacks:
        names[f"??__F{name}@?1?{fn}@YAXXZ"] = f"??__F{name}@?{block}?{fn}@YAXXZ"
    return names


def descriptor_exits(*classes):
    """The descriptor exit handlers already have the right names, but are local in the COFF object."""
    names = [f"??__F?ms_descriptor@{cls}@@1VCNomadObjectDescriptorBSS@@A@@YAXXZ" for cls in classes]
    return {name: name for name in names}


LIB_MAP = ("?GetLibMap@CNomadDb@@QEBAAEBV?$ndHashMap@_KPEAVCNomadDbObject@@V?$NomadDefaultHashFunctor@_K@@"
           "VndHashMapContainerInterface@@$03V?$TagMarker@$0A@@Gear@@@@VCStringID@@@Z")
FRAME = "?m_critFrame@CMemFrameHeap@@0VCCritSection@@A@@YAXXZ"
TYPE_EXIT = "??__FtypeName@?1??GetClassTypeName@?$CNomadDbObjectSeqId@{}@@SAPEBDXZ@YAXXZ"
SIGNAL = "?{}@CWeaponFireBulletStrategy@@UEAAAEBVCStringID@@PEAVCPawn@@@Z"

# The cited instructions in pc_proto access these statics or register their destructors.
PC_LOCALS = {
    # 180027D71..180027EE2, one guard word for five initializations.
    "src/code/core/mem/memmng.cpp": locals_for(
        "?Init@CMemMng@@SAXXZ", 4, 3,
        {"counters": "UMemCounts@2@A", "csMemMng": "VCCritSection@@A", "csMemMngBucket": "VCCritSection@@A",
         "csMemMngFrame": "VCCritSection@@A"},
        ("autoShutdownMemMng", "counters", "csMemMng", "csMemMngBucket", "csMemMngFrame")),
    # 182416840 constructs m_critFrame and registers 1824B4E10. This is the file's only dynamic initializer.
    "src/code/core/mem/memmngframe.cpp": {
        "_GLOBAL__sub_I_memmngframe.cpp": "??__E" + FRAME,
        "??__F" + FRAME: "??__F" + FRAME,
    },
    # 180061C06..180061C36
    "src/code/platforms/win32/core/mem/memmngprivateplatform.cpp": locals_for(
        "?Init@MemMngLowLevelAlloc@@YAXXZ", 1, 18, {"s_sc": "VCCritSection@@A"}, ("s_sc",)),
    # 180063FD0 and 180077C80
    "src/code/core/xml/readonlyxml.cpp": locals_for(
        "?getInvalidNode@CReadOnlyXmlNode@@AEBAAEBVXmlConstNodeRef@@XZ", 1, 5, {"s_invalidNode": "V3@B"}, ("s_invalidNode",)),
    "src/code/core/xml/xml.cpp": locals_for(
        "?getInvalidNode@CXmlNode@@QEBAAEBVXmlConstNodeRef@@XZ", 1, 6, {"s_invalidNode": "V3@B"}, ("s_invalidNode",)),
    # 1800CE2B2..1800CE2EA
    "src/code/engineservices/nomaddb/nomaddb.cpp": locals_for(LIB_MAP, 6, 2, {"emptyMap": "V3@A"}, ("emptyMap",)),
    "src/code/engineservices/nomaddb/nomaddbobjectsequentialid.cpp": {
        # 1800BE7A2 and 1800BE8A2. The guard and typeName itself already have external linkage.
        **{TYPE_EXIT.format(t): TYPE_EXIT.format(t) for t in "EG"},
        # 182417440 and 182417450
        **descriptor_exits("?$CNomadDbObjectSeqId@E", "?$CNomadDbObjectSeqId@G"),
    },
    # 180D0F2C0 and 180D0F2F0
    "src/code/game/weapons/weaponfirebulletstrategy.cpp": {
        **locals_for(SIGNAL.format("GetUseSignal"), 1, 37, {"fire_bullet": "V3@B"}),
        **locals_for(SIGNAL.format("GetNoUseWhenRunningSignal"), 1, 38, {"sprint_to_fire": "V3@B"}),
    },
    # Each callback passes the associated descriptor to ClearAndFree at 180379EF0.
    # 1824B5CC0, 1824B5CD0, 1824B5CE0, 1824B5CF0 and 1824B5D00
    "src/code/engineservices/nomadconfigobject/engineservicesconfig.cpp": descriptor_exits(
        "CCrashHandlerConfig", "CBloombergConfig", "CAlternateBloombergServerConfig", "CEngineServicesConfig"),
    "src/code/engineservices/nomadconfigobject/nomadconfigobject.cpp": descriptor_exits("CNomadConfigObject"),
    # 1824B5D20, 1824B5D30, 1824B5D40 and 1824B5D50
    "src/code/engineservices/nomaddb/nomaddbobject.cpp": descriptor_exits("CNomadDbObject", "CNomadDbObject32"),
    "src/code/engineservices/nomaddb/nomaddbobjectgenid.cpp": descriptor_exits("CNomadDbObjectGenId"),
    "src/code/engineservices/nomaddb/nomaddbobjectnamed.cpp": descriptor_exits("CNomadDbObjectNamed"),
    # 1824C00C0, 1824C1270 and 1824C1390
    "src/code/engine/entity/component/entitycomponent.cpp": descriptor_exits("CEntityComponent"),
    "src/code/engine/entity/entity.cpp": descriptor_exits("CEntity"),
    "src/code/engine/entity/baseentity.cpp": descriptor_exits("CBaseEntity"),
}


def expose_locals(build, source, obj, original):
    """Give a link-only copy of the object the verified MAP names. Keep the compiler output intact for incremental builds."""
    names = PC_LOCALS.get(source.as_posix()) if build == "pc_proto" else None
    if not names:
        return obj
    targets = set(names.values())
    if len(targets) != len(names):
        raise ValueError(f"{source}: multiple locals map to one name")
    for target in sorted(targets):
        matches = original.get(target, [])
        if len(matches) != 1 or ("f" in matches[0]["flags"]) != target.startswith(("??__E", "??__F")):
            raise ValueError(f"{source}: expected one matching MAP symbol of the correct kind for {target}")
    coff = Coff(obj)
    found = {}
    for at, name, section, kind in coff.symbols():
        if section <= 0:
            continue
        if name in names:
            if kind != STATIC or name in found:
                raise ValueError(f"{source}: expected one local definition of {name}")
            found[name] = at
        elif name in targets:
            raise ValueError(f"{source}: local would collide with {name}")
    if missing := names.keys() - found.keys():
        raise ValueError(f"{source}: missing local definitions: {sorted(missing)}")
    for name, at in found.items():
        coff.set(at, names[name])
    coff.path = obj.parent.parent / "locals" / obj.name
    coff.path.parent.mkdir(exist_ok=True)
    coff.save()
    return coff.path
