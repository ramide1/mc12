#!/usr/bin/env python3
"""Package vanilla Minecraft 1.2.5 assets from a user's own jar into a single assets.zip.

No Mojang/Microsoft assets are included in this repository. This script copies
only non-code asset files (textures, fonts, lang, pack metadata) from a local
jar or texture-pack zip into ./assets/assets.zip (gitignored).
"""

import argparse
import os
import sys
import zipfile
from pathlib import Path

ASSET_PREFIXES = (
    "achievement/",
    "armor/",
    "art/",
    "environment/",
    "font/",
    "gui/",
    "item/",
    "lang/",
    "misc/",
    "mob/",
    "terrain/",
    "title/",
)

ASSET_ROOT_FILES = {
    "pack.txt",
    "pack.png",
    "terrain.png",
    "particles.png",
}

def build_default_candidates() -> list[Path]:
    home = Path.home()
    candidates = [
        # Official launcher
        home / ".minecraft" / "versions" / "1.2.5" / "1.2.5.jar",
        home / ".minecraft" / "bin" / "minecraft.jar",
        # Modrinth App (Linux native & Flatpak)
        home / ".local" / "share" / "ModrinthApp" / "meta" / "versions" / "1.2.5" / "1.2.5.jar",
        home
        / ".var"
        / "app"
        / "com.modrinth.ModrinthApp"
        / "data"
        / "ModrinthApp"
        / "meta"
        / "versions"
        / "1.2.5"
        / "1.2.5.jar",
        # Modrinth App (macOS)
        home
        / "Library"
        / "Application Support"
        / "ModrinthApp"
        / "meta"
        / "versions"
        / "1.2.5"
        / "1.2.5.jar",
    ]
    xdg_data = os.environ.get("XDG_DATA_HOME")
    if xdg_data:
        candidates.append(
            Path(xdg_data) / "ModrinthApp" / "meta" / "versions" / "1.2.5" / "1.2.5.jar"
        )
    if os.name == "nt" and "APPDATA" in os.environ:
        appdata = Path(os.environ["APPDATA"])
        candidates.extend(
            [
                appdata / ".minecraft" / "versions" / "1.2.5" / "1.2.5.jar",
                appdata / ".minecraft" / "bin" / "minecraft.jar",
                appdata / "ModrinthApp" / "meta" / "versions" / "1.2.5" / "1.2.5.jar",
            ]
        )
    return candidates


def is_asset(name: str) -> bool:
    if name.endswith("/") or name.endswith(".class") or name.startswith("META-INF/"):
        return False
    return name in ASSET_ROOT_FILES or name.startswith(ASSET_PREFIXES)


def find_default_jar() -> Path | None:
    for candidate in build_default_candidates():
        if candidate.is_file():
            return candidate
    return None


def package_assets(archive_path: Path, out_zip: Path) -> int:
    if not archive_path.is_file():
        print(f"Error: archive not found: {archive_path}", file=sys.stderr)
        return 1

    out_zip.parent.mkdir(parents=True, exist_ok=True)
    packaged = 0
    seen: set[str] = set()
    with zipfile.ZipFile(archive_path, "r") as src_zf, zipfile.ZipFile(
        out_zip, "w", compression=zipfile.ZIP_DEFLATED
    ) as dst_zf:
        for info in src_zf.infolist():
            if not is_asset(info.filename) or info.filename in seen:
                continue
            seen.add(info.filename)
            dst_zf.writestr(info.filename, src_zf.read(info.filename))
            packaged += 1

    print(f"Packaged {packaged} asset files from {archive_path} -> {out_zip}")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Package MC 1.2.5 assets from your local installed minecraft.jar into a single zip"
    )
    parser.add_argument(
        "--jar",
        type=Path,
        default=None,
        help="Path to local 1.2.5.jar or texture pack .zip",
    )
    parser.add_argument(
        "--out",
        type=Path,
        default=Path(__file__).resolve().parent.parent / "assets" / "assets.zip",
        help="Output single zip file (default: ./assets/assets.zip, gitignored)",
    )
    args = parser.parse_args()

    jar_path = args.jar if args.jar is not None else find_default_jar()
    if jar_path is None:
        print(
            "No local MC 1.2.5 jar found (checked official .minecraft and ModrinthApp). ""Pass --jar /path/to/1.2.5.jar",
            file=sys.stderr,
        )
        return 2
    return package_assets(jar_path, args.out)


if __name__ == "__main__":
    raise SystemExit(main())
