#!/usr/bin/env bash
set -euo pipefail

interface="eth1"
sender_ip="192.168.56.10"
receiver_ip="192.168.56.11"

sender_address=$(ip -4 -brief address show dev "$interface" to "$sender_ip/32")
if [[ -z $sender_address ]]; then
    echo "$interface arayüzünde $sender_ip adresi bulunamadı." >&2
    exit 1
fi
printf '%s\n' "$sender_address"

ping -I "$interface" -c 3 -W 2 "$receiver_ip"
tc qdisc show dev "$interface"
