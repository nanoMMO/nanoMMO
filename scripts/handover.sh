#!/bin/sh
# Restarts a world from its newest image. Its players move to the next instance meanwhile.
set -eu

world=$1
next=$world-next

docker compose --profile next up -d --wait --no-deps "$next"
docker compose stop "$world"
docker compose up -d --wait --no-deps --force-recreate "$world"
docker compose --profile next stop "$next"
docker compose --profile next rm -f "$next"
