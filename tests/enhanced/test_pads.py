"""P0117: which slots are asked for a pad, and when"""
import random
import struct

import test_hid_xinput as pads
from session import Session

UPDATE = pads.sym("Update", "UEAAXMPEAVEventHandler@2@@Z")
FREQUENCY = 10_000_000
clock = [0]


def counter(r):
    r.write(r.arg(0), struct.pack("<q", clock[0]))
    return 1


def frequency(r):
    r.write(r.arg(0), struct.pack("<q", FREQUENCY))
    return 1


def slot(m, i, connected, buttons=0):
    m.write(pads.PADS + 0x40 * i, bytes([connected, connected]) + bytes(6) + pads.pad(buttons) + pads.caps())


class Game:
    def __init__(self, s, there=()):
        s.m.reset()
        self.s, w = s, s.w
        clock[0] = 1000
        manager = pads.manager(w)
        w.u8(manager + 0x117, 1)
        w.u64(w.va("?ms_instance@InputManager@HID@@1PEAV12@EA"), manager)
        self.driver = pads.driver(w, [pads.info((pads.pad(), pads.pad()), connected=0) for _ in range(4)])
        for i in range(4):
            slot(s.m, i, i in there)

    def frame(self, seconds):
        """The slots that were asked"""
        clock[0] += int(seconds * FREQUENCY)
        self.s.run(UPDATE, [self.driver, ("f", seconds), 0])
        return [c[1] for c in self.s.m.calls if c[0] == "XInputGetState"]

    def connected(self):
        return [self.s.m.read(self.driver + 0xA0 + 0x54 * i + 0x50, 1)[0] for i in range(4)]


def check(call):
    with Session(call) as s:
        g = Game(s, there=(1,))
        first = g.frame(0.001)
        assert sorted(first) == [0, 1, 2, 3], f"all are looked at at first, not {first} {s.m.calls}"
        assert g.connected() == [0, 1, 0, 0]
        asked = [g.frame(0.001) for _ in range(2000)]
        assert all(1 in a for a in asked), "the pad that is there is read in every frame"
        others = [i for a in asked for i in a if i != 1]
        assert len(others) <= 9 and set(others) == {0, 2, 3} and max(map(len, asked)) <= 2, f"empty slots in 2 s: {others}"
        # one is plugged in, used, and taken away with a button held
        slot(s.m, 3, 1)
        frames = 0
        while not g.connected()[3]:
            g.frame(0.01)
            frames += 1
            assert frames <= 101, "a new pad isn't seen within a second"
        slot(s.m, 3, 1, buttons=0x1000)
        g.frame(0.01)
        assert s.m.read(g.driver + 0xA0 + 4 * 0x54 + 4, 4) == b"\3\0\0\0", "the pad that is used isn't the current one"
        slot(s.m, 3, 0)
        g.frame(0.01)
        assert g.connected() == [0, 1, 0, 0]
        for _ in range(3):
            g.frame(0.01)
            assert not s.run(pads.sym("HasThereBeenAnyKeyInput", "UEAA_NXZ"), [g.driver], "bool", original=True), "a button of a pad that is gone"
        # slow frames don't look at more of them
        assert max(len(g.frame(3.0)) for _ in range(8)) == 2


def answering(seed):
    """Every slot has a pad, or the game isn't in front; the first frame looks at all slots."""
    rng = random.Random(seed)
    return pads.update([(1, rng.random() < 0.8, rng.choice((pads.pad(), pads.pad(1), pads.pad(lx=9000)))) for _ in range(4)],
                       [pads.info((pads.pad(rng.randrange(9)), pads.pad(rng.randrange(9))), idle=rng.random(), index=rng.randrange(2),
                                  connected=rng.random() < 0.7, on=rng.randrange(2)) for _ in range(4)], rng.randrange(4), rng.random() < 0.8)


faithful = next(c for c in pads.CASES if c["name"] == UPDATE)
CASES = [{**faithful, "imports": {**faithful["imports"], "QueryPerformanceCounter": counter, "QueryPerformanceFrequency": frequency},
          "same": [answering(i) for i in range(60)], "check": check}]
