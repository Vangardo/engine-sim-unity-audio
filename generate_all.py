#!/usr/bin/env python3
"""Manifest-driven cross-platform entry point for EngineAudioGenerator."""

import argparse
import json
import subprocess
import sys
from pathlib import Path

from prune_stale_banks import prune_stale_banks


def find_generator(tool_root: Path) -> Path | None:
    bin_dir = tool_root / "bin"
    candidates = [
        bin_dir / "EngineAudioGenerator",
        bin_dir / "EngineAudioGenerator.exe",
        bin_dir / "Release" / "EngineAudioGenerator.exe",
        bin_dir / "Release" / "EngineAudioGenerator",
    ]
    for candidate in candidates:
        if candidate.is_file():
            return candidate
    return None


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--manifest", default="engine-banks.json")
    parser.add_argument("--output-root", default="GeneratedBanks")
    parser.add_argument("--module-id", action="append", default=[])
    parser.add_argument("--probe-only", action="store_true")
    args = parser.parse_args()

    tool_root = Path(__file__).resolve().parent
    manifest = Path(args.manifest)
    if not manifest.is_absolute():
        manifest = tool_root / manifest
    output_root = Path(args.output_root)
    if not output_root.is_absolute():
        output_root = tool_root / output_root

    generator = find_generator(tool_root)
    runtime_root = tool_root / "ThirdParty" / "engine-sim-runtime"
    if generator is None:
        print(
            "Generator executable was not found in bin/. Build it first:\n"
            "  cmake -S . -B build/headless && cmake --build build/headless --config Release",
            file=sys.stderr,
        )
        return 1

    settings = json.loads(manifest.read_text(encoding="utf-8"))
    load_list = ",".join(str(load) for load in settings["loads"])
    output_root.mkdir(parents=True, exist_ok=True)
    selected = set(args.module_id)

    for engine in settings["engines"]:
        module_id = engine["moduleId"]
        if selected and module_id not in selected:
            continue
        preset = tool_root / engine["preset"]
        if not preset.is_file():
            print(f"Preset was not found: {preset}", file=sys.stderr)
            return 1

        cmd = [
            str(generator),
            "--preset", str(preset),
            "--runtime-root", str(runtime_root),
            "--entry", str(engine["entry"]),
            "--name", str(engine["displayName"]),
            "--module-id", str(module_id),
            "--sample-rate", str(settings["sampleRate"]),
            "--idle-rpm", str(engine["fallbackIdleRpm"]),
            "--rpm-points", str(settings["rpmPoints"]),
            "--loads", load_list,
            "--stabilize", str(settings["stabilizeSeconds"]),
            "--capture", str(settings["captureSeconds"]),
            "--start-crank", str(settings["startup"]["crankSeconds"]),
            "--start-catch", str(settings["startup"]["catchSeconds"]),
            "--start-settle", str(settings["startup"]["settleSeconds"]),
        ]
        if engine.get("idleRpm") is not None:
            cmd += ["--force-idle-rpm", str(engine["idleRpm"])]
        if engine.get("rpms"):
            cmd += ["--rpms", ",".join(str(r) for r in engine["rpms"])]
        if args.probe_only:
            cmd += ["--probe"]
        else:
            cmd += ["--output", str(output_root / module_id)]

        print(f"[{module_id}] {engine['displayName']}", flush=True)
        result = subprocess.run(cmd)
        if result.returncode != 0:
            print(
                f"Engine generation failed for {module_id} with exit code {result.returncode}",
                file=sys.stderr,
            )
            return result.returncode

    if args.probe_only:
        print("All selected presets probed successfully.")
    else:
        print(f"Engine banks are ready in {output_root}")
        prune_stale_banks(output_root)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
