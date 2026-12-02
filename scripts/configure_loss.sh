#!/usr/bin/env bash
set -euo pipefail

interface="eth1"
handle="10:"

if [[ $# -ne 1 ]]; then
    echo "Kullanım: $0 {0|1|5|10}" >&2
    exit 1
fi

loss=$1
case "$loss" in
    0|1|5|10) ;;
    *)
        echo "Kayıp oranı 0, 1, 5 veya 10 olmalı. Yüzde işareti kullanma." >&2
        exit 1
        ;;
esac

qdiscs=$(tc qdisc show dev "$interface")

if [[ $qdiscs == *"qdisc netem $handle root"* ]]; then
    if [[ $loss == 0 ]]; then
        sudo tc qdisc del dev "$interface" root handle "$handle"
    else
        sudo tc qdisc change dev "$interface" root handle "$handle" netem loss "${loss}%"
    fi
elif [[ $loss != 0 ]]; then
    sudo tc qdisc add dev "$interface" root handle "$handle" netem loss "${loss}%"
fi

tc qdisc show dev "$interface"
