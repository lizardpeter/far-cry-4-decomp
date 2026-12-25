"""P0140: the hardware's description from Windows, on computers and cards the original DLL gets wrong or never met.

The DLL itself isn't in the emulator; tests/enhanced/native/hardware_test.cpp compares with it on a real computer."""
import struct

from cpus import COMPUTERS, install
from d3d11_com import BASE

HELPER = "@CSystemDetectionHelper@@SA"
BEGIN, END = f"?BeginQuery{HELPER}XXZ", f"?EndQuery{HELPER}XXZ"
INFO = f"?GetHardwareInfo{HELPER}PEAVHardware@SystemDetection@Gear@@XZ"
LEVEL, CPU_SCORE, GPU_SCORE = f"?UpdateDxFutureLevel{HELPER}XKK@Z", f"?GetCPUScore{HELPER}MXZ", f"?GetGPUScore{HELPER}MXZ"
CREATE, RELEASE, ENUM_ADAPTERS, ADAPTER_DESC, ENUM_OUTPUTS, MODES = (BASE + 8 * i for i in range(6))
NOT_FOUND = 0x887A0002
MB = 1 << 20

state = {}


class Card:
    def __init__(self, name, vendor, megabytes, outputs=(((1920, 1080, 60, 1),),)):
        self.name, self.vendor, self.megabytes, self.outputs = name, vendor, megabytes, outputs


def put(r, data):
    at = r.alloc(len(data))
    r.write(at, data)
    return at


def new(r, slots, *payload):
    """A COM object with these methods, by slot. What it is about follows the vtable's address."""
    table = put(r, b"".join(struct.pack("<Q", slots.get(i, 0xDEAD00)) for i in range(12)))
    state["alive"] += 1
    return put(r, struct.pack("<Q", table) + struct.pack(f"<{len(payload)}Q", *payload))


def payload(r, i):
    return r.m.u64(r.arg(0) + 8 + 8 * i)


def release(r):
    state["alive"] -= 1
    return 0


def create(r):
    r.write(r.arg(1), struct.pack("<Q", new(r, {2: RELEASE, 7: ENUM_ADAPTERS})))
    return 0


def enum_adapters(r):
    i = r.arg(1) & 0xFFFFFFFF
    if i >= len(state["cards"]):
        return NOT_FOUND
    r.write(r.arg(2), struct.pack("<Q", new(r, {2: RELEASE, 7: ENUM_OUTPUTS, 8: ADAPTER_DESC}, i)))
    return 0


def adapter_desc(r):
    c = state["cards"][payload(r, 0)]
    r.write(r.arg(1), c.name.encode("utf-16le").ljust(256, b"\0") +
            struct.pack("<4I4Q", c.vendor, 1, 2, 3, c.megabytes * MB, 0, 16 << 30, 0))
    return 0


def enum_outputs(r):
    card, i = payload(r, 0), r.arg(1) & 0xFFFFFFFF
    if i >= len(state["cards"][card].outputs):
        return NOT_FOUND
    r.write(r.arg(2), struct.pack("<Q", new(r, {2: RELEASE, 8: MODES}, card, i)))
    return 0


def modes(r):
    assert (r.arg(1) & 0xFFFFFFFF, r.arg(2) & 0xFFFFFFFF) == (28, 0)
    found = state["cards"][payload(r, 0)].outputs[payload(r, 1)]
    if r.arg(4):
        assert struct.unpack("<I", r.read(r.arg(3), 4))[0] >= len(found)
        r.write(r.arg(4), b"".join(struct.pack("<7I", w, h, n, d, 28, 0, 0) for w, h, n, d in found))
    r.write(r.arg(3), struct.pack("<I", len(found)))
    return 0


def windows(name):
    return lambda r: state["models"][name](r)


def display_settings(r):
    assert r.arg(1) & 0xFFFFFFFF == 0xFFFFFFFF
    r.write(r.arg(2) + 0x78, struct.pack("<I", state["hertz"]))
    return 1


def adapters_addresses(r):
    cards = state["network"]
    size = 0x1C0 * len(cards)
    if not size:
        return 232  # ERROR_NO_DATA
    if not r.arg(3):
        r.write(r.arg(4), struct.pack("<I", size))
        return 111  # ERROR_BUFFER_OVERFLOW
    for i, (kind, status, speed) in enumerate(cards):
        at = r.arg(3) + 0x1C0 * i
        r.write(at, bytes(0x1C0))
        r.write(at + 8, struct.pack("<Q", at + 0x1C0 if i + 1 < len(cards) else 0))
        r.write(at + 100, struct.pack("<II", kind, status))
        r.write(at + 184, struct.pack("<Q", speed))
    return 0


def registry(r):
    r.write(r.arg(5), struct.pack("<I", state["megahertz"]))
    return 0


def memory_status(r):
    assert struct.unpack("<I", r.read(r.arg(0), 4))[0] == 64
    r.write(r.arg(0) + 8, struct.pack("<Q", state["memory"]))
    return 1


