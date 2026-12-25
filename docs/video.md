# Videos without RAD's bink2w64.dll

In the original, `bink2w64.dll` (RAD's Bink 2, May 2014) plays all videos. In the enhanced build `enhanced/video/` does (P0150),
picture and sound.

| Format | Files found in the prototype's data | Played by |
|---|---|---|
| `BIKi`, Bink 1 | 2: 1280 x 720 with sound, 1920 x 1080 silent | ours |
| `KB2g`, Bink 2 | 3: 1920 x 1080, one or six sound tracks | ours |

`FC64.dll` imports the library by name, so a file called `bink2w64.dll` has to be there for the game to start.
`tools/build_enhanced.py` makes one: 2.5 KB, the same 19 names, each returning 0, nothing of RAD's. Put it over the original.
With RAD's file still there ours plays all the same, and what ours refuses goes to it: Bink 2 with transparency and other
revisions of the formats, none of which was found in this game. With the stand-in such a video doesn't open, and neither does any
when P0150 is switched off.

## Parts

| | |
|---|---|
| `bink1_video` | pictures, from the reconstruction of Black Ops 2's library (black-ops-2-decomp); of any size, and it survives damaged files |
| `bink2_video` | pictures of `KB2g`, reconstructed from this game's library (`analysis/bink2w64`); vectors of 16 values, for any x64 processor |
| `bink_audio` | sound of both formats, the kind that uses a cosine transform. The older kind isn't in this game and is refused |
| `bink_file` | the file's head and index |
| `player` | a thread that reads 1.5 s ahead, decodes the next picture before it is wanted, and supplies the sound; WASAPI ([audio.md](audio.md)) |
| `bink_api` | 15 of the 19 functions that the game imports, put into its import table; `BinkSetSoundSystem`, `SetIO`, `SetMemory` and `OpenDirectSound` only matter to the original |

The first four know nothing of Windows and are meant to be shared with the other games.

## What is different

- The game's thread copies a finished picture instead of decoding it: at most 2 ms for a call in the test, on two cores.
- Sound goes through WASAPI at the device's rate, resampled by us if it isn't 48 kHz, and follows a change of the default device.
- The picture's clock goes by what is heard, set once for each block of sound, and by the computer's when there is no sound. The first picture stays until the sound has begun.
- After a jump into a file with sound, the sound begins at its own place in the track. The game doesn't do this.

## Tested

- Against the original library, both on one file (`tests/enhanced/native/video_test.cpp`, Wine): all 655 pictures of the two
  Bink 1 files and all 11,676 of the three Bink 2 files are the same, bit for bit; sound of all eight tracks is at most 1 of 32768 off, which is rounding.
- Through the game's import table, with the game's DLL loaded but not started: opened by name, from memory and inside one of the engine's
  files; pace, pause, jumps, loop, and 800 videos opened and closed. The same program with `play`.
- What came out of a virtual speaker is the track sample for sample: correlation 1.0000, the same loudness, no gap.
- `tests/video/run.py`, in CI: made-up files with every kind of block, transparency and odd sizes, whose pictures the original
  makes the same; 240 damaged copies and damaged sound under the address and undefined behaviour sanitizers.
- Random packets for the Bink 2 decoder under the same sanitizers. Nobody has made a `KB2g` encoder for tests, so CI, which
  doesn't have the game's videos, only sees that its pictures of these don't change.
- With the stand-in: the same playing test, and the game starts as far as its Uplay check. CI does both on Windows, with a
  made-up video and no speaker.
- Slower than the original's: a 1920 x 1080 picture of Bink 2 takes 3 to 6 ms on one core, about twice as long. It is made ahead
  on its own thread, and 33 ms are there for it.
- **Not tested**: in the running game, and with a speaker on Windows itself.
