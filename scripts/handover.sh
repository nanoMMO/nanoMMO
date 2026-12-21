#!/bin/sh
# Starts a world again from its newest image while its players play on in its next instance.
set -eu

world=$1
next=$world-next

docker compose --profile next up -d --wait --no-deps "$next"
docker compose stop "$world"
docker compose up -d --wait --no-deps --force-recreate "$world"
docker compose --profile next stop "$next"
docker compose --profile next rm -f "$next"
