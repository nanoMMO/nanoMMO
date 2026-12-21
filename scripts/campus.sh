#!/bin/sh
# Opens a world's Campus Martius for some minutes, or closes it with 0, as in
# scripts/campus.sh Ember 10. This machine's clock has to match the servers'.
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
