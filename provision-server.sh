#!/bin/bash
set -uo pipefail

SERVER_TYPE="cx43"
FALLBACK_TYPE="cx43"
IMAGE="ubuntu-26.04"
LOCATION="hel1"
SSH_KEY="macbook_air"
ROLE="${ROLE:-master}"
DELAY_MEAN="${DELAY_MEAN:-5}"
DELAY_STD="${DELAY_STD:-2}"

NETWORK_NAME="k8s-vnet"
NETWORK_RANGE="10.0.0.0/16"
SUBNET_RANGE="10.0.0.0/24"
FIREWALL_NAME="k8s-fw"

check_prereqs() {
    command -v hcloud >/dev/null || { echo "hcloud CLI not found. Install it first."; exit 1; }
    command -v jq >/dev/null || { echo "jq not found. Install it first."; exit 1; }
    hcloud context active >/dev/null 2>&1 || { echo "No active hcloud context. Run: hcloud context create <name>"; exit 1; }
    hcloud ssh-key describe "$SSH_KEY" >/dev/null 2>&1 || { echo "SSH key $SSH_KEY not found in Hetzner."; exit 1; }
    ZONE=$(hcloud location describe "$LOCATION" -o json | jq -r '.network_zone // empty')
    [[ -n $ZONE ]] || { echo "Could not read the network zone for $LOCATION."; exit 1; }
}

ensure_network() {
    if hcloud network describe "$NETWORK_NAME" >/dev/null 2>&1; then
        local existing
        existing=$(hcloud network describe "$NETWORK_NAME" -o json | jq -r '.subnets[0].network_zone // empty')
        if [[ -n $existing && $existing != "$ZONE" ]]; then
            echo "$NETWORK_NAME is in zone $existing; $LOCATION is in $ZONE. Aborting."
            exit 1
        fi
        return 0
    fi
    echo "Creating network $NETWORK_NAME ($NETWORK_RANGE, subnet $SUBNET_RANGE in $ZONE)..."
    hcloud network create --name "$NETWORK_NAME" --ip-range "$NETWORK_RANGE" >/dev/null || { echo "Network create failed."; exit 1; }
    hcloud network add-subnet --type cloud --network-zone "$ZONE" --ip-range "$SUBNET_RANGE" "$NETWORK_NAME" >/dev/null || { echo "Subnet create failed."; exit 1; }
}

ensure_firewall() {
    hcloud firewall describe "$FIREWALL_NAME" >/dev/null 2>&1 && return 0
    echo "Creating firewall $FIREWALL_NAME (inbound SSH and Tailscale UDP 41641)..."
    hcloud firewall create --name "$FIREWALL_NAME" >/dev/null || { echo "Firewall create failed."; exit 1; }
    hcloud firewall add-rule --direction in --protocol tcp --port 22 \
        --source-ips 0.0.0.0/0,::/0 --description "SSH" "$FIREWALL_NAME" >/dev/null || { echo "Firewall rule failed."; exit 1; }
    hcloud firewall add-rule --direction in --protocol udp --port 41641 \
        --source-ips 0.0.0.0/0,::/0 --description "Tailscale direct" "$FIREWALL_NAME" >/dev/null || { echo "Firewall rule failed."; exit 1; }
}

normal_delay() {
    awk -v m="$DELAY_MEAN" -v s="$DELAY_STD" -v seed="$RANDOM$RANDOM" 'BEGIN {
        srand(seed + 0)
        u1 = rand(); u2 = rand()
        if (u1 < 1e-12) u1 = 1e-12
        z = sqrt(-2 * log(u1)) * cos(2 * 3.141592653589793 * u2)
        d = m + s * z
        if (d < 1) d = 1
        printf "%.2f", d
    }'
}

random_suffix() {
    LC_ALL=C tr -dc 'a-z0-9' </dev/urandom | head -c 6
}

unique_name() {
    local name
    while true; do
        name="$ROLE-$(random_suffix)"
        hcloud server describe "$name" >/dev/null 2>&1 || break
    done
    echo "$name"
}

show_server() {
    local name=$1 json ip
    json=$(hcloud server describe "$name" -o json)
    ip=$(echo "$json" | jq -r '.public_net.ipv4.ip // "-"')
    echo ""
    echo "Server:       $name"
    echo "Public IPv4:  $ip"
    echo "Private IPv4: $(echo "$json" | jq -r '.private_net[0].ip // "-"')"
    echo "Location:     $(echo "$json" | jq -r '.datacenter.location.name // "-"')"
    echo "SSH:          ssh root@$ip"
}

try_create() {
    local type=$1 name output
    name=$(unique_name)
    echo "[$(date '+%H:%M:%S')] Creating $name ($type, $IMAGE, $LOCATION)..."
    if output=$(hcloud server create --name "$name" --type "$type" --image "$IMAGE" \
            --location "$LOCATION" --ssh-key "$SSH_KEY" \
            --network "$NETWORK_NAME" --firewall "$FIREWALL_NAME" \
            --label "role=$ROLE" 2>&1); then
        echo "$output"
        echo "$type instance issued."
        show_server "$name"
        return 0
    fi
    echo "$output"
    return 1
}

main() {
    check_prereqs
    ensure_network
    ensure_firewall

    local attempt=0 delay
    while true; do
        attempt=$((attempt + 1))
        echo "--- Attempt $attempt ---"
        try_create "$SERVER_TYPE" && exit 0
        try_create "$FALLBACK_TYPE" && exit 0
        delay=$(normal_delay)
        echo "Both types failed. Retrying in ${delay}s..."
        sleep "$delay"
    done
}

main
