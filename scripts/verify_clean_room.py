#!/usr/bin/env python3
"""Verify clean-room boundaries: no proprietary code/assets or AI/secret files tracked."""

import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

FORBIDDEN_PATHS = (
    "reference/",
    "assets/",
    "AGENTS.md",
    "spec/",
    "tasks/",
    "user_uploaded_files/",
    ".git-credentials",
    ".gitconfig",
)

FORBIDDEN_PATTERNS = (
    "net.minecraft.",
    "cpw.mods.fml",
    "minecraftforge",
    "Mojang",
)


def main() -> int:
    errors: list[str] = []

    if (ROOT / ".git").exists():
        tracked = subprocess.check_output(["git", "ls-files"], cwd=ROOT, text=True).splitlines()
        for path in tracked:
            for forbidden in FORBIDDEN_PATHS:
                if path == forbidden or path.startswith(forbidden):
                    errors.append(f"Forbidden tracked path: {path}")

    for subdir in ("include", "src"):
        base = ROOT / subdir
        if not base.exists():
            continue
        for file_path in base.rglob("*"):
            if not file_path.is_file():
                continue
            text = file_path.read_text(encoding="utf-8", errors="ignore")
            for pat in FORBIDDEN_PATTERNS:
                if pat in text:
                    errors.append(f"Forbidden reference '{pat}' in {file_path.relative_to(ROOT)}")

    if errors:
        for err in errors:
            print(f"ERROR: {err}", file=sys.stderr)
        return 1

    print("CLEAN-ROOM CHECK PASSED")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
