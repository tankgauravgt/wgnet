# wgnet-agent (`wgnetd`)

Linux node agent daemon. It enrolls the node with the control plane, keeps a configuration
stream open, programs kernel WireGuard for private peers, runs the userspace shim for public/NAT
peers and falls back to the relay over UDP or TLS WebSocket. It also applies the node's ingress
policy with nftables.

## Build

```sh
cmake -S .. -B ../build -DCMAKE_BUILD_TYPE=Release
cmake --build ../build --target wgnetd -j"$(nproc)"
```

Output: `../build/bin/wgnetd`. Requires `wgnet-core` (built automatically), Boost 1.83
(`json`, `url`, `system`), OpenSSL 3.

## Run

```sh
# config path explicitly
wgnetd --config /etc/wgnet/agent.yaml

# or via environment variable
WGNET_AGENT_CONFIG=/etc/wgnet/agent.yaml wgnetd
```

`SIGTERM`/`SIGINT` stop the stream and listeners cleanly. Startup failures (unreachable control
plane, rejected enrollment key) log an error and exit with code 1.

## Requirements

- Linux, root (or `CAP_NET_ADMIN`) because it manages `wgnet0`, routes and nftables.
- `wireguard-tools`, `iproute2`, `nftables` in `PATH` (`wg` must be able to read its config file).
- A reachable WGNet control plane and the enrollment key from `wgnet-cli key create`.

### Platform support

`wgnetd` builds on macOS (the portable pipe helper in `wgnet-core` removes the Linux-only
`pipe2` dependency), but its data-plane backend is Linux-only: kernel WireGuard and nftables are
programmed through `ip`, `wg` and `nft`. On macOS the daemon exits with
`kernel WireGuard backend is only available on Linux`. A native macOS agent needs a userspace
WireGuard backend (`wireguard-go` + `utun`) and a `pf` firewall adapter, which are not implemented
yet. The relay and CLI are fully usable on macOS.

## agent.yaml

```yaml
server: https://control.example.com     # control-plane base URL

enrollment_key: wgk_...                 # one-time key from wgnet-cli key create
region: local
name: node1
tags: [test]

interface: wgnet0
state_dir: /var/lib/wgnet               # state.json + wg.conf (0600)
public_port: 51820                      # shim direct probes/data
relay_port: 51822                       # relay delivery socket
wg_port: 51821                          # kernel WireGuard listen port
mtu: 1390
local_api: 127.0.0.1:51823              # status API for wgnet-cli status/peers
insecure: false                         # true only for self-signed relay certificates
relay_mode: auto                        # auto | udp | tcp
```

On first start the agent generates an X25519 key pair, enrolls with the key and stores the node
id, token, overlay IP and keys in `<state_dir>/state.json`. Later starts reuse that state and
just fetch the current config.

## Runtime behaviour

- **Config stream**: WebSocket to `/v1/stream`; status every 5 s; reconnect backoff 1 s → 30 s.
  The last applied config stays active while the control plane is unavailable.
- **Per-peer path**: private endpoint → kernel WireGuard endpoint `peerIP:51821`; watchdog
  demotes to the shim loopback after 3 stalled RX/TX windows and promotes back on a fresh direct
  probe. Public peers use the shim directly or through the relay (UDP first, WSS fallback).
- **Policy**: renders `table inet wgnet` with default deny on `wgnet0` plus compiled ingress
  rules from the control plane.
- **Local API** on `local_api`: `GET /status` and `GET /peers` (used by `wgnet-cli status` and
  `wgnet-cli peers`).
- **Periodic work**: peer probes and relay HELLO every 5 s, STUN every 60 s, relay JWT refresh
  every 10 min, status publication every 5 s.

State or WireGuard configuration is only changed by the agent; deleting `state.json` forces a new
enrollment (and consumes a new enrollment key).
