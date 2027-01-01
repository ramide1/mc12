#!/usr/bin/env python3
"""Convert a compiled SPIR-V binary into a C++17 uint32_t constexpr header."""

import struct
import sys
from pathlib import Path


def main() -> int:
    if len(sys.argv) != 4:
        print(f"Usage: {sys.argv[0]} <input.spv> <output.h> <array_name>", file=sys.stderr)
        return 2
    src = Path(sys.argv[1])
    dst = Path(sys.argv[2])
    name = sys.argv[3]
    data = src.read_bytes()
    if len(data) % 4 != 0:
        print(f"ERROR: SPIR-V byte size {len(data)} is not a multiple of 4", file=sys.stderr)
        return 1
    words = struct.unpack(f"<{len(data) // 4}I", data)
    dst.parent.mkdir(parents=True, exist_ok=True)
    lines = [
        "#pragma once",
        "#include <cstdint>",
        "#include <cstddef>",
        "",
        f"namespace mc125::render::spirv {{",
        f"constexpr std::uint32_t {name}[] = {{",
    ]
    for i in range(0, len(words), 8):
        chunk = ", ".join(f"0x{w:08x}U" for w in words[i : i + 8])
        lines.append(f"    {chunk},")
    lines.extend([
        "};",
        f"constexpr std::size_t {name}_size = sizeof({name});",
        "}  // namespace mc125::render::spirv",
        "",
    ])
    dst.write_text("\n".join(lines), encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
