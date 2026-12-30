# wgnet-relay

Relay service for WGNet nodes that cannot reach each other directly. It forwards opaque WGNP
frames between authenticated nodes of the same tenant, answers STUN binding requests, exposes a
health endpoint and terminates the TLS WebSocket fallback used when relay UDP is unavailable. It
never decrypts WireGuard traffic.

## Build

```sh
cmake -S .. -B ../build -DCMAKE_BUILD_TYPE=Release
cmake --build ../build --target wgnet-relay -j"$(nproc)"
```

Output: `../build/bin/wgnet-relay`. Requires `wgnet-core`, Boost 1.83 (`json`, `url`, `system`)
and OpenSSL 3.

## Run

Configuration comes from environment variables; `--key=value` arguments override them.

```sh
WGNET_RELAY_ID=01a2c5d8-3dc3-7436-ac96-af843fc95f22 \
WGNET_RELAY_SECRET='at-least-16-characters' \
WGNET_RELAY_REGION=local \
WGNET_RELAY_TLS_CERT=/etc/wgnet/relay.crt \
WGNET_RELAY_TLS_KEY=/etc/wgnet/relay.key \
wgnet-relay
```

| Variable | Default | Meaning |
| --- | --- | --- |
| `WGNET_RELAY_ID` | — (required) | Relay UUIDv7 shared with the control plane |
| `WGNET_RELAY_SECRET` | — (required) | HS256 secret shared with the control plane (min 16 chars) |
| `WGNET_RELAY_REGION` | empty | Region label used by the control plane for assignment |
| `WGNET_RELAY_UDP` | `0.0.0.0:51821` | WGNP UDP listener |
| `WGNET_RELAY_STUN` | `0.0.0.0:3478` | STUN listener |
| `WGNET_RELAY_TLS` | `0.0.0.0:443` | TLS WebSocket listener (`/relay`) |
| `WGNET_RELAY_HTTP` | `127.0.0.1:8081` | Plain health endpoint (`/healthz`, `/readyz`) |
| `WGNET_RELAY_TLS_CERT` | empty | PEM certificate chain; required for TLS mode |
| `WGNET_RELAY_TLS_KEY` | empty | PEM private key |

The certificate must be valid for the host name agents use. Self-signed certificates work if
agents are configured with `insecure: true` (local testing only).

The control plane must know this relay (id, host, ports) to hand out assignments and relay JWTs.
`SIGTERM`/`SIGINT` stop the listeners and exit.

## Protocol behaviour

- Nodes register with a UDP `HELLO` carrying a short-lived relay JWT (HS256, `kind=relay`, bound
  to node, tenant and relay id) or authenticate an equivalent WebSocket `HELLO`.
- `DATA` frames are forwarded only between sessions of the same tenant; relay identity is the
  authenticated node id, never the overlay IP.
- Sessions live in memory (UDP idle timeout 120 s, JWT expiry enforced) and disappear on restart;
  agents re-register automatically every 5 s.
- The relay prefers an established WebSocket session for delivery and falls back to the learned
  UDP endpoint.
