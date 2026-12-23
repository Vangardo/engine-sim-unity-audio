#!/usr/bin/env python3
"""Remove WAV files and empty folders not referenced by EngineAudioBank.json."""

import argparse
import json
from pathlib import Path


def prune_stale_banks(bank_root: Path) -> list[Path]:
    resolved_root = bank_root.resolve()
    if not resolved_root.is_dir():
        raise FileNotFoundError(f"Bank root directory was not found: {bank_root}")

    removed: list[Path] = []
    for meta_file in resolved_root.rglob("EngineAudioBank.json"):
        bank_dir = meta_file.parent.resolve()
        bank_dir.relative_to(resolved_root)
        metadata = json.loads(meta_file.read_text(encoding="utf-8"))

        allowed = {
            (bank_dir / metadata["startClip"]).resolve(),
            (bank_dir / metadata["shutdownClip"]).resolve(),
        }
        for state in metadata.get("states", []):
            allowed.add((bank_dir / state["clip"]).resolve())

        for wav_file in bank_dir.rglob("*.wav"):
            resolved_wav = wav_file.resolve()
            resolved_wav.relative_to(bank_dir)
            if resolved_wav in allowed:
                continue
            removed.append(resolved_wav)
            resolved_wav.unlink()
            unity_meta = Path(f"{resolved_wav}.meta")
            if unity_meta.exists():
                unity_meta.unlink()

        dirs = sorted(
            (p for p in bank_dir.rglob("*") if p.is_dir()),
            key=lambda p: len(p.parts),
            reverse=True,
        )
        for directory in dirs:
            if any(directory.iterdir()):
                continue
            directory.rmdir()
            unity_meta = Path(f"{directory}.meta")
            if unity_meta.exists():
                unity_meta.unlink()

    print(f"Removed {len(removed)} stale generated WAV files.")
    for path in removed:
        print(path.relative_to(resolved_root))
    return removed


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bank-root", default="GeneratedBanks")
    args = parser.parse_args()

    tool_root = Path(__file__).resolve().parent
    bank_root = Path(args.bank_root)
    if not bank_root.is_absolute():
        bank_root = tool_root / bank_root

    prune_stale_banks(bank_root)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
