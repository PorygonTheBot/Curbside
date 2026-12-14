# LAN multiplayer (issue #6)

Serverless LAN play: no dedicated server, no accounts, no internet. One
player hosts, everyone else on the same network joins, and you all ride the
same procedural New York together. Windows, Linux and macOS builds of the
same version play together.

## Playing

1. Everyone runs the same Curbside version on the same network.
2. In the garage, press **F9** to open the LAN menu.
3. One player picks **HOST GAME**. They start riding straight away.
4. Everyone else picks **JOIN LAN GAME** (hosts on the network show up on
   their own; **A/D** cycles if there are several) or **JOIN BY IP** and
   types the host's address (`192.168.0.20`, or `192.168.0.20:47666`).
5. Joiners spawn next to the host, at the host's time of day.

Up to 8 players. **PLAYER NAME** sets the name the others see (defaults to
your login name). In a game you get name tags over the other riders, their
dots on the minimap, a roster under your score, and a feed of what the
others are doing (rides, bails, landed lines, shots). Each seat has its own
jersey colour. The arcade 9MM works on other players too; a hit knocks them
off their feet, same as single-player.

**SINGLE PLAYER** in the LAN menu leaves the game. If the host quits or
their connection drops for 10 seconds, everyone else carries on alone.

From the command line:

```sh
./Curbside --host --name SHAYNE           # host and start riding
./Curbside --join 192.168.0.20 --name AL  # join a host
./Curbside --lan-peer host 30             # headless network check (host)
./Curbside --lan-peer join find 30        # headless network check (join)
```

On Windows use `Curbside.exe` for play and `CurbsideCLI.exe` for
`--lan-peer`. `--lan-peer` plays a scripted rider without a window and
prints whether it saw the other side move and received its events (exit
code 0 when it did). Run one end on each machine to check that two PCs can
play together.

### Firewall

The host listens on **UDP port 47666**. Joining only needs outgoing UDP,
which is normally allowed. Hosting needs incoming UDP 47666: on Windows,
allow Curbside when Windows Defender Firewall asks (Private networks), or
add an inbound rule for UDP 47666; on Linux, open the port if a firewall is
active (`sudo ufw allow 47666/udp`). Discovery uses a LAN broadcast, which
some guest/isolated Wi-Fi networks block; join by IP still works there.

## What is shared

| Shared | How |
| --- | --- |
| Position, heading, speed, ride (BMX, skate, foot, car, motorcycle), vehicle model and paint, BMX frame | 20 Hz snapshots, interpolated |
| Trick and lean state (spin, flip, barspin, pitch, lean, tuck, grind, air), braking, burnout, pistol out | 20 Hz snapshots |
| Bails | the ragdoll's 16 joints ride along in the snapshot while you're down |
| Joins, leaves, ride changes, bails, landed lines and points, shots, hits | reliable, ordered event channel |
| Time of day | host-authoritative; joiners follow the host's clock |
| Spawn point | next to the host |

Each copy still simulates its own traffic, pedestrians and police: the city
is generated identically on every machine, but the people in it are local
(state sync, not lockstep, as scoped in the issue). Other players are drawn
but don't physically collide with you. Internet play, voice and host
migration are out of scope for this phase.

## How it works

`src/net/`:

| File | Role |
| --- | --- |
| `protocol.h/.cpp` | Wire format and strict codec. 5-byte header (`CB`, version, type, sender seat), little-endian integers, IEEE floats. Malformed, oversized, non-finite or out-of-range packets are dropped whole. |
| `node.h/.cpp` | Session logic, independent of sockets: seats, relay, reliable channel, timeouts, interpolation, discovery (`Browser`). |
| `udp.h`, `udp_posix.cpp`, `udp_win.cpp` | Non-blocking IPv4 UDP sockets for POSIX and Winsock. |
| `net.h/.cpp` | The process-wide `net::lan` session the game uses. |

Topology is a star: clients talk only to the host, and the host relays each
player's snapshots and events to everyone else. Snapshots are unreliable
and sequenced (stale ones are dropped) and drawn one snapshot interval
behind, blended between the two newest; trick rotations that reset on
landing snap instead of spinning backwards. Events are resent every 250 ms
until acknowledged and delivered exactly once, in order. A join retries its
hello every 0.5 s for 6 s. Hosts drop a client silent for 8 s; clients give
up on a host silent for 10 s. Discovery: the LAN menu broadcasts a
`DISCOVER` once a second (and probes 127.0.0.1 for a host on the same PC);
hosts answer with a `BEACON` carrying their name and player count. A build
with a different protocol version is told so instead of being let in.

A state packet is 87 bytes, or 183 with a ragdoll; at 20 Hz an 8-player
game stays well under 30 KB/s at the host.

## Tests

`--test` includes the multiplayer checks (no window, GPU or network needed
beyond loopback): round-trips of every message type, a golden packet that
pins the exact bytes on every platform, truncation and 40,000-packet
fuzzing, address parsing and interpolation; whole sessions over an
in-memory network with 35% packet loss (seating, relay, exactly-once
ordered events, spoofing, leaves, timeouts, a full game, version mismatch,
discovery); a session over real loopback UDP; and the game itself hosting
and joining (spawn beside the host, shared clock, remote riders in the
scene, trick feed, getting shot, leaving). CI runs them on Linux, Windows
and macOS.
