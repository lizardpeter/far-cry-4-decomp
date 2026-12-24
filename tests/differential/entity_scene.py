"""Entities, components, proxies and the systems around them, built in memory as the game would have them.

A Scene lives for one input. Objects with virtual functions are spies (spies.py): each call is recorded with its object
and arguments. The word before such an object, at -8, is what its GetHierarchyInfo returns.
"""
import struct
import zlib

from spies import Vtables, spy

INVALID = 2**64 - 1
IDENTITY = struct.pack("<16f", *(1.0 if i % 5 == 0 else 0.0 for i in range(16)))
# CEntity::CInternalBool
SLEEPING, LOADED, GARBAGE, USERBBOX, ALWAYS, VISIBLE, BOUND, SHOULD = (1 << i for i in range(2, 10))
INITIALIZING, INITIALIZED, STATIC, REMOVING = (1 << i for i in range(10, 14))
DUAL, LOOKUP, LARGE, SERIALIZING, SERIALIZED, ONFIBER, NEVERREADY = (1 << i for i in (18, 20, 21, 22, 23, 24, 26))
READY = LOADED | SHOULD | VISIBLE | INITIALIZED

ENTITY_CLASS = ("CNomadObject", "CBaseEntity", "CEntity")
COMPONENT_CLASS = ("CNomadObject", "CEntityComponent")
BINDING_CLASS = COMPONENT_CLASS + ("CBindingComponent",)
DUAL_CLASS = BINDING_CLASS + ("CDualBindingComponent",)

P = "QEAA"
HANDLE = "V?$TEntityHandle@VCEntity@@@@"
DELETE_PROXY = "?Delete@CEntityProxy@@AEAAXXZ"


def crc(s):
    return zlib.crc32(s.encode())


def u32(r, va):
    return struct.unpack("<I", r.read(va, 4))[0]


def bucket(key, count):
    """The bucket of a hash map's key (hashmap.h, ndHash)."""
    x = (key & 0xFFFFFFFF) ^ 0xDEADBEEF
    x -= (x >> 31) << 32
    high = int(x / 127773)
    return ((16807 * (x - high * 127773) - 2836 * high) & 0xFFFFFFFF) % count


def by_value(name, spec, result=0, index=1):
    """A spy for a function that takes a handle by value: it logs the proxy and its count, and drops the reference."""
    inner = spy(name, spec, result)

    def fake(r):
        value = inner(r)
        proxy = r.m.u64(r.arg(index))
        refs = u32(r, proxy + 8)
        r.m.calls.append((proxy, refs))
        r.write(proxy + 8, struct.pack("<I", refs - 1 & 0xFFFFFFFF))
        return value
    return fake


VT = Vtables()
_info = lambda r: r.m.u64(r.arg(0) - 8)


def table(name, slots, info=1):
    slots = dict(slots)
    if info is not None:
        slots[info] = ("", 0)
    data = VT.table(name, slots)
    if info is not None:
        VT.fakes[struct.unpack_from("<Q", data, 8 * info)[0]] = _info  # not recorded: how often it is asked is no matter
    return data


COMPONENT_SLOTS = {0: ("pu", 0), 6: ("p", 0), 7: ("p", 0), 8: ("p", 1), 9: ("p", 0),
                   10: ("p", lambda r: r.read(r.arg(0) + 0x130, 1)[0]), 11: ("p", 0), 12: ("p", 0), 13: ("p", 0), 14: ("p", 0),
                   15: ("pb", 0), 16: ("p", 1), 17: ("pb", 0), 18: ("p", 0),
                   19: ("p", lambda r: r.read(r.arg(0) + 0x131, 1)[0]), 20: ("p", 0), 21: ("pp", 0), 22: ("p", 0), 23: ("pb", 0),
                   24: ("p", 0), 25: ("p", lambda r: r.m.u64(r.arg(0) + 0x138)), 26: ("p", 0), 27: ("pp", 0), 28: ("ppu", 0),
                   29: ("pp", 0), 30: ("p", 0), 31: ("pfu", 0), 32: ("p", 0), 33: ("p", 0), 34: ("pp", 0)}
