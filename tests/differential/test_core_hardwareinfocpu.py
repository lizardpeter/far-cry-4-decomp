"""Private::CPUInfo and CPUCount on a number of computers (cpus.py)."""
import struct

from cpus import COMPUTERS, install

state = {}


def model(name):
    return lambda r: state["models"][name](r)


IMPORTS = {n: model(n) for n in ("GetProcessAffinityMask", "SetThreadAffinityMask", "GetCurrentProcess", "GetCurrentThread",
                                 "Sleep")}


def on(name, build=lambda w: [w.alloc(b"\xCC" * 4) for _ in range(3)]):
    def setup(w):
        computer = COMPUTERS[name]
        install(w.m, computer)
        state["models"] = computer.models(log=True)
        return build(w)
    return setup


# The original runs off its arrays with 32 processors or more.
WORKING = [n for n, c in COMPUTERS.items() if len(c.processors) < 32]
CASES = [
    {"name": "??0CPUInfo@Private@@QEAA@XZ", "ret": "ptr", "inputs": [on(n, lambda w: [w.alloc(b"\xCC" * 0x58)]) for n in COMPUTERS]},
    {"name": "?FindMaskWidth@Private@@YAKK@Z", "ret": "u32", "inputs": [[n] for n in (*range(10), 255, 256, 0xFFFFFFFF)]},
    {"name": "?CPUCount@Private@@YA_NPEAK00@Z", "ret": "bool", "inputs": [on(n) for n in WORKING], "imports": IMPORTS},
]
