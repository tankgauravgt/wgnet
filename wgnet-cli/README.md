# wgnet-cli

Management CLI for the WGNet control plane and for inspecting a locally running `wgnet-agent`.
It does not run the agent itself — the daemon is the separate `wgnet-agent` binary.

## Build

```sh
cmake -S .. -B ../build -DCMAKE_BUILD_TYPE=Release
cmake --build ../build --target wgnet-cli -j"$(nproc)"
```

Output: `../build/bin/wgnet-cli`. Requires `wgnet-core`, Boost 1.83 (`program_options`, `json`,
`url`, `system`) and OpenSSL 3.

## Global options

```text
wgnet-cli [--server URL] [--json] <command> [options]
```

- `--server URL` overrides the control-plane URL (otherwise the stored session is used).
- `--json` prints raw JSON for list commands where applicable.

## Commands

| Command | Description |
| --- | --- |
| `login --email E --password P` | Authenticate and store the bearer token in `~/.wgnet/config.yaml` |
| `logout` | Remove the stored token |
| `network list` / `network create NAME` | List or create tenants; created networks become the selected network |
| `key create [--expires-hours N]` | Create a one-time enrollment key (`wgk_...`) for the selected network |
| `node list` | List nodes with overlay IP, status and path (`direct`, `relay`, …) |
| `node revoke ID` / `node delete ID` | Revoke, then delete a node (delete requires prior revoke) |
| `policy get` / `policy apply FILE` | Show or replace the tenant ingress policy (YAML/JSON) |
| `relay list` | List the relay directory known to the control plane |
| `join --key K --region R --name N --tags a,b [--insecure] [--agent-config PATH]` | Write an `agent.yaml` for `wgnet-agent` |
| `status` / `peers` | Query the local agent's loopback API (`127.0.0.1:51823`, override with `WGNET_LOCAL_API_URL`) |

## Example

```sh
wgnet-cli --server https://control.example.com login --email admin@example.com --password '...'
wgnet-cli network create demo
wgnet-cli key create --expires-hours 24 > /tmp/enroll.key
wgnet-cli join --key "$(cat /tmp/enroll.key)" --region local --name node1 --tags test
# copy agent.yaml to the node and run: wgnet-agent --config /etc/wgnet/agent.yaml
wgnet-cli node list
wgnet-cli status          # only works on a host where wgnet-agent is running
```

The session file (`~/.wgnet/config.yaml`) stores the server URL, bearer token and selected
network id with `0600` permissions.
