# Engine Simulator runtime patches

Upstream repository: `https://github.com/ange-yaghi/engine-sim`

Pinned commit: `85f7c3b959a908ed5232ede4f1a4ac7eafe6b630`

This repository stores a compact `engine-sim-runtime` vendor copy rather than the upstream GUI,
Git history and Delta Studio dependency. Local changes are deliberately small and limited to the
headless generator:

- make synthesizer output sample rate and buffer sizes configurable;
- allow deterministic offline stepping without the realtime latency compensator;
- signal block completion only after PCM samples have actually been rendered;
- remove the unused Delta Studio include from the synthesizer;
- start the offline audio buffer empty instead of pre-filling it with silence;
- remove a stale assertion and an eight-cylinder scratch array which overflowed on V10/V12 presets.
- complete headless cleanup for the synthesizer and dynamometer buffers;
- replace Piranha's Boost.Filesystem-only path wrapper with C++17 `std::filesystem` so the
  headless tool has no system-wide Boost dependency.

The GUI application is not compiled or shipped. See the upstream repository for the complete
interactive Engine Simulator application.
