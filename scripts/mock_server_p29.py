#!/usr/bin/env python3
"""Minimal vanilla MC 1.2.5 (protocol 29) mock TCP server for client verification."""

import socket
import struct
import sys
import zlib


def pack_utf16be(text: str) -> bytes:
    encoded = text.encode("utf-16-be")
    return struct.pack(">h", len(encoded) // 2) + encoded


def recv_exact(conn: socket.socket, count: int) -> bytes:
    buf = bytearray()
    while len(buf) < count:
        chunk = conn.recv(count - len(buf))
        if not chunk:
            raise ConnectionError("EOF")
        buf.extend(chunk)
    return bytes(buf)


def recv_utf16be(conn: socket.socket) -> str:
    (length,) = struct.unpack(">h", recv_exact(conn, 2))
    raw = recv_exact(conn, length * 2)
    return raw.decode("utf-16-be")


def handle_client(conn: socket.socket) -> None:
    pkt_id = recv_exact(conn, 1)[0]
    if pkt_id == 0xFE:
        resp = b"\xFF" + pack_utf16be("CleanRoom 1.2.5 Mock\u00a71\u00a720")
        conn.sendall(resp)
        return

    if pkt_id != 0x02:
        raise ValueError(f"Expected handshake 0x02, got 0x{pkt_id:02X}")

    hs_user_host = recv_utf16be(conn)
    assert ";" in hs_user_host, f"Bad handshake string: {hs_user_host}"
    conn.sendall(b"\x02" + pack_utf16be("-"))

    login_id = recv_exact(conn, 1)[0]
    if login_id != 0x01:
        raise ValueError(f"Expected login 0x01, got 0x{login_id:02X}")

    (proto_ver,) = struct.unpack(">i", recv_exact(conn, 4))
    assert proto_ver == 29, f"Expected protocol 29, got {proto_ver}"
    _username = recv_utf16be(conn)
    _level_type = recv_utf16be(conn)
    _mode, _dim, _diff, _height, _maxp = struct.unpack(">iibBB", recv_exact(conn, 11))

    conn.sendall(
        b"\x01"
        + struct.pack(">i", 101)
        + pack_utf16be("")
        + pack_utf16be("DEFAULT")
        + struct.pack(">iibBB", 0, 0, 1, 128, 20)
    )

    # Time update (0x04)
    conn.sendall(b"\x04" + struct.pack(">q", 6000))

    # Spawn position (0x06)
    conn.sendall(b"\x06" + struct.pack(">iii", 8, 64, -12))

    # Keep-alive (0x00)
    conn.sendall(b"\x00" + struct.pack(">i", 777))
    ka_reply_id = recv_exact(conn, 1)[0]
    assert ka_reply_id == 0x00
    (ka_reply_val,) = struct.unpack(">i", recv_exact(conn, 4))
    assert ka_reply_val == 777

    # Player position & look (0x0D) — client must echo it back
    conn.sendall(b"\x0D" + struct.pack(">ddddffb", 8.5, 65.62, 64.0, -11.5, 90.0, 0.0, 1))
    echo_id = recv_exact(conn, 1)[0]
    assert echo_id == 0x0D, f"Expected 0x0D echo, got 0x{echo_id:02X}"
    _echo_body = recv_exact(conn, 41)

    conn.sendall(b"\x03" + pack_utf16be("Welcome to mock MC 1.2.5"))
    conn.sendall(b"\x32" + struct.pack(">iib", 0, 0, 1))

    # Map chunk (0x33) filled with stone (id=1) in section 0
    raw_section = bytes([1]) * 4096 + bytes(2048 * 3) + bytes(256)
    comp = zlib.compress(raw_section)
    conn.sendall(
        b"\x33"
        + struct.pack(">iibHHii", 0, 0, 1, 0x0001, 0x0000, len(comp), 0)
        + comp
    )

    # Multi block change (0x34): set (0, 0, 0) to glass (20) meta 1
    packed = (0 << 28) | (0 << 24) | (0 << 16) | (20 << 4) | 1
    conn.sendall(b"\x34" + struct.pack(">iihiI", 0, 0, 1, 4, packed))

    # Single block change (0x35): override (0, 0, 0) to cobblestone (4) meta 2
    conn.sendall(b"\x35" + struct.pack(">iBiBB", 0, 0, 0, 4, 2))

    # Player list item (0xC9), equipment (0x05), animation (0x12), entity (0x1E), head look (0x23), xp (0x2B), item data (0x83), tile entity (0x84)
    conn.sendall(b"\xC9" + pack_utf16be("Steve") + struct.pack(">bh", 1, 15))
    conn.sendall(b"\x05" + struct.pack(">ihhh", 101, 0, 276, 0))
    conn.sendall(b"\x12" + struct.pack(">ib", 101, 1))
    conn.sendall(b"\x1E" + struct.pack(">i", 101))
    conn.sendall(b"\x23" + struct.pack(">ib", 101, 16))
    conn.sendall(b"\x2B" + struct.pack(">fhh", 0.5, 3, 42))
    conn.sendall(b"\x83" + struct.pack(">hhB", 358, 0, 2) + b"\x01\x02")
    conn.sendall(b"\x84" + struct.pack(">ihibiii", 0, 64, 0, 1, 50, 0, 0))

    # Plugin message (0xFA)
    conn.sendall(b"\xFA" + pack_utf16be("MC|Brand") + struct.pack(">h", 3) + b"abc")

    conn.sendall(b"\xFF" + pack_utf16be("Done"))


def main() -> int:
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 25565
    max_conns = int(sys.argv[2]) if len(sys.argv) > 2 else 2
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as srv:
        srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        srv.bind(("127.0.0.1", port))
        srv.listen(4)
        print(f"READY {port}", flush=True)
        for _ in range(max_conns):
            conn, _addr = srv.accept()
            with conn:
                handle_client(conn)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