def version(r):
    assert struct.unpack("<I", r.read(r.arg(0), 4))[0] == 284
    major, minor, pack, product = state["version"]
    r.write(r.arg(0) + 4, struct.pack("<II", major, minor))
    r.write(r.arg(0) + 276, struct.pack("<HHHB", pack, 0, 0, product))
    return 1


def country(r):
    r.write(r.arg(2), b"US\0")
    return 3


FAKES = {CREATE: create, RELEASE: release, ENUM_ADAPTERS: enum_adapters, ADAPTER_DESC: adapter_desc, ENUM_OUTPUTS: enum_outputs,
         MODES: modes}
IMPORTS = {n: windows(n) for n in ("GetProcessAffinityMask", "GetCurrentProcess", "GetCurrentThread",
                                   "GetLogicalProcessorInformationEx", "GetThreadGroupAffinity")}
IMPORTS |= {"VirtualAlloc": lambda r: r.alloc(r.arg(1)), "VirtualFree": lambda r: r.m.free(r.arg(0)),
            "GetModuleHandleW": lambda r: 0x7000, "GetProcAddress": lambda r: CREATE if state["dxgi"] else 0,
            "GetSystemMetrics": lambda r: {0: 2560, 1: 1440, 80: 2}[r.arg(0) & 0xFFFFFFFF],
            "EnumDisplaySettingsA": display_settings, "GetAdaptersAddresses": adapters_addresses, "RegGetValueA": registry,
            "GlobalMemoryStatusEx": memory_status, "GetVersionExW": version, "GetUserGeoID": lambda r: 244, "GetGeoInfoA": country,
            "AcquireSRWLockExclusive": lambda r: 0, "ReleaseSRWLockExclusive": lambda r: 0}
RTX = Card("NVIDIA GeForce RTX 4090", 0x10DE, 24142)


class Computer:
    """The machine as one computer, with the game's calls to the interface."""

    def __init__(self, m, computer="Intel, 8 cores with SMT", cards=(RTX,), dxgi=True, hertz=60, network=(), megahertz=3000,
                 memory=32 << 30, version=(6, 2, 0, 1)):
        self.m = m
        m.reset()
        m.use(FAKES, None, IMPORTS)
        install(m, COMPUTERS[computer])
        state.update(models=COMPUTERS[computer].models(), cards=cards, dxgi=dxgi, hertz=hertz, network=network, alive=0,
                     megahertz=megahertz, memory=memory, version=version)

    def run(self, name, *args, ret="void"):
        out = self.m.call(self.m.recon.exports[name], list(args), ret)
        return struct.unpack("<f", struct.pack("<I", out))[0] if ret == "float" else out

    def method(self, this, slot, *args):
        return self.m.call(self.m.u64(self.m.u64(this) + slot), [this, *args], "u64")

    def part(self, slot):
        return self.method(self.run(INFO, ret="u64"), slot)

    def u32(self, at):
        return struct.unpack("<I", self.m.read(at, 4))[0]

    def text(self, at):
        return bytes(self.m.read(at, 64)).split(b"\0")[0].decode()

    def modes(self):
        """As DetectAvailableResolutions 18018B1F0 walks them."""
        output = self.method(self.method(self.part(0x30), 8, 0), 0x18, 0)
        out = []
        while mode := self.method(output, 8, len(out)):
            out.append(struct.unpack("<4I", self.m.read(mode + 8, 16)))
        return out


def cores(call):
    m = call.machine
    for name, c in COMPUTERS.items():
        g = Computer(m, name)
        assert g.run(CPU_SCORE, ret="float") == c.cores, name
        cpu = g.part(8)
        assert g.u32(cpu + 0x14) == c.cores and g.u32(cpu + 0x10) == len(c.processors), name
        assert g.u32(cpu + 0x1C) == (1 if name.startswith("AMD") else 4), "the vendor"
        assert g.text(g.method(cpu, 8)) == name[:47], "the name"
    g = Computer(m, megahertz=6200)
    assert m.u64(g.part(8) + 8) == 6200 * 10**6, "above what 32 bits hold, where the original's product is cut"
    m.reset()


# The original gives 1 to the first three: 4090 is a GeForce 4 to it, 5070 a GeForce FX (systemdetection64.dll 409F0).
CARDS = [
    (RTX, 5), (Card("NVIDIA GeForce RTX 4060", 0x10DE, 7957), 5), (Card("NVIDIA GeForce RTX 5070", 0x10DE, 12000), 5),
    (Card("NVIDIA GeForce GTX 1060 3GB", 0x10DE, 3010), 5), (Card("AMD Radeon RX 7900 XTX", 0x1002, 24500), 5),
    (Card("NVIDIA GeForce GTX 1050", 0x10DE, 1950), 4), (Card("NVIDIA GeForce GTX 460", 0x10DE, 970), 3),
    (Card("AMD Radeon(TM) Graphics", 0x1002, 485), 2), (Card("Intel(R) UHD Graphics 630", 0x8086, 128), 1)]


