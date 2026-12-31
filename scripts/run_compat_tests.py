#!/usr/bin/env python3
"""Runs end-to-end compatibility test: mc125_client vs mock MC 1.2.5 server."""

import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MOCK = ROOT / "scripts" / "mock_server_p29.py"
PORT = 25579


def find_client_binary() -> Path | None:
    candidates = (
        ROOT / "build" / "mc125_client",
        ROOT / "build" / "mc125_client.exe",
        ROOT / "build" / "Debug" / "mc125_client.exe",
        ROOT / "build" / "Release" / "mc125_client.exe",
    )
    for c in candidates:
        if c.is_file():
            return c
    return None


def main() -> int:
    client = find_client_binary()
    if client is None:
        print(f"Missing client binary under {ROOT / 'build'}", file=sys.stderr)
        return 1

    srv = subprocess.Popen(
        [sys.executable, str(MOCK), str(PORT), "2"],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )
    try:
        ready = srv.stdout.readline().strip()
        if ready != f"READY {PORT}":
            raise RuntimeError(f"Mock server failed to start: {ready!r}")

        ping = subprocess.run(
            [str(client), "ping", "127.0.0.1", str(PORT)],
            capture_output=True,
            text=True,
            check=True,
            timeout=5,
        )
        print("[PING]", ping.stdout.strip())
        assert "CleanRoom 1.2.5 Mock" in ping.stdout
        assert "Players: 1/20" in ping.stdout

        conn = subprocess.run(
            [str(client), "connect", "127.0.0.1", str(PORT), "Steve"],
            capture_output=True,
            text=True,
            check=True,
            timeout=5,
        )
        print("[CONNECT]\n" + conn.stdout.strip())
        assert "Handshake hash: -" in conn.stdout
        assert "Logged in: entity_id=101" in conn.stdout
        assert "KeepAlive id=777" in conn.stdout
        assert "Chat: Welcome to mock MC 1.2.5" in conn.stdout
        assert "block(0,0,0)=1" in conn.stdout
        assert "BlockChange (0, 0, 0) id=4 meta=2" in conn.stdout
        assert "Server disconnect: Done" in conn.stdout

        rc = srv.wait(timeout=5)
        if rc != 0:
            raise RuntimeError(f"Mock server exited with {rc}: {srv.stderr.read()}")
        print("COMPAT SUITE PASSED")
        return 0
    finally:
        if srv.poll() is None:
            srv.terminate()
            srv.wait(timeout=3)


if __name__ == "__main__":
    raise SystemExit(main())
