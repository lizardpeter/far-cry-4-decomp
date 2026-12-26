# Enhanced SIMD

Enhanced requires AVX2. On process attach, the loader validates the game image and checks CPUID and XCR0 once before installing any redirects. The loader itself uses baseline x64. The shipping DLL selects wide kernels at compile time. It has no writable CPU flag, per-call CPU checks or mixer dispatch pointer. Size, stride and special floating-point values can still change which algorithm is fastest or correct.

| Area | Changes | Scope |
| --- | --- | --- |
| P0153 | Merge unsigned depth values eight at a time and reduce each tile in registers during the final pass. | CPU occlusion jobs, including the single-buffer case where only tile ranges are needed. |
| P0154 | Compute physics bounds over eight packed xyz vertices or four xyzw vertices per step. The ordered loop handles short inputs, nonstandard strides, NaNs and negative zero. | Havok vector arrays of at least 64 points and packed xyz arrays of at least 128 points use AVX2. |
| P0155 | Project the three axes together and test all three coordinates of a sphere against a box. | The two box transforms have different addition orders. The sphere bounds test includes contact, while the exact overlap test excludes tangency. |
| P0151 | Two rows per matrix product on AVX2. Packed point, direction, inverse and quaternion conversions on x64. | Calls to the ten out-of-line matrix functions. Inlined copies inside the game are unchanged. |
| P0152 | Four-lane quaternion and translation arithmetic. | Rigid transform composition and inverse. |
| P0070, P0071 | Vector slot calculation for the Vulkan pipeline table. Full key comparison still resolves collisions. Packed texture uploads use one copy per volume or slice. Padded rows of 32, 64, 96 and 128 bytes use fixed-width copies on AVX2. | Vulkan only. Persistent hashes and file format are unchanged. |
| P0150 | Precompute the index permutation and stage rotations per track. Process four complex butterflies together from the third stage onward. | Bink 1 and 2 audio at all three transform sizes. |
| P0150 | Eight inverse transforms in parallel on AVX2. Packed pixel duplication and residual addition. | Bink 1 video. |
| P0131 | Four frames per AVX2 stereo mix. | Six-channel sound played on stereo devices. |
| P0020 | One call per keyboard snapshot, with one acquire load per key. | The scalar loop was more consistent than constructing SIMD registers from atomic loads. |

## Checking a change

Run `python3 tests/simd/run.py --bench` on Linux x64 with g++. It compares the enhanced transforms with the stock headers, checks occlusion tiles, Havok bounds, padded and tightly packed uploads, checks input counter wraparound and tests the in-memory table and video blocks. The correctness build uses ASan and UBSan. The separate timing build reports median thread CPU time over seven runs with alternating measurement order. The comparison executable alone can switch between reference and optimized kernels. The slot test times just the indexing calculation. The upload test is a CPU copy to normal memory. Neither includes driver or GPU work.

Run `python3 tests/video/run.py` for decoded picture checksums and damaged streams, and `python3 tests/audio/run.py` for stereo mix and voice tests. The enhanced DLL suite includes `tests/enhanced/test_simd_transforms.py` and `tests/enhanced/test_spatial_simd.py` for comparison against the original PC prototype. The full suite runs the native SIMD checks and builds a separate `enhanced-emulator` DLL for Unicorn, which cannot execute the YMM instructions. The test checks both DLLs expose the same redirects. The emulator DLL refuses installation. Windows and Vulkan tests use the production artifact.

For an in-game comparison, use the patch switches P0151 and P0152 independently and repeat the same scene. Measure CPU frame time and frame-time percentiles. Kernel timings alone do not establish a change to FPS.
