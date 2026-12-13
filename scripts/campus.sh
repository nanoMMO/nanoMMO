#!/bin/sh
# Calls a world's Campus Martius open for the minutes given, as an admin, as in
# "scripts/campus.sh Ember 10", or ends the call with 0. The call goes through
# Redis on this machine's clock, which has to match the servers'.
set -eu

world=$1
minutes=$2

if [ "$minutes" -eq 0 ]; then
  docker compose exec -T redis redis-cli DEL "campus:$world" > /dev/null
  echo "Campus Martius in $world keeps to its hours now"
  exit 0
fi
closes=$(($(date +%s) + minutes * 60))
docker compose exec -T redis redis-cli SET "campus:$world" "$closes" EXAT "$closes" > /dev/null
echo "Campus Martius in $world is open for $minutes minutes"
