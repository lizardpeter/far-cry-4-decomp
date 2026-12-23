# Nomad objects: how the game describes its data

Almost every class with data in files or saved games derives from `CNomadObject` (`code/engineservices/nomadobject`) and
registers its members by name. Loading and saving walk that list; no class has reading code of its own.

## Classes

`CDynamicType` gives each class a type ID, the CRC32 of its name (`CStringID`), and `GetHierarchyInfo()`: the name, the
depth and the IDs from the root down, filled in on first use. `IsAKindOf` compares one ID at each level. A template's
name is its own with the argument's added, as in `CNomadDbObjectSeqIdunsigned char`.

Each class has a static `CNomadObjectDescriptor` (0x18 bytes): a vector of `CMemberBase*` and a flag. The first
`GetDescriptor()` runs `RegisterProperties()`, which

1. returns if the flag is set (`BeginRegisterProperties`);
2. has the parent register itself, makes this class's vector the thread's active container (thread-local
   `g_activeContainer`), copies the parent's member pointers into it and sets the flag;
3. creates the class's own members. Each `Create` function appends to the active container.

So a descriptor holds all members, the root class's first, in the order they are loaded.

```cpp
BEGIN_NOMAD_PROPERTIES(CNomadDbObjectGenId)
    CMemberFactory::Create<GenericTypeHandler>("hidGenKey", NOMAD_MEMBER(CNomadDbObjectGenId, m_id, 19), nullptr);
    CMemberFactory::Create<GenericTypeHandler>("hidName", NOMAD_MEMBER(CNomadDbObjectGenId, m_name, 19), nullptr);
END_NOMAD_PROPERTIES
```

The macro names are ours. `NOMAD_MEMBER` packs `offset << 6 | flags` in a pointer of the member's type, as the original does.

## Members

`CMemberBase` (0x20 bytes): vtable, `CSerializationID` at 8 (the name and its CRC32), flags at 0x18, `EValueType` at 0x19.

| flag | the member takes part in |
|---|---|
| 1, 2 | `Load`, `Save`: data files |
| 4, 8 | `LoadState`, `SaveState`: saved games |
| 0x10 | `GetUiInfo`: the description for the editor |

Usual sets are 3, 12, 15, 19 and 31. The flags are a field in `CGenericMember` and a template argument in the others.

| class | size | reaches the value by |
|---|---|---|
| `CGenericMember<T, Handler>` | 0x30 | offset at 0x20 |
| `CVirtualMember` | 0x38 | a setter and a getter |
| `COffsetMember` | 0x30 | one element of an array member |
| `CContainerMember` | 0x50 | a container, with an element handler |
| `CGroupMember` | 0x38 | its own member list, in a child node of its name |
| `CConditionalGroupMember` | 0x48, or 0x50 when the class has several bases | the same, when a function of the object agrees |
| `CSerializationEvent` | 0x28 | no value: calls a function of the object, for instance after loading |
| `CEnumMember` | 0x38 | no value: lists an enumeration's names for the editor |

`uiWrapper` is an optional `UiGenericType` that adds attributes to the member's description.

## Type handlers

A handler is a struct of static functions with the same five operations on a `T&`, an `ISerializableNode` and a name.

- `BasicTypeHandler<T>`: one attribute, through `getAttr` and `setAttr`. A missing attribute leaves the value as it was.
- `GenericTypeHandler<T>`: the same for basic types; for a nomad object, a child node of the member's name, or the
  parent's own node when the name is invalid. No child leaves the object as it was.
- `BasicTypeHandlerEnum<T>`: one attribute, always an `int`, whatever the size of `T`.
- `NoChildTypeHandler<T>`: a container's element, whose node is already its own.
- `DynamicTypeCreatorTypeHandler<T*>`: an object of a class known only from the data. The attribute
  `hid_DTCTH_ClassName` (0x25368426) holds the type ID, `CDynamicTypeFactory` creates the object, and that loads itself.
  Without the node the pointer becomes null. Read from the original (1806752E0), not yet reconstructed.

`GenericContainerHandler` empties the container, counts the children with the element's name, reserves, then adds and
loads one element for each. `LoadState` doesn't reserve. A basic element is the attribute `m_valueID` of its node.

## Loading and saving an object

`CNomadObject::Load(node)` calls `Load` on each member of the descriptor. If the node still has an XML tree behind it
(`GetLegacyXML`), the class's `LoadFromXML_Legacy` follows. `Save`, `LoadState` and `SaveState` only walk the members.
`LoadFromXML` and `SaveToXML` put a `CTextNode` around the XML first. Files name nodes and attributes by CRC32, so a
member's string has to match exactly, and renaming one loses its data.

## Library objects (`nomaddb`)

`CNomadDb` keeps shared objects by type ID, then by a 64-bit key. Their base, `CNomadDbObject`, is reference counted.
The key comes from the name (`CNomadDbObjectNamed`), a generated ID (`GenId`) or the next free number (`SeqId`, 8 or 16
bits). An object asked for before its library has loaded is made empty in a temporary map; the library then fills in
that same object, so pointers to it stay good. Renaming moves the object to its new key and calls the library callbacks.

## Configuration (`nomadconfigobject`)

A `CNomadConfigObject` member's `UiNomadConfigObject` says whether it belongs in the profile, the config file or the
console. `Save` writes only members whose description has the current tag (`UseInProfile` at first).

## Order of calls at start-up

Type registration happens in static constructors: `CDynamicTypeFactory` maps a type ID to a creator function. Members
are registered later, when a class's descriptor is first asked for.
