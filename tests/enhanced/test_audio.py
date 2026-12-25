"""P0130, P0131: the voice engine's four objects and the game's sound device, over a Windows without a sound device. What
they do with a real one: tests/enhanced/native/sound_test.cpp; the codec and its network: tests/audio."""
import math
import struct

from session import Session

FACTORY = "@VoiceEngineFactory@echo@storm@@MEAAPEAV"
NAME = "AEAV?$GearBasicString@D@G4@@@Z"
ENCODER = "?AllocateAudioEncoder" + FACTORY + "IAudioEncode@23@AEBV?$GearBasicString@D@G4@@@Z"
DECODER = "?AllocateAudioDecoder" + FACTORY + "IAudioDecode@23@AEBV?$GearBasicString@D@G4@@@Z"
CAPTURE = "?AllocateAudioCapture" + FACTORY + "AudioCapture@23@AEBVChatterRefId@23@E" + NAME
PLAYBACK = "?AllocateAudioPlayback" + FACTORY + "AudioPlayback@23@AEBVChatterRefId@23@E" + NAME
DEVICE = "@XAudio2Device@Private@Dare@@"
CREATE, DESTROY = "?Create" + DEVICE + "UEAA?AW4ResultCode@@W4OutputDeviceType@23@@Z", "?Destroy" + DEVICE + "UEAA?AW4ResultCode@@XZ"
READY, PUSH = "?IsReadyToReceiveFrame" + DEVICE + "UEBAJXZ", "?PushSamplesFrame" + DEVICE + "UEAA?AW4ResultCode@@AEBVPCMFloatBuffer@DSPLib@@@Z"
SILENCE = "?PushSilenceFrame" + DEVICE + "UEAA?AW4ResultCode@@XZ"
ENGINE = "?instance@?$CDynamicSingleton@VEngine@Private@Dare@@@@0PEAVEngine@Private@Dare@@EA"
FRAME, PIECE = 960, 20

threads = []


def allocate(r):
    return r.alloc(r.arg(0) & 0xFFFFFFFF)


def math_function(f):
    def fake(r):
        try:
            return "d", float(f(r.f64(0)))
        except ValueError:  # as in C
            return "d", -math.inf if f in (math.log, math.log10) and r.f64(0) == 0 else math.nan
    return fake


def note(name, value=1):
    def fake(r):
        r.m.calls.append((name,))
        return value
    return fake


def thread(r):
    threads.append((r.arg(2), r.arg(3)))
    return 0x77


WINDOWS = {"CreateThread": thread, "CreateEventA": lambda r: 0x55, "SetEvent": note("stop"), "WaitForSingleObject": lambda r: 0,
           "CloseHandle": lambda r: 1, "AcquireSRWLockExclusive": lambda r: 0, "ReleaseSRWLockExclusive": lambda r: 0,
           "MultiByteToWideChar": lambda r: 0, "malloc": allocate, "free": lambda r: 0,
           **{f: math_function(getattr(math, f)) for f in ("sin", "cos", "sqrt", "exp", "log", "log10", "floor", "acos")}}
FAKES = {"?EalMemAlloc@@YAPEAXKKKH@Z": allocate, "?DoFree@CMemMngPrivate@@YAXPEAX@Z": lambda r: 0}


class Object:
    """Calls the virtual functions of an object as the engine does."""

    def __init__(self, s, at):
        self.s, self.at = s, at

    def __getitem__(self, slot):
        def call(*args, ret="u32"):
            self.s.m.calls = []
            return self.s.m.call(self.s.m.u64(self.s.m.u64(self.at) + slot), [self.at, *args], ret)
        return call

    def result(self, slot, *args):
        out = self.s.w.alloc(bytes(8))
        self[slot](out, *args)
        return struct.unpack("<i", self.s.m.read(out, 4))[0]


def make(s, name, *args):
    at = s.run(name, args, "u64")
    assert at, f"{name}: nothing was made"
    return Object(s, at)


def tone(n):
    return [int(8000 * math.sin(2 * math.pi * 440 * i / 48000)) for i in range(n)]


