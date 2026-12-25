# Hardware detection, without systemdetection64.dll

`systemdetection64.dll` (Ubisoft, 2013, 478 KB) describes the computer to the game. The enhanced build answers from Windows
instead (P0140, `enhanced/hardware/`), and the file is no longer needed. The game loaded it by name while it ran, so nothing
in its import table has to change.

## What the game asks

`CSystemDetectionHelper` is the only way to it, and these are all its callers in `FC64.dll`:

| Caller | Asks for | For |
|---|---|---|
| `InitDuniaEngine` 1819A8730 | cores | `CThread::HwNbCore` |
| `CRenderCaps::DetectAvailableResolutions` 18018B1F0 | the first adapter's first output's display modes | the list of resolutions; without any the game ends |
| `UpdateOptimalRenderConfig` 1819A68E0, `CGamerProfileNativeEventListener::OnGamerProfileEvent` 1819AB1E0 | cores, and a score for the card | the first graphics settings |
| `CTrackingEventPCSpecs::GetTagAttributesString` | processor, memory, network, Windows, card, desktop | a report to Ubisoft's servers |
| `FCB_Benchmark_*` exports | cores | the benchmark |

The interface is in `include/external/gear/systemdetection.h`. The DLL's second export, a benchmark (`GetScoreInstance`), is
fetched and never used.

## What is different now

- **The card's score.** The original takes the first number in the card's name for its model: 4000 to 4999 is a GeForce 4
  (2002), 5000 to 5999 a GeForce FX. A GeForce RTX 4060 to 4090 or 5060 to 5090 therefore had the lowest score, and the game
  started with its lowest quality (B0250). The score now goes by the card's own memory:

  | Own memory | Score |
  |---|---|
  | under 450 MB, as processors' graphics have | 1 |
  | from 450 MB | 2 |
  | from 900 MB | 3 |
  | from 1.8 GB | 4 |
  | from 2.9 GB | 5 |

  It only picks the settings of a new profile. The steps are our choice.
- **Cores.** From `GetLogicalProcessorInformationEx`, any number of them. The original counts an Intel processor's threads
  with a 32-bit mask: 31 of 32 to 63, and no end with 64 (B0251, read in the code).
- **Display modes.** If the first adapter has no monitor, those of the first that has one; if there is no list, the desktop's
  size; a rate of 0 or 1, which stands for "unspecified", is 60 Hz. In these cases the game used to end with "Could not find
  suitable display settings!" (B0252).
- **Memory of the card** in 64 bits from DXGI. The original asked WMI, which stops at 4 GB.
- **Time.** No DxDiag and no WMI (B0253): 2.0 s instead of 7.9 s in the test below, on Wine without a GPU.
- Not given: the card's family and model, the logical disks, the DirectX letter. Nothing in the game reads them now.

## Tested

- `tests/enhanced/test_hardware.py`: 16 computers of 1 to 128 threads, cards, monitors on another adapter or none.
- `tests/enhanced/native/hardware_test.cpp`: on a real Windows in CI. In the game's `bin` it also compares with the original
  DLL, and asks through `FC64.dll`'s own exports. On Wine all values that can be compared are the same, and with the file
  removed the game's functions answer right.
- Not tried: the whole game's start without the file, and a real GPU.
