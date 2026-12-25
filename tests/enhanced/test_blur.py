"""P0100, P0101: no motion blur and no depth of field, and with their settings on the game's own choice."""
from settings_of import configure

SET, GET = "?GFX_SetForceDisableMotionBlur@@YAXH@Z", "?GFX_GetForceDisableMotionBlur@@YAHXZ"
DEPTH = "?GFX_GetForceDisableDepthOfField@@YAHXZ"


def blur(setting):
    def setup(w):
        configure(w, motion_blur=setting, depth_of_field=setting)
        return []
    return setup


def option(off):
    return lambda w: [off]


def motion_blur(call):
    # each call starts from a fresh machine, where the option was never set: the game's own state then is "not off"
    assert call(blur(0)) == 1, "off, whatever the option says"
    assert call(blur(1)) == call(blur(1), original=True) == 0, "the game's own"


def option_kept(call):
    for off in (0, 1):
        call(option(off))
        ours = {v for v in call.globals.values()}
        call(option(off), original=True)
        assert ours == {v for v in call.globals.values()}, "the option is remembered as the original does"


def depth(call):
    assert call(blur(0)) == 1
    assert call(blur(1)) == call(blur(1), original=True) == 0


CASES = [{"name": GET, "ret": "u32", "check": motion_blur}, {"name": SET, "ret": "void", "check": option_kept},
         {"name": DEPTH, "ret": "u32", "check": depth}]