def text(w, value):
    return w.alloc(struct.pack("<QI", w.alloc(struct.pack("<QQQ", 1, len(value), 64) + value + bytes(8)) if value else 0, 0x40100001) + bytes(4))


def codec(call):
    with Session(call) as s:
        encoder, decoder = make(s, ENCODER, 0, text(s.w, b"")), make(s, DECODER, 0, text(s.w, b""))
        assert encoder.result(0x08, 0, 0) == 1 and decoder.result(0x08, 0, 0) == 1
        samples, data, out = (s.w.alloc(bytes(0xC80)) for _ in range(3))
        assert encoder[0x30](ret="bool") and not encoder[0x28](ret="bool") and encoder[0x20](data, 160) == 0
        number, heard = 0, []
        for k in range(12):
            s.w.write(samples, struct.pack(f"<{FRAME}h", *tone(12 * FRAME)[k * FRAME:(k + 1) * FRAME]))
            encoder[0x18](samples, FRAME)
            assert encoder[0x28](ret="bool") and not encoder[0x30](ret="bool") and encoder[0x38]() == PIECE
            pieces = 0
            while encoder[0x20](data + 1, PIECE):  # as GetPackets (1821589A0) and ReceivePacket (182158870)
                number = number + 1 & 255
                s.w.write(data, bytes([number]))
                decoder[0x18](data, PIECE + 1)
                pieces += 1
            assert pieces == 8, f"{pieces} pieces a frame; the network takes at most 10"
            if decoder[0x20](out, 1600) == FRAME:
                heard += struct.unpack(f"<{FRAME}h", s.m.read(out, 2 * FRAME))
        assert decoder[0x20](out, 100) == 0, "no room for a frame"
        assert len(heard) >= 10 * FRAME
        middle = heard[4 * FRAME:8 * FRAME]
        loud = math.sqrt(sum(v * v for v in middle) / len(middle))
        assert abs(loud - 8000 / math.sqrt(2)) < 300, f"loudness {loud:.0f}"
        assert encoder.result(0x10) == 1 and decoder.result(0x10) == 1


def device_objects(call):
    """Microphone and speaker: they register with the engine, start their streams only when they are needed, and leave."""
    with Session(call) as s:
        threads.clear()
        # an AudioCommon at +58 of the factory whose functions note what they are called with
        common = "?RegisterCaptureDevice@AudioCommon@echo@storm@@UEAA_NHPEAVAudioCapture@23@@Z"
        table = s.w.alloc(struct.pack("<Q", s.w.va(common)) * 12)
        factory = s.w.alloc(bytes(0x58) + struct.pack("<Q", table))
        microphone = make(s, CAPTURE, factory, 0, 3, text(s.w, b"Default"))
        assert microphone.result(0x08, 0) == 1 and s.m.calls == [("register", 3, microphone.at)]
        assert not threads, "the microphone isn't open before somebody is there to talk to"
        assert microphone.result(0x10) == 1 and len(threads) == 1
        assert microphone.result(0x10) == 1 and len(threads) == 1, "only once"
        assert microphone[0x40](7, ret="bool") and microphone[0x30](ret="bool") and not microphone[0x50](ret="bool")
        assert microphone[0x38](s.w.alloc(bytes(0xC80)), 1600) == 0
        assert microphone.result(0x20) == 1 and ("stop",) in s.m.calls
        assert microphone.result(0x28) == 1
        speaker = make(s, PLAYBACK, factory, 0, 3, text(s.w, b""))
        assert speaker.result(0x10, 0) == 1 and s.m.calls == [("register", 3, speaker.at)]
        assert s.m.u64(speaker.at + 0x18) == speaker.at + 0x18, "the engine's tree is empty and refers to itself"
        voice = s.w.alloc(struct.pack("<Q", s.w.alloc(struct.pack("<Q", s.w.va("?GetSamples@RemoteAudioDevice@echo@storm@@UEAAIPEAXI@Z")) * 4)))
        talker = speaker[0x40](voice, ret="u64")
        assert len(threads) == 2 and s.f32(talker + 8) == 1 and s.m.u64(talker + 0x10) == voice, "PlayableDetails: gain, device"
        assert speaker.result(0x20) == 1
        speaker[0x48](talker)
        assert ("stop",) in s.m.calls, "nobody to hear: the speaker is closed"
        assert speaker.result(0x30) == 1


