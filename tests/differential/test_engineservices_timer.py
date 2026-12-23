"""code/engineservices/timer (timer, lifetimer, timeabsolute) and the platform's timer_native.cpp files"""
import random
import struct

rng = random.Random(11)
TIMER, VAR = "?ms_instance@CTimer@@1PEAV1@EA", "s_timerVar"
PC_TIME, MM_TIME = "?GetPerformanceCounterTime@@YAMXZ", "?GetMMTime@@YAMXZ"
SLEEP = "?Sleep@System@Gear@@YAXK@Z"
PERIOD = "?s_kfPeriod@CHighPerfTimer@@2NB"
FREQUENCY = 3_312_640


class Clock:
    """The performance counter and the tick count: seeded by an input's setup, each reading moves them on."""
    counter = ticks = step = 0
    frequency = FREQUENCY

    def set(self, counter, step=0, ticks=0, frequency=FREQUENCY):
        self.counter, self.step, self.ticks, self.frequency = counter, step, ticks, frequency

    def qpc(self, r):
        r.write(r.arg(0), struct.pack("<q", self.counter))
        self.counter += self.step
        return 1

    def qpf(self, r):
        r.write(r.arg(0), struct.pack("<q", self.frequency))
        return 1 if self.frequency else 0

    def tick(self, r):
        self.ticks += 1
        return self.ticks - 1 & 0xFFFFFFFF


clock = Clock()
IMPORTS = {"QueryPerformanceCounter": clock.qpc, "QueryPerformanceFrequency": clock.qpf, "GetTickCount": clock.tick}


def timer(w, **k):
    """A CTimer, installed as the instance. Fields by their name, others as the constructor leaves them."""
    d = dict(frame=5, game=4, update=w.va(PC_TIME), base=0.0, last=0.0, secs=0.0, cur=0.0, nopause=0.0, noslow=0.0,
             ft=1 / 30, ftns=1 / 30, paused=0, cheat=0, slowmo=1.0, maxdt=0.1, catchup=0, acc=0.0, locked=0, virt=30,
             real=30, lockt=0, synced=0.0, realft=1 / 30, play=0.0)
    d.update(k)
    va = w.alloc(struct.pack("<QIIQ8d??6xdd?7xd?3xIIIQddd", w.va("??_7CTimer@@6B@"), d["frame"],
                             d["game"], d["update"], d["base"], d["last"], d["secs"], d["cur"], d["nopause"], d["noslow"],
                             d["ft"], d["ftns"], d["paused"], d["cheat"], d["slowmo"], d["maxdt"], d["catchup"], d["acc"],
                             d["locked"], d["virt"], d["real"], 0, d["lockt"], d["synced"], d["realft"], d["play"]))
    w.u64(w.va(TIMER), va)
    w.write(w.va(PERIOD), struct.pack("<d", 1 / FREQUENCY))
    return va


def frame(dt, now=100.0, step=0, start=1000, **k):
    """An Update `dt` seconds after the last one"""
    def setup(w):
        clock.set(start + round((now + dt) * FREQUENCY), step)
        w.write(w.va(VAR), struct.pack("<qqd", 0, start, 1 / FREQUENCY))
        f32 = struct.unpack("<f", struct.pack("<f", now))[0]
        return [timer(w, last=f32 - k.get("base", 0.0), **k)]
    return setup


FLAGS = [dict(paused=p, cheat=c) for p in (0, 1) for c in (0, 1)]
STEPS = [1 / 1000, 1 / 144, 1 / 60, 1 / 30, 0.0999, 0.1, 0.1001, 0.25, 3.0, 20.0]
UPDATE = [frame(dt, **f) for dt in STEPS for f in FLAGS]
UPDATE += [frame(dt, catchup=1, acc=a, locked=l, slowmo=s) for dt in STEPS for a in (0.0, 0.02, 0.5, 9.99, 10.0)
           for l in (0, 1) for s in (1.0, 0.3)]
UPDATE += [frame(dt, acc=0.5, locked=1, virt=60, real=60, base=2.5) for dt in STEPS]
# nothing on the clock since the last frame: it sleeps until there is; after hours the float clock has coarse steps
UPDATE += [frame(0.0, step=700), frame(0.0001, now=30000.0, step=900), frame(0.0005, now=8000.0, step=500)]
# frames of exactly n/60 s in float, which "lock" to the step: last is 0 and the clock's float is the step itself
UPDATE += [frame(struct.unpack("<f", struct.pack("<f", n * struct.unpack("<f", struct.pack("<f", 1 / 60))[0]))[0],
                 now=0.0, slowmo=s, maxdt=1.0) for n in range(1, 20) for s in (1.0, 0.5)]