COMPONENT_SLOTS[4] = ("p", lambda r: r.m.u64(r.arg(0) + 0x140))  # PrivateGetEventClientDef
COMPONENT = table("component", COMPONENT_SLOTS)
BINDING = table("binding", COMPONENT_SLOTS | {i: ("p", 0) for i in range(35, 39)})
SET_ENTITY = struct.unpack_from("<Q", table("setentity", {5: ("pp", 0)}), 40)[0]
VT.fakes[SET_ENTITY] = by_value("component[5]", "p")
COMPONENT, BINDING = (t[:40] + struct.pack("<Q", SET_ENTITY) + t[48:] for t in (COMPONENT, BINDING))
ENTITY_SLOTS = {0: ("pu", 0), 4: ("p", 0), 5: ("p", 0), 6: ("p", 0), 7: ("pfu", 0), 8: ("p", 0), 9: ("p", 0), 10: ("p", 0),
                11: ("pp", 0), 12: ("ppu", 0), 13: ("pb", 0), 14: ("p", 1), 15: ("p", 0), 16: ("p", 0), 17: ("pp", 0),
                18: ("pp", 0), 19: ("p", 0)}
ENTITY = table("entity", ENTITY_SLOTS)
UPDATER = VT.table("updater", {0: ("pu", 0), 1: ("pp", 0), 2: ("ppb", 0), 3: ("pp", 0), 4: ("ppb", 0), 5: ("p", 0), 6: ("p", 0),
                               7: ("pfu", 0)})
RESOURCES = VT.table("resources", {i: (s, 0) for i, s in {0: "pu", 2: "p", 3: "p", 27: "p", 28: "pp", 29: "pp", 30: "pp"}.items()}
                     | {5: ("pb", lambda r: r.read(r.arg(0) + 0x101, 1)[0]), 6: ("p", lambda r: r.read(r.arg(0) + 0x100, 1)[0])})
POOL = VT.table("pool", {0: ("pu", 0), 1: ("pp", 0), 2: ("p", lambda r: r.m.u64(r.arg(0) + 8))})
SINK = VT.table("sink", {0: ("pu", 0), 1: ("pp", 0), 2: ("p..", 0), 3: ("pp", 0), 4: ("pp", 0), 5: ("pp", 0), 6: ("pp", 0),
                         7: ("pp", 0), 8: ("p", lambda r: u32(r, r.arg(0) + 8))})
LOOKUP_TABLE = VT.table("lookup", {0: ("pu", 0), 1: ("p", 0)})
EVENT_FUNCTION = struct.unpack("<Q", VT.table("eventclient", {0: ("pp", 1)}))[0]


def event_function(r):
    """A receiver: logs itself and, as the event is on the stack, what is in it."""
    e = r.arg(1)
    r.m.calls.append(("event", r.m.canon(r.arg(0)), r.m.canon(r.m.u64(e)), r.read(e + 0xC, 9), r.read(e + 0x16, 2), r.m.canon(r.m.u64(e + 0x18)),
                      r.m.canon(r.m.u64(e + 0x20))))
    return 1


VT.fakes[EVENT_FUNCTION] = VT.fakes[struct.unpack_from("<Q", ENTITY, 8 * 11)[0]] = event_function  # and CEntity::OnEvent
# The world: which sector an entity is in is none of the entity's business.
W = "@CWorld@@"
VT.fakes |= {n: by_value(n, spec) for n, spec in ((f"?UpdateEntitySector{W}QEAAXV?${HANDLE[3:]}_N@Z", "p.b"),
                                                  (f"?OnAlwaysLoadedChange{W}QEAAXV?${HANDLE[3:]}@Z", "p."))}
FAKES = dict(VT.fakes)