REGISTER = {"?RegisterCaptureDevice@AudioCommon@echo@storm@@UEAA_NHPEAVAudioCapture@23@@Z":
            lambda r: r.m.calls.append(("register", r.arg(1) & 0xFF, r.arg(2))) or 1,
            "?GetSamples@RemoteAudioDevice@echo@storm@@UEAAIPEAXI@Z": lambda r: 0}


def sound_device(call):
    with Session(call) as s:
        threads.clear()
        engine = s.w.alloc(bytes(0xEA000))
        s.w.u64(s.w.va(ENGINE), engine)
        device = s.w.alloc(bytes(0x50))
        assert s.run(CREATE, [device, 2], "u32") == 0x8000E001, "another kind of device isn't this one's"
        assert s.run(READY, [device], "u32") == 0, "nothing before it was made"
        assert s.run(CREATE, [device, 1], "u32") == 0 and len(threads) == 1
        for event in (2, 4):
            sinks = engine + 0xE9D60 + 0x70 * event
            assert s.m.u64(sinks) == device + 0x18 and s.m.read(sinks + 0x10, 1) == b"\1" and s.m.u64(sinks + 0x68) == 1
        planes = s.w.alloc(b"".join(struct.pack("<480f", *([32768.0 * (c + 1) / 8] * 480)) for c in range(6)))
        buffer = s.w.alloc(struct.pack("<Q", planes))
        for ready in (1, 1, 0):
            assert s.run(READY, [device], "u32") == ready, "two blocks may wait"
            if ready:
                assert s.run(PUSH, [device, buffer], "u32") == 0
        # what the stream's thread asks for: the stream is the object's first member after its virtual functions
        stream = threads[0][1]
        user = Object(s, s.m.u64(stream + 8))
        out = s.w.alloc(bytes(4 * 6 * 480))
        user[0](out, 480, 2)
        assert s.m.calls == [("played",)], "the sound library is woken"
        left, right = s.f32(out, 2)
        v = [(c + 1) / 8 for c in range(6)]
        assert abs(left - (0.99803 * v[0] + 0.70541 * v[2] + 0.30804 * v[3] + 0.85327 * v[4] + 0.52367 * v[5])) < 1e-4
        assert abs(right - (0.99803 * v[1] + 0.70541 * v[2] + 0.30804 * v[3] + 0.52367 * v[4] + 0.85327 * v[5])) < 1e-4
        assert s.run(READY, [device], "u32") == 1
        user[0](out, 480, 6)
        assert s.f32(out, 6) == tuple(v), "six channels go through as they are"
        user[0](out, 480, 6)
        assert not any(s.m.read(out, 4 * 6 * 480)) and s.m.calls == [("played",)], "nothing there: silence, and awake all the same"
        assert s.run(SILENCE, [device], "u32") == 0
        user[0](out, 480, 2)
        assert not any(s.m.read(out, 4 * 2 * 480))
        assert s.run(DESTROY, [device], "u32") == 0 and s.m.calls[0] == ("stop",)
        assert all(s.m.u64(engine + 0xE9D60 + 0x70 * event + 0x68) == 0 for event in (2, 4)) and s.run(READY, [device], "u32") == 0


VOICE = {"ret": "u64", "fakes": {**FAKES, **REGISTER}, "imports": WINDOWS}
SOUND = {"ret": "u32", "fakes": {"?SetDone@Event@SndGear@@QEAAXXZ": note("played"), "?Reset@Event@SndGear@@QEAAXXZ": lambda r: 0},
         "imports": WINDOWS}
CASES = [{"name": n, "check": codec, **VOICE} for n in (ENCODER, DECODER)] \
    + [{"name": n, "check": device_objects, **VOICE} for n in (CAPTURE, PLAYBACK)] \
    + [{"name": n, "check": sound_device, **SOUND} for n in (CREATE, DESTROY, READY, PUSH, SILENCE)]