# a clamp of a whole number of steps: the "locked" branch then drops the time over the clamp from m_realFrameTime too
UPDATE += [frame(2.0, slowmo=s, maxdt=n * struct.unpack("<f", struct.pack("<f", 1 / 60))[0]) for n in (1, 2, 6)
           for s in (1.0, 0.5)]
UPDATE += [frame(rng.choice((rng.uniform(1e-4, 0.12), rng.uniform(0, 2))), now=rng.uniform(0, 5e4), step=rng.randrange(1, 90),
                 slowmo=rng.choice((1.0, rng.random())), maxdt=rng.choice((0.1, 0.05)), catchup=rng.randrange(2),
                 acc=rng.choice((0.0, rng.uniform(0, 10))), cur=rng.uniform(0, 1e5), nopause=rng.uniform(0, 1e5),
                 noslow=rng.uniform(0, 1e5), synced=rng.uniform(0, 1e5), play=rng.uniform(0, 1e5),
                 base=rng.uniform(0, 10), locked=rng.randrange(2)) for _ in range(300)]


def this(**k):
    def setup(w):
        clock.set(5_000_000, 3)
        w.write(w.va(VAR), struct.pack("<qqd", 0, 1000, 1 / FREQUENCY))
        return [timer(w, **k)]
    return setup


def then(setup, *rest):
    return lambda w: setup(w) + list(rest)


def native(start, now, secs, ticks=0):
    def setup(w):
        clock.set(now, 1, ticks)
        w.write(w.va(VAR), struct.pack("<qqd", 7, start, secs))
        return []
    return setup


def init(frequency, counter, ticks):
    def setup(w):
        clock.set(counter, 977, ticks, frequency)
        w.write(w.va(VAR), struct.pack("<qqd", 1, 2, 0.25))
        return [timer(w, update=0, catchup=1, acc=3.0, base=4.0, last=2.0)]
    return setup


def elapsed(launch, now):
    def setup(w):
        clock.set(0, 0, now)
        w.u32(w.va("s_appLaunchTickCount"), launch)
        return [timer(w), w.alloc(4), w.alloc(4), w.alloc(4)]
    return setup


def life(lifetime, start, now, *rest):
    def setup(w):
        timer(w, nopause=now)
        return [w.alloc(struct.pack("<ff", lifetime, start)), *rest]
    return setup


def moment(start, now, *rest):
    def setup(w):
        timer(w, nopause=now)
        return [w.alloc(struct.pack("<f", start)), *rest]
    return setup


FT = [0.0, 1e-50, 1 / 60, 1 / 30, 0.1, 3.0, 1e-3]
LIFE = [(-1.0, 0.0, 50.0), (0.0, 5.0, 5.0), (3.0, 5.0, 8.0), (3.0, 5.0, 7.999), (3.0, 5.0, 8.001), (10.0, 0.0, 2.0)]
LIFE += [(rng.uniform(0, 50), t := rng.uniform(0, 4e4), t + rng.uniform(0, 80)) for _ in range(60)]
NATIVE = [(1000, 1000, 1e-6), (1000, 999, 1e-6), (1000, 1000 + 36000 * FREQUENCY, 1 / FREQUENCY), (0, 1, 0.0),
          (5, 2**40, 1e-7)]
TICKS = [(0, 0), (100, 99), (0, 3_599_999), (0, 3_600_000), (0, 59_999), (0, 60_000), (7, 0xFFFFFFFF), (0xFFFFFF00, 5000)]
TICKS += [(rng.getrandbits(32), rng.getrandbits(32)) for _ in range(60)]

