# Sound and voice chat in the enhanced build

`enhanced/audio/`, patches P0130 (voice chat) and P0131 (the game's sound). Each statement says how it is known: **code**
(read in the original), **played** (in the real game, two copies under Wine with virtual sound devices), **unknown**.

| | Original | Enhanced |
|---|---|---|
| Voice codec | Speex 1.2 beta, 8 kHz, quality 3: 8 kbit/s (code) | Opus 1.6.1, 48 kHz, 64 kbit/s |
| Microphone | DirectShow, 8 kHz (code) | WASAPI, 48 kHz |
| Voice playback | XAudio2 2.7, 8 kHz (code) | WASAPI, 48 kHz |
| The game's sound | XAudio2 2.7, 48 kHz, 5.1 (code) | WASAPI, the same samples |
| Another default device, or one unplugged | silent until the next start (code: nothing opens it again) | goes on with the new one |
| Needs the DirectX package of 2010 | yes | no, except for the sound of Bink 2 videos, which the original library plays by itself ([video.md](video.md)) |

Neither changes a volume or a setting of Windows (code: `waveOut`, the mixer and `IAudioEndpointVolume` aren't used). The
game's microphone and voice volume are factors on the samples. Nothing is opened in Windows' "communications" role, which
would make Windows turn other programs down.

## WASAPI

`stream.cpp`: one thread for each stream, shared mode, woken by the device, Windows converts rate and format. The speaker has
two periods (20 ms) waiting in the device. The library's own blocks wait on top: two of 10 ms, where the original had three and
XAudio2's. Once a second the stream looks whether the default device is still the same. Without any device the speaker's calls
go on at the same pace, because the game's sound thread sleeps until a block is played.

A device with fewer than four channels gets our mix of the six. XAudio2 passes the front at 0.2945 there, and the original
multiplies all by 3.38844 (10.6 dB) for such devices, which makes 0.998 (code; XAudio2's numbers are published with FAudio). We
use the product. Under Wine the original is 6.4 dB louder, because Wine leaves this mix to the system's sound server; that it is
as loud on Windows is **not tested**.

## Voice

Storm's voice engine makes a coder, a decoder, a microphone and a speaker through `VoiceEngineFactory` and uses their virtual
functions only, on a thread that turns every 20 ms (182175D20). P0130 replaces the four functions of the factory.

**On the network** nothing changes: pieces of 20 bytes, each with a running number of 8 bits and the speaker's number, at most
10 in 20 ms (`LocalAudioDevice::GetPackets` 1821589A0, `VoicePeerMessage::SetVoiceData` 1821F67C0). An Opus frame of 20 ms at
64 kbit/s is 160 bytes, 8 pieces, so the number says which part of which frame a piece is. All players need this version: a
player with Speex and one with Opus don't understand each other.

**Opus** runs in its low-delay mode: at this rate it is far closer to the voice than the mode for speech (22 dB against
3.5 dB over the error in `tests/audio`) and 4 ms faster.

**When it is sent** (`voice_gate.cpp`): when the sound is 9 dB over the room's, and 0.4 s longer, from the frame before on. The
original compared with the mean of the last 40 frames and stopped after 0.2 s (182172C30).

**The buffer against jitter** (`voice_codec.cpp`) starts at 20 ms and learns. Storm sends when its turn comes, on a slow machine 13
times a second, so that frames come in lumps. When a voice runs dry it waits a frame longer the next time, up to 160 ms; it gets
shorter when for 2 s more was waiting than was needed. Lost frames are made up by Opus.

**Who hears whom** is the game's: only players of one team (`CFCXGRStatePvP::CanVoiceChat` 181363EC0), and one talks while the action
`voice_enable` is held (`CGameVoiceChatController::Execute` 180946F90). The permission is worked out at certain events only: in the
lobby once (B0249), in a match at the start of a round and at each spawn.

**Played**: both directions between two games in two homes, both on one team and with open microphones, which the test set in
their memory. What came out of one player's speaker was the other's voice, sample for sample (correlation 1.00 in nearly
every 0.2 s), up to 12 kHz.

**Not tested**: the talk key, more than two voices, real microphones and headsets, Windows itself.

## Tests

- `tests/audio/run.py`: codec, buffer and pieces on Linux, with loss, jitter, lumps, pauses, a fast clock and nonsense.
- `tests/enhanced/test_audio.py`: the objects as the engine uses them, and the sound device, in the emulator.
- `tests/enhanced/native/sound_test.cpp`: the streams on Windows or Wine; with `loop`, a tone from the speaker back to the microphone.
