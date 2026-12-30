# wgnet-core

Shared C++20 library used by `wgnet-agent` (agent), `wgnet-cli` and `wgnet-relay`. It contains only
code that is genuinely common to those binaries; agent/CLI/relay-specific classes stay in their
own sub-projects.

## Contents

| Module | Classes |
| --- | --- |
| `include/wgnet/core` | `Uuid` (UUIDv7 generation/parsing), `Logger` (JSON-lines), `Base64` (standard + base64url), `Crypto` (`Sha256`, `HmacSha256`, `X25519KeyPair`), `Endpoints` (IPv4 parsing/classification), `Frame`/`FrameCodec`/`FrameView` (WGNP wire codec with zero-copy decoding), `Stun` (`StunProbe`, `StunResponder`), `ProcessRunner` (`ip`/`wg`/`nft` helper) |
| `include/wgnet/net` | `MessageStream` (abstract WebSocket channel), `PlainWebSocketStream`, `TlsWebSocketStream`, `WebSocketFactory` (plain/TLS Factory Method), `HttpClient` (asynchronous HTTP/HTTPS client) |

The library is header-driven: each class has a public header under `include/` and an
implementation under `src/`.

## Build

It is built automatically as part of the parent project (see the repository root README):

```sh
cmake -S .. -B ../build -DCMAKE_BUILD_TYPE=Release
cmake --build ../build --target wgnet-core -j"$(nproc)"
```

Dependencies: Boost 1.83 (`json`, `url`, `system`), OpenSSL 3, pthreads. Boost.Asio/Beast are
header-only.

## Using it from another target

```cmake
add_executable(my-tool main.cpp)
target_link_libraries(my-tool PRIVATE wgnet-core)
```

Including a class:

```cpp
#include "wgnet/core/Frame.hpp"
#include "wgnet/net/HttpClient.hpp"
```

Coroutine-based classes (`net::*`) use `boost::asio::awaitable` and must be awaited from a
Boost.Asio execution context. All socket/HTTP/WebSocket code runs on the caller's executor; the
library itself owns no threads.

## What does not belong here

Node configurations, agent state, path-selection state machine, WireGuard/nftables adapters,
CLI commands and relay sessions are specific to their binaries and live in `wgnet-agent`,
`wgnet-cli` and `wgnet-relay`.
