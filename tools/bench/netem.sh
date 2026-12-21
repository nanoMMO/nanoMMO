#!/usr/bin/env bash
set -euo pipefail

delay=${1:-50}
loss=${2:-0}

# Without this, netem drops big writes whole, before they're cut into packets.
ethtool -K eth0 tso off gso off
# By default, netem drops packets past a thousand waiting.
tc qdisc replace dev eth0 root netem delay "${delay}ms" loss "${loss}%" \
  limit 100000
tc qdisc show dev eth0