GLOBALS = {"system": "?ms_instance@CEntitySystem@@1PEAV1@EA", "updater": "?ms_instance@CEntityUpdateManager@@1PEAV1@EA",
           "world": "?ms_instance@CBaseWorld@@1PEAV1@EA", "budget": "?ms_instance@CBudgetTimer@@1PEAV1@EA",
           "services": "?ms_instance@CEngineServices@@1PEAV1@EA", "resources": "?ms_instance@CResourceManager@@1PEAV1@EA"}


class Scene:
    def __init__(self, w, buckets=8):
        self.w, self.buckets, self.chains, self.infos = w, buckets, {}, {}
        self.invalid = self.proxy(INVALID)
        w.u64(w.va("?ms_invalidProxy@CEntityProxy@@0PEAV1@EA"), self.invalid)
        self.updater = w.alloc(self.vt(UPDATER) + bytes(0xA8))
        self.world = w.alloc(bytes(0x300))
        self.budget = w.alloc(bytes(0x100))
        self.services = w.alloc(bytes(0x100))
        self.manager = w.alloc(bytes(0x100))
        self.system = w.alloc(bytes(0x128))
        for name, at in (("system", self.system), ("updater", self.updater), ("world", self.world), ("budget", self.budget),
                         ("services", self.services), ("resources", self.manager)):
            w.u64(w.va(GLOBALS[name]), at)
        self.set_system({}, {}, {})

    def vt(self, data):
        return struct.pack("<Q", self.w.alloc(data))

    # --- proxies and their map
    def proxy(self, id, entity=0, refs=1, garbage=0):
        """A new proxy, last of its ID's list."""
        p = self.w.alloc(struct.pack("<QIIQQB7x", id, refs, 0, entity, 0, garbage))
        chain = self.chains.setdefault(id, [])
        if chain:
            self.w.u64(chain[-1] + 0x18, p)
        chain.append(p)
        return p

    def hashmap(self, items, count, key="<Q", tag=0):
        """An ndHashMap's 0x20 bytes over {key: value (8 bytes)}."""
        if not items:
            return struct.pack("<IIIIQQ", 0, 0, count, 0, 0, tag)
        heads = [0] * count
        for k, v in items.items():
            b = bucket(k, count)
            heads[b] = self.w.alloc(struct.pack("<Q", heads[b]) + struct.pack(key, k).ljust(8, b"\0") + struct.pack("<Q", v))
        return struct.pack("<IIIIQQ", 0, len(items), count, 0, self.w.alloc(struct.pack(f"<{count}Q", *heads)), tag)

    def done(self):
        """Writes the proxy map. Call it last."""
        m = self.hashmap({k: c[0] for k, c in self.chains.items()}, self.buckets)
        self.map = self.w.alloc(m)
        self.w.u64(self.w.va("?m_entityProxyMap@CEntityProxy@@0PEAV?$ndHashMap@VEntityId@@PEAVCEntityProxy@@"
                             "V?$NomadDefaultHashFunctor@VEntityId@@@@VndHashMapContainerInterface@@$03V?$TagMarker@$0A@@Gear"
                             "@@@@EA"), self.map)
        return self

    # --- classes
    def info(self, classes):
        """A CDynamicType::SHierarchyInfo."""
        if classes not in self.infos:
            ids = b"".join(struct.pack("<I", crc(c)) for c in classes)
            self.infos[classes] = self.w.alloc(
                struct.pack("<QII", self.w.cstr(classes[-1]), len(classes), 0) + ids.ljust(64, b"\0"))
        return self.infos[classes]

    def object(self, table, size, classes):
        at = self.w.alloc(struct.pack("<Q", self.info(classes)) + bytes(size)) + 8
        self.w.u64(at, self.w.alloc(table))
        return at

    # --- entities
    def component(self, classes=COMPONENT_CLASS, proxy=None, updates=0, flags=1, finalize=1, presave=0, alias=None, table=COMPONENT,
                  size=0x160, events=()):
        """`events`: names of the events it takes."""
        c = self.object(table, size, classes)
        self.w.u64(c + 8, proxy or self.invalid)
        self.w.u8(c + 0x10, flags & 3 | updates << 2)
        self.w.write(c + 0x130, bytes([finalize, presave]))
        self.w.u64(c + 0x138, self.w.cstr(alias or ""))
        self.w.u64(c + 0x140, self.event_def(events))
        if "CBindingComponent" in classes:
            self.w.u64(c + 0x30, self.invalid)
        return c

    def event_def(self, events):
        """A CEventClientDef."""
        base = ("CNomadObject", "CBaseEvent", "CEntityEvent")
        items = sorted((crc(e), self.info(base + (e,))) for e in events)
        return self.w.alloc(self.w.vector([struct.pack("<QQQ", k, EVENT_FUNCTION, i) for k, i in items]) if items else bytes(16))

    def broadcaster(self, clients):
        """A CEventBroadcaster over `clients`, sorted addresses of client()s."""
        return self.w.alloc(struct.pack("<Q", self.w.va("?OnEventPrivate@CEventBroadcaster@@AEAA_NAEBVCBaseEvent@@@Z")) +
                            (self.w.vector([struct.pack("<Q", c) for c in sorted(clients)]) if clients else bytes(16)))

    def client(self):
        return self.w.alloc(struct.pack("<Q", EVENT_FUNCTION))

    def event(self, cls="CEntityMoveEvent", component=0):
        return self.w.alloc(struct.pack("<QIIIBBHQQ", self.w.va(f"??_7{cls}@@6B@"), 0, INVALID & 0xFFFFFFFF, 0, 0, 0, 1, INVALID,
                                        component))

    def entity(self, id, flags=READY, components=(), classes=ENTITY_CLASS, table=ENTITY, refs=1, matrix=IDENTITY, archetype=INVALID,
               sector=-1, awake=0, empty=None, level=0, capacity=None, proxy=True):
        """An entity with a handle to itself. `components`: addresses, 0 for an empty slot, or arguments for component()."""
        e = self.object(table, 0xC0, classes)
        p = self.proxy(id, e, refs) if proxy else self.invalid
        self.w.write(e + 8, struct.pack("<QQQ", id, 0, p) + matrix + struct.pack("<Ii", flags, sector))
        out = []
        for c in components:
            if isinstance(c, dict):
                c = self.component(proxy=p, **c)
            elif c:
                self.w.u64(c + 8, p)
            out.append(c)
        self.w.write(e + 0x98, self.w.vector([struct.pack("<Q", c) for c in out], capacity if capacity else None)
                     if out or capacity else bytes(16))
        self.w.u64(e + 0xA8, archetype)
        self.w.write(e + 0xB8, struct.pack("<BBH", sum(not c for c in out) if empty is None else empty, level, awake))
        self.w.u64(e + 0x90, self.resource())
        return e

    def handle(self, e):
        return self.w.m.u64(e + 0x18)

    def by_value(self, proxy):
        """A handle passed by value: a copy the callee drops."""
        self.addref(proxy)
        return self.w.alloc(struct.pack("<Q", proxy))

    def addref(self, proxy, n=1):
        self.w.u32(proxy + 8, struct.unpack("<I", self.w.read(proxy + 8, 4))[0] + n)

    def components(self, e):
        data, n = struct.unpack("<QI", self.w.read(e + 0x98, 12))
        return [self.w.m.u64(data + 8 * i) for i in range(n)]

    def binding(self, entity, children=(), parent=None, logical=0, bound=0, apply=2, classes=BINDING_CLASS, local=IDENTITY, add=True):
        """Gives an entity a binding component; `children` and `parent` are proxies."""
        c = self.component(classes, size=0x200, table=BINDING)
        for p in children:
            self.addref(p)
        self.w.u64(c + 0x30, parent or self.invalid)
        self.w.write(c + 0x48, self.w.vector([struct.pack("<Q", p) for p in children]) if children else bytes(16))
        self.w.write(c + 0xA0, local)
        self.w.write(c + 0xE8, struct.pack("<BB2xI", logical, bound, apply))
        self.w.u64(c + 8, self.handle(entity))
        self.w.u64(entity + 0x70, c)
        return c

    def resource(self, refs=1, locks=0, loaded=1, failed=0, table=RESOURCES, id=INVALID, archetype=0, count=0):
        r = self.w.alloc(self.vt(table) + struct.pack("<iIQQIHHI", refs, 0, id, 0, 0, locks, 0, 0) + bytes(0xF0))
        self.w.write(r + 0x100, bytes([loaded, failed]))
        self.w.u32(r + 0x38, count)
        self.w.u64(r + 0x50, archetype)
        return r

    # --- the systems
    def tree(self, items, value):
        """An ndMap's 0x30 bytes over {key: value bytes}, at most three; the address of its header is known only when it is
        placed, so the caller passes `at` through fix_tree."""
        assert len(items) <= 3
        nodes = [self.w.alloc(bytes(0x20) + struct.pack("<Q", k) + v) for k, v in sorted(items.items())]
        return nodes

    def place_tree(self, at, items):
        nodes = self.tree(items, None)
        w = self.w
        if not nodes:
            return w.write(at, struct.pack("<QQQIIIIQ", at, at, 0, 0, 0, 0, 0, 0)[:0x30])
        root = nodes[len(nodes) // 2]
        left = nodes[0] if len(nodes) > 1 else 0
        right = nodes[2] if len(nodes) > 2 else 0
        w.write(root, struct.pack("<QQQI", left, right, at, 1))
        for n in (left, right):
            if n:
                w.write(n, struct.pack("<QQQI", 0, 0, root, 0))
        w.write(at, struct.pack("<QQQIIII", nodes[0], nodes[-1], root, 0, 0, len(nodes), 0))

    def pools(self, classes):
        """A CPooledFactory's 0x18 bytes: {class name: the object the pool makes next}."""
        pairs = sorted((crc(c), self.w.alloc(self.vt(POOL) + struct.pack("<Q", made))) for c, made in classes.items())
        return bytes(8) + (self.w.vector([struct.pack("<IIQ", k, 0, p) for k, p in pairs]) if pairs else bytes(16))

    def set_system(self, entities, component_pools, entity_pools, buckets=8, sinks=(), delayed=(), iterating=0, updating=0,
                   dead=(), to_remove=(), pending=()):
        """`entities`: {class name: {ID: proxy}}"""
        w, s = self.w, self.system
        q = lambda items: w.vector([struct.pack("<Q", i) for i in items]) if items else bytes(16)
        for maps in entities.values():
            for p in maps.values():
                self.addref(p)
        for p in to_remove:
            self.addref(p)
        w.write(s, bytes(0x128))
        w.u32(s + 0x10, iterating)
        w.write(s + 0x18, w.vector([struct.pack("<QQ", a, x) for a, x in delayed]) if delayed else bytes(16))
        w.write(s + 0x28, w.vector([struct.pack("<QQ", x, f) for x, f in sinks]) if sinks else bytes(16))
        self.place_tree(s + 0x38, {crc(c): self.hashmap(m, buckets) for c, m in entities.items()})
        w.write(s + 0x68, q(dead))
        w.write(s + 0x78, self.pools(component_pools))
        w.write(s + 0x90, self.pools(entity_pools))
        w.u8(s + 0xC0, updating)
        for at in (0xC8, 0xE8):
            w.write(s + at, struct.pack("<QQ", s + at, s + at))
        w.write(s + 0x108, q(to_remove))
        w.write(s + 0x118, q(pending))

    def sink(self, priority=0):
        return self.w.alloc(self.vt(SINK) + struct.pack("<Q", priority))


def scene(build, seeds, rng, **kw):
    """Inputs: `build(s, rng, i)` fills a Scene and returns the call's arguments."""
    def one(i):
        def setup(w):
            rng.seed(i * 7919 + 13)
            s = Scene(w, **kw)
            args = build(s, rng, i)
            s.done()
            return args
        return setup
    return [one(i) for i in range(seeds)]
