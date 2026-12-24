"""P0006"""
import struct

import test_engine_inputcontroller as faithful
from test_engine_inputcontroller import MOUSE, PAIR, PAIR_ALWAYS, binding, scene

SENSITIVITY = 0.0002


def look(x, y, last=(0, 0), stick=(0.0, 0.0), moved=1, accel=None):
    """The game's own two bindings of `look`: a stick that is always read, and the mouse."""
    return scene([binding(PAIR_ALWAYS, 2, 3, dead=(0.2, 0.95, 0.1)),
                  binding(PAIR, 0, 1, kind=MOUSE, sensitivity=SENSITIVITY, curve=(0.5, 0.2), last=last, sent=1)],
                 values=[x, y, *stick], moved=moved, accel=accel)


def sent(call, *args, original=False, **more):
    """(x, y, whether it is marked as the mouse's) of the one action that was sent"""
    call(look(*args, **more), original)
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



# Without a moving mouse nothing changes: every other kind of binding, and a stick next to a mouse at rest.
CASES = [{"name": "?Update@CInputController@@QEAAXPEAVCInputUpdateContext@@I@Z", "ret": "void", "check": mouse,
          "fakes": faithful.FAKES, "imports": faithful.IMPORTS,
          "same": faithful.INPUTS[:200]
          + [look(0, 0, stick=s, moved=m) for s in faithful.STICKS for m in (0, 1)] + faithful.INPUTS[-4:]}]