def score(call):
    m = call.machine
    for card, wanted in CARDS:
        g = Computer(m, cards=[card])
        assert g.run(GPU_SCORE, ret="float") == wanted, card.name
        assert state["alive"] == 0, f"{card.name}: {state['alive']} DXGI objects are left"
    g = Computer(m, cards=[])
    assert g.run(GPU_SCORE, ret="float") == 1, "no card at all"
    g = Computer(m, dxgi=False)
    assert g.run(GPU_SCORE, ret="float") == 1, "no DXGI"
    g = Computer(m)
    for major, wanted in ((10, 0), (11, 5)):
        g.run(LEVEL, major, 0)
        assert g.run(GPU_SCORE, ret="float") == wanted, f"Direct3D {major}"
    m.reset()


def level(call):
    score(call)


def adapter_and_modes(call):
    m = call.machine
    g = Computer(m, cards=[Card("Two of a kind \u00ae", 0x1002, 8176, (
        ((1920, 1080, 60000, 1001), (1920, 1080, 60, 1), (1920, 1080, 143981, 1000), (1920, 1080, 143981, 1000), (1280, 720, 0, 0)),
        ((800, 600, 60, 1),)))])
    adapter = g.method(g.part(0x30), 8, 0)
    assert g.text(g.method(adapter, 8)) == "Two of a kind ?" and g.u32(adapter + 0xC) == 0x1002
    assert m.u64(adapter + 0x40) == 8176 * MB, "more than WMI's 4 GB"
    assert g.modes() == [(1920, 1080, 32, 60), (1920, 1080, 32, 144), (1280, 720, 32, 60)], g.modes()
    assert g.method(g.part(0x30), 8, 1) == 0 == g.method(adapter, 0x18, 1), "a second one"
    assert g.method(g.part(0x30), 0x10) == 2, "monitors"
    # the monitor is on the other card, as on many laptops: that one's modes, the first one's name
    g = Computer(m, cards=[Card("NVIDIA GeForce RTX 4070 Laptop GPU", 0x10DE, 7900, ()), Card("Intel(R) Iris(R) Xe", 0x8086, 128)])
    assert g.modes() == [(1920, 1080, 32, 60)] and g.run(GPU_SCORE, ret="float") == 5
    # none has a list: the desktop
    for cards, dxgi in (([Card("Remote", 0x1414, 0, ())], True), ([Card("Remote", 0x1414, 0, ((),))], True), ([], True), ([RTX], False)):
        for hertz, wanted in ((165, 165), (1, 60), (0, 60)):
            g = Computer(m, cards=cards, dxgi=dxgi, hertz=hertz)
            assert g.modes() == [(2560, 1440, 32, wanted)], g.modes()
            assert state["alive"] == 0
    # memory, network, Windows
    g = Computer(m, memory=48 << 30, network=[(24, 1, 10**9), (6, 2, 10**9), (71, 1, 866 * 10**6), (6, 1, 10**10), (6, 1, 2**64 - 1)])
    assert m.u64(g.part(0x18) + 8) == 48 << 30
    assert g.u32(g.part(0x20)) & 0xFF == 1 and g.u32(g.part(0x20) + 4) == 0xFFFFFFFF, "a network faster than 4 Gbit/s"
    g = Computer(m, network=[(24, 1, 10**9), (6, 2, 10**9)])
    assert g.u32(g.part(0x20)) & 0xFF == 0 and g.u32(g.part(0x20) + 4) == 0, "nothing connected"
    for v, kind in (((6, 1, 1, 1), 7), ((6, 0, 2, 1), 6), ((6, 1, 1, 3), 0x67), ((6, 2, 0, 1), 0), ((10, 0, 0, 1), 0)):
        g = Computer(m, version=v)
        os = g.part(0x28)
        assert g.u32(os) == kind and g.u32(os + 4) == v[2] and g.text(os + 9) == "US", f"Windows {v}"
    m.reset()


def queries(call):
    """What was found stays until the last EndQuery; the next BeginQuery looks again."""
    m = call.machine
    g = Computer(m, cards=[Card("first", 1, 1000)])
    name = lambda: g.text(g.method(g.method(g.part(0x30), 8, 0), 8))  # noqa: E731
    g.run(BEGIN)
    assert name() == "first"
    state["cards"] = [Card("second", 1, 1000)]
    g.run(BEGIN)
    g.run(END)
    assert name() == "first", "somebody still uses it"
    g.run(END)
    g.run(BEGIN)
    assert name() == "second"
    g.run(END)
    g.run(END)  # one too many
    state["cards"] = [Card("third", 1, 1000)]
    g.run(BEGIN)
    assert name() == "third"
    m.reset()


def case(name, ret, check):
    return {"name": name, "ret": ret, "fakes": FAKES, "imports": IMPORTS, "check": check}


CASES = [case(CPU_SCORE, "float", cores), case(GPU_SCORE, "float", score), case(LEVEL, "void", level),
         case(INFO, "u64", adapter_and_modes), case(BEGIN, "void", queries), case(END, "void", queries)]
