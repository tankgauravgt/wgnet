# WGNet (maintained C++ implementation)

Source-only C++20 implementation of the WGNet node agent, management CLI, relay and their
shared library. Deployment/container files from the earlier test harness were removed; this tree
is meant to be built and packaged however you prefer.

| Sub-project | Binary | Purpose | Documentation |
| --- | --- | --- | --- |
| `wgnet-core` | `libwgnet-core.a` | Shared primitives: UUIDv7, WGNP frame codec, STUN, crypto/base64, logger, endpoint helpers, process runner, Boost.Beast HTTP and WebSocket clients | [`wgnet-core/README.md`](wgnet-core/README.md) |
| `wgnet-agent` | `wgnetd` | Node agent daemon: enrollment, config stream, kernel WireGuard fast path, shim and relay fallback, nftables policy, local status API | [`wgnet-agent/README.md`](wgnet-agent/README.md) |
| `wgnet-cli` | `wgnet-cli` | Management CLI for users, tenants, enrollment keys, nodes, policies and local agent status | [`wgnet-cli/README.md`](wgnet-cli/README.md) |
| `wgnet-relay` | `wgnet-relay` | Relay service: WGNP UDP forwarding, STUN, TLS WebSocket fallback, health endpoint | [`wgnet-relay/README.md`](wgnet-relay/README.md) |

## Build

Requirements: C++20 compiler (GCC 13+ or Clang 16+), CMake 3.22+, Boost 1.83
(`json`, `url`, `system`, `program_options`), OpenSSL 3, pthreads.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
```

Binaries are written to `build/bin/`:

```text
build/bin/wgnetd
build/bin/wgnet-cli
build/bin/wgnet-relay
```

`wgnet-agent`, `wgnet-cli` and `wgnet-relay` all link the shared `wgnet-core` library; only
common protocol/network code lives there.

## Platform support

| Component | Linux | macOS |
| --- | --- | --- |
| `wgnet-core` | builds | builds |
| `wgnet-relay` | builds and runs | builds and runs |
| `wgnet-cli` | builds and runs | builds and runs |
| `wgnetd` (agent) | builds and runs (kernel WireGuard + nftables) | builds; runtime backend is Linux-only and exits with a clear error |

The shared code is portable POSIX + Boost.Asio/Beast/OpenSSL. The one Linux-specific syscall that
used to block macOS builds (`pipe2`) is now wrapped by a portable pipe helper. On macOS the agent
daemon still needs a native data-plane backend (userspace WireGuard via `wireguard-go`/`utun` and
`pf` for ingress policy); until then it is Linux-only at runtime.

macOS build prerequisites: Xcode Command Line Tools plus `cmake`, `boost` and `openssl@3`
(see `../dependencies.txt`). `openssl@3` is keg-only, so point CMake at it:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$(brew --prefix);$(brew --prefix openssl@3)" \
  -DOPENSSL_ROOT_DIR="$(brew --prefix openssl@3)"
```

## Documentation

- Per-project usage: the README files linked above.
- API reference (Doxygen): `doxygen Doxyfile` renders HTML into `doxygen-output/html/` (the
  output is generated on demand and not kept in the repository).
