#!/usr/bin/env python3
"""Black-box integration test for the BLOCKVERSE dedicated server."""

import socket
import subprocess
import sys
import time


def reserve_port() -> int:
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as probe:
        probe.bind(("127.0.0.1", 0))
        return probe.getsockname()[1]


def read_line(sock: socket.socket) -> str:
    data = bytearray()
    while len(data) < 4096:
        chunk = sock.recv(1)
        if not chunk:
            raise RuntimeError("Server closed the connection before replying")
        if chunk == b"\n":
            return data.decode("utf-8", errors="replace").rstrip("\r")
        data.extend(chunk)
    raise RuntimeError("Server response line exceeded the test limit")


def connect(port: int) -> socket.socket:
    client = socket.create_connection(("127.0.0.1", port), timeout=3)
    client.settimeout(3)
    return client


def expect_prefix(actual: str, prefix: str) -> None:
    if not actual.startswith(prefix):
        raise AssertionError(f"Expected {prefix!r}, received {actual!r}")


def main() -> int:
    if len(sys.argv) != 3:
        print("Usage: server_integration_test.py SERVER_EXE SCENE_FILE", file=sys.stderr)
        return 2

    server_exe, scene_file = sys.argv[1], sys.argv[2]
    port = reserve_port()
    process = subprocess.Popen(
        [
            server_exe,
            "--place-id", "parkour-main",
            "--scene", scene_file,
            "--port", str(port),
            "--max-players", "2",
        ],
        stdin=subprocess.DEVNULL,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )

    clients = []
    try:
        # Wait until the listener is available, then verify Place isolation.
        deadline = time.monotonic() + 10
        while True:
            if process.poll() is not None:
                raise RuntimeError(f"Server exited early with code {process.returncode}")
            try:
                probe = connect(port)
                break
            except OSError:
                if time.monotonic() >= deadline:
                    raise RuntimeError("Server did not start listening within 10 seconds")
                time.sleep(0.05)

        probe.sendall(b"BLOCKVERSE/1 HELLO prison-escape Probe\n")
        expect_prefix(read_line(probe), "ERROR wrong_place")
        if probe.recv(1) != b"":
            raise AssertionError("Wrong-Place connection was not closed")
        probe.close()

        # First player is admitted to the selected Place.
        alice = connect(port)
        clients.append(alice)
        alice.sendall(b"BLOCKVERSE/1 HELLO parkour-main Alice\n")
        expect_prefix(read_line(alice), "BLOCKVERSE/1 WELCOME")

        # Second player joins the same Place and is announced to Alice.
        bob = connect(port)
        clients.append(bob)
        bob.sendall(b"BLOCKVERSE/1 HELLO parkour-main Bob\n")
        expect_prefix(read_line(bob), "BLOCKVERSE/1 WELCOME")
        expect_prefix(read_line(alice), "PLAYER_JOINED")

        # Movement state is relayed to the other connected player.
        alice.sendall(b"MOVE 1.0 2.0 3.0 0.5\n")
        state = read_line(bob)
        expect_prefix(state, "STATE ")
        if " 1 2 3 0.5" not in state:
            raise AssertionError(f"Unexpected replicated state: {state!r}")
        # The server also echoes the authoritative state to the sender.
        expect_prefix(read_line(alice), "STATE ")

        # The configured capacity is enforced.
        charlie = connect(port)
        clients.append(charlie)
        expect_prefix(read_line(charlie), "ERROR server_full")

        # Leaving frees the slot and is broadcast to remaining players.
        bob.sendall(b"LEAVE\n")
        expect_prefix(read_line(alice), "PLAYER_LEFT")

        print("BLOCKVERSE server integration test passed.")
        return 0
    finally:
        for client in clients:
            try:
                client.close()
            except OSError:
                pass
        if process.poll() is None:
            process.terminate()
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait(timeout=5)


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception as exc:  # surfaced by CTest as a test failure
        print(f"BLOCKVERSE server integration test failed: {exc}", file=sys.stderr)
        raise SystemExit(1)
