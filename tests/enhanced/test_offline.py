"""P0003, P0004, P0005: no Uplay or Steam client, no DLL check, no store ownership check."""
CASES = []


def case(name, ret, expected, args=(), extra=None):
    def check(call):
        got = call(list(args))
        if expected is None:
            assert got is None, f"{name}: {got!r}"
        elif expected == "text":
            assert got >= 0x200000000, f"{name}: {got:#x} is not a string of the replacement"
            assert call(list(args), original=True) == 0, f"{name}: the original should have no string without a client"
        else:
            assert got == expected, f"{name}: {got!r}, not {expected!r}"
    CASES.append({"name": name, "ret": ret, "check": check, **(extra or {})})


# ---- P0003: VerifyUplayDll exits the process when uplay_r1_loader64.dll is not loaded; ours does nothing.
# (The original's exit(-1) path is not called here: after the noreturn exit its code falls into an int3 pad.)
def verify_uplay_dll(call):
    assert call([]) is None, "VerifyUplayDll must just return"


def must_not_call(name):
    def fail(r):
        raise AssertionError(f"{name} was called")
    return fail


CASES.append({"name": "?VerifyUplayDll@@YAXXZ", "ret": "void", "check": verify_uplay_dll,
              "imports": {"GetModuleHandleW": must_not_call("GetModuleHandleW"), "exit": must_not_call("exit")}})

# ---- P0004: IsSteamVersion is always false, even when both Steam files exist (IsFileExists faked true).
def steam_version(call):
    assert call([], original=True) == 1, "the original should take the Steam branch when the files exist"
    assert call([]) == 0, "the replacement must never be the Steam version"


CASES.append({"name": "?IsSteamVersion@CSteamClient@@SA_NXZ", "ret": "bool", "check": steam_version,
              "fakes": {0x180C4C670: lambda r: True}})  # ?IsFileExists@@YA_NPEBG@Z

# ---- P0005: the 35 UPLAY_* import thunks. Return kind, value and sample arguments of each replacement.
UPLAY = [
    ("UPLAY_Quit", "void", None, ()),
    ("UPLAY_Update", "void", None, ()),
    ("UPLAY_USER_IsConnected", "bool", True, ()),
    ("UPLAY_USER_ClearGameSession", "void", None, ()),
    ("UPLAY_OVERLAY_Show", "u32", 0, (5, 0)),
    ("UPLAY_USER_IsOwned", "bool", True, (0x30,)),
    ("UPLAY_FRIENDS_GetFriendList", "u32", 1, (0xFF, 0)),
    ("UPLAY_GetNextEvent", "bool", False, (b"\0" * 64,)),
    ("UPLAY_GetLastError", "void", None, (b"previous error",)),
    ("UPLAY_FRIENDS_Init", "u32", 0, (0,)),
    ("UPLAY_PARTY_Init", "u32", 0, (3,)),
    ("UPLAY_PARTY_InvitePartyToGame", "u32", 0, (0,)),
    ("UPLAY_PARTY_GetFullMemberList", "u32", 1, (0,)),
    ("UPLAY_PARTY_SetUserData", "u32", 0, (0,)),
    ("UPLAY_USER_SetGameSession", "void", None, (1,)),
    ("UPLAY_PARTY_ShowGameInviteOverlayUI", "u32", 0, (0,)),
    ("UPLAY_PARTY_SetGuest", "u32", 0, (0,)),
    ("UPLAY_PARTY_InviteToParty", "u32", 0, (0,)),
    ("UPLAY_PARTY_IsPartyLeader", "bool", True, (0,)),
    ("UPLAY_GetOverlappedOperationResult", "u32", 0, (0, 0)),
    ("UPLAY_HasOverlappedOperationCompleted", "bool", False, (0,)),
    ("UPLAY_Release", "void", None, ()),
    ("UPLAY_ACH_GetAchievements", "u32", 0, (0,)),
    ("UPLAY_ACH_EarnAchievement", "u32", 0, (1,)),
]
for name, ret, expected, args in UPLAY:
    case(name, ret, expected, args)

# Saves (enhanced/files/saves.cpp): what needs no files. The rest is tests/enhanced/native/saves_test.cpp.
for name, args in [("UPLAY_SAVE_Remove", (1, 0)), ("UPLAY_SAVE_GetSavegames", (0, 0)), ("UPLAY_SAVE_SetName", (1, b"slot0")),
                   ("UPLAY_SAVE_Close", (1,)), ("UPLAY_SAVE_Write", (1, 4, 0, 0)), ("UPLAY_SAVE_Open", (0, 1, 0, 0)),
                   ("UPLAY_SAVE_Read", (1, 4, 0, 0, 0, 0))]:
    case(name, "u32", 0, args)

# The original thunk was the loader's UPLAY_Startup, which reports failure with no client; ours succeeds.
def startup(call):
    args = [0x48C7E, 1, b"Far Cry 4"]
    assert call(args, original=True) == 1, "the original should report the client's failure"
    assert call(args) == 0, "the replacement must let the engine start"


CASES.append({"name": "UPLAY_Startup", "ret": "u32", "check": startup,
              "imports": {"UPLAY_Startup": lambda r: 1}})

# The identity getters returned null with no client (they check UPLAY_USER_IsConnected); ours return strings.
for name in ("UPLAY_USER_GetAccountIdUtf8", "UPLAY_USER_GetUsernameUtf8", "UPLAY_USER_GetTicketUtf8"):
    case(name, "u64", "text", extra={"imports": {name: lambda r: 0}})