CASES = [
    {"name": "?GetTimeValue@CHighPerfTimer@@SA_KXZ", "ret": "u64", "imports": IMPORTS,
     "inputs": [native(0, v, 0.0) for v in (0, 1, 2**33, 2**63 - 1)]},
    {"name": PC_TIME, "ret": "float", "imports": IMPORTS, "inputs": [native(*n) for n in NATIVE]},
    {"name": MM_TIME, "ret": "float", "imports": IMPORTS,
     "inputs": [native(s, 0, x, n & 0xFFFFFFFF) for s, n, x in NATIVE]},
    {"name": "?Init@CTimer@@QEAA_NXZ", "ret": "bool", "imports": IMPORTS,
     "inputs": [init(FREQUENCY, 10**9, 5), init(10_000_000, 2**45, 5), init(0, 7, 123456), init(0, 7, 0xFFFFFFF0)]},
    {"name": "?GetElapsedTime@CTimer@@QEBAIAEAH00@Z", "ret": "u32", "imports": IMPORTS,
     "inputs": [elapsed(*t) for t in TICKS]},
    {"name": "?CreateInstance@CTimer@@SAPEAV1@XZ", "ret": "ptr", "inputs": [[]]},
    {"name": "?Update@CTimer@@QEAAXXZ", "ret": "void", "imports": IMPORTS | {
        "fmodf": lambda r: ("f", __import__("math").fmod(r.f32(0), r.f32(1)))},
     "fakes": {SLEEP: lambda r: 0}, "observe": {SLEEP: 1}, "inputs": UPDATE},
    {"name": "?GetFrameRate@CTimer@@QEBAMXZ", "ret": "float", "inputs": [this(ft=x) for x in FT]},
    {"name": "?GetFrameGameTime@CTimer@@QEBAMXZ", "ret": "float", "inputs": [this(ft=x, **f) for x in FT for f in FLAGS]},
    {"name": "?LockFrameRate@CTimer@@QEAAXKK@Z", "ret": "void", "inputs": [then(this(), 60, 25), then(this(locked=1), 0, 1)]},
    {"name": "?UnlockFrameRate@CTimer@@QEAAXXZ", "ret": "void", "imports": IMPORTS,
     "inputs": [this(locked=l, acc=2.0, base=b, last=9.0) for l in (0, 1) for b in (0.0, 0.5)]},
    {"name": "?SetSyncedGameTime@CTimer@@QEAAXM@Z", "ret": "void", "imports": IMPORTS,
     "inputs": [then(this(catchup=1, acc=1.0, last=4.0, cur=6.0, nopause=3.0, play=8.0), ("f", x))
                for x in (0.0, 0.1, 7200.5)]},
    {"name": "?ResetCatchupAccumulation@CTimer@@QEAAXXZ", "ret": "void", "inputs": [this(catchup=1, acc=2.0)]},
    {"name": "?EnableCatchupAccumulation@CTimer@@QEAAX_N@Z", "ret": "void",
     "inputs": [then(this(catchup=c, acc=2.0), e) for c in (0, 1) for e in (0, 1)]},
    {"name": "?GetRelativeTime@CTimeAbsolute@@QEBAMXZ", "ret": "float", "inputs": [moment(s, n) for _, s, n in LIFE]},
    {"name": "?SetRelativeTime@CTimeAbsolute@@QEAAXM@Z", "ret": "void",
     "inputs": [moment(s, n, ("f", x)) for x, s, n in LIFE]},
    {"name": "??0CLifeTimer@@QEAA@M@Z", "ret": "ptr", "inputs": [life(9.0, s, n, ("f", x)) for x, s, n in LIFE]},
    {"name": "?SetLifeTime@CLifeTimer@@QEAAXM@Z", "ret": "void", "inputs": [life(9.0, s, n, ("f", x)) for x, s, n in LIFE]},
    {"name": "?SetMinimumLifeTime@CLifeTimer@@QEAAXM@Z", "ret": "void",
     "inputs": [life(*v, ("f", x)) for v in LIFE for x in (0.0, 1.0, 25.0)]},
    {"name": "?GetLifeTime@CLifeTimer@@QEBAMXZ", "ret": "float", "inputs": [life(*v) for v in LIFE]},
    {"name": "?GetTickCount@CLifeTimer@@QEBAMXZ", "ret": "float", "inputs": [life(*v) for v in LIFE]},
    {"name": "?SetCurrentTime@CLifeTimer@@QEAAXM@Z", "ret": "void", "inputs": [life(*v, ("f", 1.75)) for v in LIFE]},
    {"name": "?Reset@CLifeTimer@@QEAAXXZ", "ret": "void", "inputs": [life(*v) for v in LIFE]},
    {"name": "?Expire@CLifeTimer@@QEAAXXZ", "ret": "void", "inputs": [life(*v) for v in LIFE]},
    {"name": "?HasExpired@CLifeTimer@@QEBA_NXZ", "ret": "bool", "inputs": [life(*v) for v in LIFE]},
]
DATA = [{"name": "kMaxCatchupAccumulator", "size": 8}, {"name": "?UNLIMITED_LIFETIME@CLifeTimer@@2MB", "size": 4}]
