# BLOCKVERSE Dedicated Server

This document describes the first standalone, headless server executable.

## Build target

CMake target: `blockverse_server`

Windows output: `blockverse_server.exe`

The server links only `BLOCKVERSE::Engine` and the platform socket library. It does not link raylib and does not create a graphics window.

## Start

From the repository root:

```powershell
.\build\Release\blockverse_server.exe --place-id parkour-main --scene Projects\StarterWorld.bvxscene --port 27015 --max-players 12
```

Options:

| Option | Required | Default | Description |
|---|---:|---:|---|
| `--place-id ID` | yes | — | Unique Place ID. Only this Place is announced by this process. |
| `--scene FILE` | yes | — | Scene file in `.bvxscene` format. |
| `--port PORT` | no | `27015` | TCP listen port. |
| `--max-players N` | no | `12` | Instance capacity, from 1 to 256. |
| `--bind ADDRESS` | no | `0.0.0.0` | Network interface to listen on. |

Use `--help` to print the command-line help.

## First wire protocol

The initial transport is TCP with newline-delimited UTF-8/ASCII control messages. A client starts with:

```text
BLOCKVERSE/1 HELLO <place-id> PlayerName
```

The requested Place ID must exactly match the server process Place ID. A mismatch is rejected before the client is admitted. Names are limited to 24 ASCII letters, digits, underscores, and hyphens.

On success the server responds:

```text
BLOCKVERSE/1 WELCOME <player-id> <place-id> <current-players> <capacity>
```

The server currently understands:

| Client message | Server behavior |
|---|---|
| `PING` | Replies with `PONG`. |
| `CHAT <text>` | Broadcasts a bounded chat line to connected clients. |
| `MOVE x y z yaw` | Validates finite, bounded coordinates and broadcasts an authoritative relay state line. |
| `LEAVE` | Disconnects the client. |

Server events:

- `PLAYER_JOINED <id> <name>`
- `PLAYER_LEFT <id>`
- `CHAT <id> <name> <text>`
- `STATE <id> <x> <y> <z> <yaw>`

The protocol is deliberately small and versioned so it can be extended without guessing message formats.

## Place isolation

A server process is started with exactly one `--place-id`. Its welcome response identifies that Place. The platform matchmaking service must only send a player to an instance whose Place ID matches the selected Place. A server for `parkour-main` must never be returned for `prison-escape`.

The local Matchmaker currently selects candidates from a supplied server list. A production deployment still needs a central registry, atomic slot reservations, process provisioning, health heartbeats, and signed one-time join tickets.

## Current limitations — not production-ready

This is the first dedicated transport/server milestone, not the finished multiplayer platform:

- No account authentication or signed join tickets yet.
- No encrypted transport yet; do not expose this prototype to untrusted public traffic.
- No central instance registry, automatic matchmaking-to-process launch, or NAT traversal/relay.
- `MOVE` is a validated relay message, not a complete authoritative character controller or anti-cheat simulation.
- No persistence, moderation tools, rate limiting, reconnect reservations, or server browser.
- The server loads and validates the scene at startup; runtime scene scripting and full physics replication are not implemented yet.

For LAN testing, connect clients to the host computer's LAN address and the chosen TCP port. For friends outside the LAN, the host network must deliberately provide a reachable endpoint or a future relay service; this executable does not automatically make a home server reachable over the internet.

## Shutdown

Press Ctrl+C in the server console. The process stops accepting new connections, closes active sessions, joins client workers, and exits.
