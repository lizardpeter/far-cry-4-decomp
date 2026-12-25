# far-cry-4-decomp

Decompilation of Far Cry 4 (2014, Ubisoft; Dunia 2 engine). The final target is the latest Uplay PC release; the
Xbox 360 builds of October 2014 (full PDBs) and the PC prototype of September 2014 (linker MAP) are the references.

- [AGENTS.md](AGENTS.md): rules, layout, addresses, status ladder
- [STATUS.md](STATUS.md): progress (generated)
- [docs/builds.md](docs/builds.md): the builds and what each one gives
- [docs/symbols.md](docs/symbols.md): what is extracted from the PDBs and the MAP, and how
- [docs/matching.md](docs/matching.md): how functions are identified across builds
- [docs/editor.md](docs/editor.md): running the map editor on the shipped data
- [docs/boot.md](docs/boot.md): booting the game, and the order of targets
- [docs/archives.md](docs/archives.md): the archive format
- [docs/verification.md](docs/verification.md): how a reconstructed function is tested
- [docs/ghidra.md](docs/ghidra.md): the analysis pipeline
- [docs/module-work.md](docs/module-work.md): how to reconstruct and test a module
- [docs/enhanced-build.md](docs/enhanced-build.md), [docs/roadmap.md](docs/roadmap.md): the enhanced build and what goes in it
- What the enhanced build changes: [sensitivity](docs/sensitivity.md), [field of view](docs/fov.md),
  [frame rate](docs/frame-rate.md), [weapons](docs/weapons.md), [presentation](docs/presentation.md), [late latch](docs/late-latch.md), [Vulkan](docs/vulkan.md),
  [hardware detection](docs/hardware.md), [videos](docs/video.md),
  [online play on an own server](docs/online.md)
- How the engine works: [frame loop](docs/frame-loop.md), [input](docs/input.md), [camera](docs/camera.md),
  [threads](docs/threads.md), [D3D11 device](docs/device3d.md), [shaders](docs/shaders.md),
  [objects and data](docs/nomad-objects.md), [entities](docs/entities.md), [serialization](docs/serialization.md),
  [libraries](docs/external-libraries.md)

No game files are in this repository.
