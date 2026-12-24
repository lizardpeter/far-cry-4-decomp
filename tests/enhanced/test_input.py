"""P0006"""
import struct

import test_engine_inputcontroller as faithful
from session import Session
from test_engine_inputcontroller import MOUSE, PAIR, PAIR_ALWAYS, binding, scene

UPDATE = "?Update@CInputController@@QEAAXPEAVCInputUpdateContext@@I@Z"
SENSITIVITY = 0.0002


def look(x, y, last=(0, 0), stick=(0.0, 0.0), moved=1, accel=None):
    """The game's own two bindings of `look`: a stick that is always read, and the mouse."""
    return scene([binding(PAIR_ALWAYS, 2, 3, dead=(0.2, 0.95, 0.1)),
                  binding(PAIR, 0, 1, kind=MOUSE, sensitivity=SENSITIVITY, curve=(0.5, 0.2), last=last, sent=1)],
                 values=[x, y, *stick], moved=moved, accel=accel)


def sent(call, *args, original=False, **more):
    """(x, y, whether it is marked as the mouse's) of the one action that was sent"""
    call(clocked(look(*args, **more)), original)
    actions = [c[1] for c in call.observed if c[0] == "Execute"]
    assert len(actions) == 1, f"{len(actions)} actions"
    return (*struct.unpack_from("<ff", actions[0], 4), actions[0][0x28])


def mouse(call):
    for x, y in ((1, 0), (0, -1), (3, 4), (20, -7), (39, 0), (41, 0), (900, -400)):
        for last in ((0, 0), (x, y), (x + 1, y)):
            for accel in (None, 1.6):  # the profile's acceleration
                got = sent(call, x, y, last, accel=accel)
                assert max(abs(got[0] - x * SENSITIVITY), abs(got[1] - y * SENSITIVITY)) < 1e-7 and got[2], \
                    f"counts {x}, {y} after {last} with acceleration {accel} give {got}"
    assert sent(call, 1, 0, (1, 0), original=True)[0] == 0, "the original should drop a repeated movement"
    assert sent(call, 1, 0, original=True)[0] != sent(call, 1, 0)[0], "the original should apply its curve"
    assert sent(call, 90, 0, accel=1.6, original=True)[0] > 2 * 90 * SENSITIVITY, "the original should accelerate"
    assert sent(call, 0, 0, (5, 5))[:2] == (0, 0), "a mouse that stops should stop the view"



def clock(w, dt=0.0166, slowmo=1.0):
    """Frames of `dt` seconds, of which slow motion leaves the game `slowmo`"""
    timer = w.alloc(bytes(0xB0))
    w.write(timer + 0x48, struct.pack("<dd", dt * slowmo, dt))
    w.u64(w.va("?ms_instance@CTimer@@1PEAV1@EA"), timer)


def clocked(item):
    def setup(w):
        clock(w)
        return item(w)
    return setup


HOLDS = "?GetFrameGameTime@CTimer@@QEBAMXZ"


def held(call):
    """How long a key has to be down, in seconds of the player's, and which clicks count"""
    m = call.machine

    def sends(action, frames, dt, slowmo, original):
        """After how many frames with the key down the action comes; the key is up in the frame after them"""
        with Session(call) as s:
            m.fakes = {**m.fakes, m.vas[HOLDS][0]: (HOLDS, lambda r: ("f", dt * slowmo))}
            clock(s.w, dt, slowmo)
            me = faithful.scene([faithful.binding(action, 0)], states=[(1, 0, 0, 0)])(s.w)
            for i in range(frames + 1):
                if i == frames:
                    s.w.write(faithful.WORLD + 4, bytes((0, 0, 1, 0)))
                s.run(UPDATE, me, original=original)
                if any(c[0] == "Execute" for c in s.m.calls):
                    return i + 1
        return 0

    for slowmo in (1.0, 0.25):
        for fps in (30, 144, 1000):
            at = sends(faithful.HOLD, fps, 1 / fps, slowmo, False) / fps
            assert 0.4 - 1e-3 <= at <= 0.4 + 2.5 / fps, f"a hold takes {at} s at {fps} fps, slow motion {slowmo}"
            short, long = (sends(faithful.CLICK, round(t * fps), 1 / fps, slowmo, False) for t in (0.3, 0.42))
            assert short and not long, f"clicks at {fps} fps, slow motion {slowmo}: {short}, {long}"
    assert sends(faithful.HOLD, 144, 1 / 144, 0.25, True) == 0, "in the original a second isn't enough in slow motion"


# Without a moving mouse nothing changes: every other kind of binding, and a stick next to a mouse at rest.
CASES = [{"name": UPDATE, "ret": "void", "check": mouse,
          "fakes": faithful.FAKES, "imports": faithful.IMPORTS,
          "same": [clocked(i) for i in faithful.INPUTS[:200]
                   + [look(0, 0, stick=s, moved=m) for s in faithful.STICKS for m in (0, 1)] + faithful.INPUTS[-4:]]}]
CASES.append({**CASES[0], "same": [], "check": held})
