# Engine Sim Unity Audio

[![Build and probe](https://github.com/Vangardo/engine-sim-unity-audio/actions/workflows/build-and-probe.yml/badge.svg)](https://github.com/Vangardo/engine-sim-unity-audio/actions/workflows/build-and-probe.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)

Turn an [Engine Simulator](https://github.com/ange-yaghi/engine-sim) preset into a small, game-ready bank of seamless engine loops. The generator runs offline, captures a configurable RPM/load grid, finds clean four-stroke loop boundaries, and writes WAV files plus JSON metadata that a Unity project can import directly.

It exists to remove the repetitive part of engine audio work. Instead of recording a simulator window and cutting every RPM by hand, define the engine once and regenerate the whole bank whenever its sound or RPM range changes.

> This is an offline content-build tool. It does not run Engine Simulator inside Unity and has no runtime CPU cost.

## Project status

**v0.1.0** is the first public release. It is ready for Windows-based content pipelines and includes five working example presets. The generator is intentionally focused on offline WAV-bank production; runtime playback and blending remain the responsibility of the host game or audio middleware.

## Credit and authorship

This tool is built on the open-source [Engine Simulator](https://github.com/ange-yaghi/engine-sim) by **AngeTheGreat (Ange Yaghi)**. The Engine Simulator runtime in `ThirdParty/engine-sim-runtime` is his work and is kept under its original MIT license with his copyright intact.

The offline audio-bank generator, seamless-loop processing, manifest-driven automation, Unity-oriented export workflow, documentation, and repository scaffolding are original work by **Vangardo**. This repository does not claim that Vangardo created Engine Simulator. It builds on Engine Simulator to solve the separate problem of producing game-ready audio banks automatically.

See [NOTICE.md](NOTICE.md) for the exact attribution and file boundaries.

## What it produces

For every engine in `engine-banks.json`, the generator creates:

- `start.wav`: starter, ignition catch, and a stable idle tail
- `shutdown.wav`: ignition-off rundown
- `rpm_####/load_###.wav`: seamless 48 kHz mono PCM16 loops for every requested RPM and load
- `EngineAudioBank.json`: coordinates, measured RPM, normalization gain, and loop-quality metrics

The default manifest creates seven RPM rows and three load columns (`0.0`, `0.45`, and `1.0`), or 21 loops per engine. The numbers are settings, not a fixed limitation.

## Quick start

### Prerequisites

- CMake 3.20 or newer
- A C++17 compiler (Visual Studio 2022 with **Desktop development with C++**, GCC, or Clang)
- Python 3
- On non-Windows platforms: `flex` (with C++ headers, e.g. `libfl-dev` on Debian/Ubuntu) and `bison` (on Windows the repository bundles WinFlexBison and CMake picks it automatically)

No Unity installation is required to generate audio.

### Build and probe the bundled presets

Configure and build directly with CMake (single-config generators default to `Release` automatically):

```bash
cmake -S . -B build/headless
cmake --build build/headless --config Release
python3 generate_all.py --probe-only
```

On Windows, substitute `python` if `python3` is not on `PATH`.

`--probe-only` compiles every preset and reports the engine name, cylinder count, redline, and simulation rate. It is the quickest way to validate a new preset without creating WAV files.

### Generate a bank

```bash
python3 generate_all.py
```

Output goes to `GeneratedBanks` by default. Choose another location, including a Unity project's audio folder, with `--output-root`:

```bash
python3 generate_all.py --module-id engine_h2 --output-root /path/to/MyUnityGame/Assets/Audio/GeneratedEngineBanks
```

When an existing bank is regenerated, unreferenced WAV files are removed safely so a deleted RPM or load state cannot remain in the folder.

## Use the output in Unity

1. Generate a bank into a folder under `Assets` or copy `GeneratedBanks/<module-id>` there.
2. Set each WAV importer to **Decompress On Load** and enable looping for the RPM/load WAVs. Do not loop `start.wav` or `shutdown.wav`.
3. Read `EngineAudioBank.json`, load the requested clips, and blend the four neighboring points around the current RPM and load.
4. Use `start.wav` for the start transition, crossfade its settled tail into idle, and play `shutdown.wav` when ignition turns off.

The metadata deliberately uses relative forward-slash paths, making it independent of Unity asset GUIDs and straightforward to import into another engine or middleware.

## Configure your engine bank

`engine-banks.json` is the source of truth. Each entry names a preset, its entry function, stable module ID, fallback idle RPM, and explicit RPM grid:

```json
{
  "moduleId": "engine_h2",
  "displayName": "Torque H2 V-Twin",
  "preset": "Presets/torque_h2_vtwin.mr",
  "entry": "kohler_ch750",
  "fallbackIdleRpm": 1600,
  "idleRpm": 1600,
  "rpms": [1600, 1900, 2200, 2500, 2800, 3100, 3450]
}
```

To add an engine:

1. Put an Engine Simulator `.mr` file in `Presets`.
2. Add an engine object to `engine-banks.json` with a unique `moduleId`.
3. Run `python3 generate_all.py --probe-only` until the preset compiles cleanly.
4. Generate the bank and audition the loops. Adjust the preset, RPM points, capture duration, or loads as needed.

`idleRpm` and `rpms` are optional. If omitted, the tool measures idle after startup and builds a rounded, near-redline grid automatically. Use explicit values when a gameplay design needs exact points.

## How the loop builder works

At each RPM/load point the simulator is held on its dynamometer, allowed to stabilize, and captured offline. The generator estimates a four-stroke combustion-cycle length from the measured RPM, searches multiple whole-cycle candidates, scores the seam using waveform and derivative discontinuities, then applies a very short circular boundary correction. It normalizes the complete bank once, preserving the intended loudness difference between unloaded and loaded states.

This is designed for believable interpolation, not for a single audio clip played faster or slower across the full rev range.

## Project layout

```text
src/                         C++ generator and loop builder
Presets/                     Editable example engine definitions
SourcePresets/               Untouched source versions of imported presets
ThirdParty/engine-sim-runtime/  Pinned Engine Simulator headless runtime
engine-banks.json            Audio-bank manifest
generate_all.py              Cross-platform manifest-driven generation entry point
prune_stale_banks.py         Removes obsolete generated WAV files
docs/                        Background and technical notes
```

## Third-party software and licensing

The included Engine Simulator runtime is from [AngeTheGreat/engine-sim](https://github.com/ange-yaghi/engine-sim), created by AngeTheGreat (Ange Yaghi), pinned at commit `85f7c3b959a908ed5232ede4f1a4ac7eafe6b630`, and remains under its MIT license in `ThirdParty/engine-sim-runtime/LICENSE`. Its copyright is preserved in this repository's [LICENSE](LICENSE) and vendor license. Local headless-only changes are documented in [ThirdParty/PATCHES.md](ThirdParty/PATCHES.md).

The generator code and repository scaffolding are MIT licensed. Engine definitions can carry their own authorship and terms, so confirm that you may redistribute any preset before publishing it with a game.

## Background

Read [From Engine Simulation to Game-Ready Audio](docs/from-engine-simulation-to-game-ready-audio.md) for the problem this tool was built to solve and the workflow behind it.

## Contributing

Issues and pull requests are welcome. Start with [CONTRIBUTING.md](CONTRIBUTING.md). Please keep third-party runtime changes narrowly scoped, document their purpose in `ThirdParty/PATCHES.md`, and run the build plus probe commands before opening a pull request.
