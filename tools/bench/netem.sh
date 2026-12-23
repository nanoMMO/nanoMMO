#!/usr/bin/env bash
set -euo pipefail

delay=${1:-50}
loss=${2:-0}

# With offload, netem drops whole large writes and not single packets.
ethtool -K eth0 tso off gso off
# The default queue limit of 1000 packets would drop more.
tc qdisc replace dev eth0 root netem delay "${delay}ms" loss "${loss}%" \
  limit 100000
tc qdisc show dev eth0
