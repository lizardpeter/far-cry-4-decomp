# Videos, on the way to doing without bink2w64.dll

`bink2w64.dll` (RAD's Bink 2, May 2014) plays all videos. `enhanced/video/` is to replace it. So far (P0150) it plays the files of
the older format, Bink 1, with their sound; the original library plays those of Bink 2.

| Format | Files found in the prototype's data | Played by |
|---|---|---|
| `BIKi`, Bink 1 | 2: 1280 x 720 with sound, 1920 x 1080 silent | ours |
| `KB2g`, Bink 2 | 3: 1920 x 1080, one or six sound tracks | the original; our sound decoder reads their tracks right |

`FC64.dll` imports the library by name, so a file called `bink2w64.dll` has to be there for the game to start, even when ours
plays everything. That will be the last step.

## Parts

| | |
|---|---|
| `bink1_video` | pictures, from the reconstruction of Black Ops 2's library (black-ops-2-decomp); of any size, and it survives damaged files |
| `bink_audio` | sound of both formats, the kind that uses a cosine transform. The older kind isn't in this game and is refused |
| `bink_file` | the file's head and index |
| `player` | a thread that reads 1.5 s ahead, decodes the next picture before it is wanted, and supplies the sound; WASAPI ([audio.md](audio.md)) |
| `bink_api` | 15 of the 19 functions that the game imports, put into its import table; `BinkSetSoundSystem`, `SetIO`, `SetMemory` and `OpenDirectSound` only matter to the original |

The first three know nothing of Windows and are meant to be shared with the other games.

## What is different

- The game's thread copies a finished picture instead of decoding it: at most 1.3 ms for a call in the test, on two cores.
- Sound goes through WASAPI at the device's rate, resampled by us if it isn't 48 kHz, and follows a change of the default device.
- The picture's clock goes by what is heard, and by the computer's when there is no sound. The first picture stays until the sound has begun.
- After a jump into a file with sound, the sound begins at its own place in the track. The game doesn't do this.

## Tested

- Against the original library, both on one file (`tests/enhanced/native/video_test.cpp`, Wine): all 655 pictures of the two
  Bink 1 files are the same; sound of all eight tracks is at most 1 of 32768 off, which is rounding.
- Through the game's import table, with the game's DLL loaded but not started: opened by name, from memory and inside one of the engine's
  files; pace, pause, jumps, loop, and 800 videos opened and closed. The same program with `play`.
- What came out of a virtual speaker is the track sample for sample: correlation 1.0000, the same loudness, no gap.
- `tests/video/run.py`, in CI: made-up files with every kind of block, transparency and odd sizes, whose pictures the original
  makes the same; 240 damaged copies and damaged sound under the address and undefined behaviour sanitizers.
- **Not tested**: in the running game, and the player on Windows itself.
