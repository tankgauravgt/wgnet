# WGNet (maintained C++ implementation)

Source-only C++20 implementation of the WGNet node agent, management CLI, relay and their
shared library.

| Sub-project | Binary | Purpose | Documentation |
| --- | --- | --- | --- |
| `wgnet-core` | `libwgnet-core.a` | Shared primitives: UUIDv7, WGNP frame codec, STUN, crypto/base64, logger, endpoint helpers, process runner, Boost.Beast HTTP and WebSocket clients | [`wgnet-core/README.md`](wgnet-core/README.md) |
| `wgnet-agent` | `wgnetd` | Node agent daemon: enrollment, config stream, kernel WireGuard fast path, shim and relay fallback, nftables policy, local status API | [`wgnet-agent/README.md`](wgnet-agent/README.md) |
| `wgnet-cli` | `wgnet-cli` | Management CLI for users, tenants, enrollment keys, nodes, policies and local agent status | [`wgnet-cli/README.md`](wgnet-cli/README.md) |
| `wgnet-relay` | `wgnet-relay` | Relay service: WGNP UDP forwarding, STUN, TLS WebSocket fallback, health endpoint | [`wgnet-relay/README.md`](wgnet-relay/README.md) |

## Platform

**Linux only** (x86_64 and aarch64). The build configuration rejects every other platform;
macOS and Windows are not supported. `wgnetd` additionally requires a Linux kernel with
WireGuard support and the `iproute2`, `wireguard-tools` and `nftables` tools, and must run as
root (or with `CAP_NET_ADMIN`).

## Build

Requirements:

- Linux with a C++20 compiler (GCC 13+ or Clang 16+) and CMake 3.22+.
- Boost 1.83+ with the `json`, `url`, `system` and `program_options` libraries.
- OpenSSL 3 development headers and pthreads.

On Ubuntu 24.04 (which ships Boost 1.83):

```sh
sudo apt-get install -y build-essential cmake libssl-dev \
  libboost-json1.83-dev libboost-url1.83-dev \
  libboost-program-options1.83-dev libboost-system1.83-dev

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
```

Newer Boost releases work as well; the minimum accepted version is 1.83. On distributions with an
older system Boost, install Boost 1.83+ separately and pass its prefix with
`-DCMAKE_PREFIX_PATH=/path/to/boost`.

Binaries are written to `build/bin/`:

```text
build/bin/wgnetd
build/bin/wgnet-cli
build/bin/wgnet-relay
```

`wgnet-agent`, `wgnet-cli` and `wgnet-relay` all link the shared `wgnet-core` library; only
common protocol/network code lives there.

## Documentation

- Per-project usage: the README files linked above.
- API reference (Doxygen): `doxygen Doxyfile` renders HTML into `doxygen-output/html/` (the
  output is generated on demand and not kept in the repository).
