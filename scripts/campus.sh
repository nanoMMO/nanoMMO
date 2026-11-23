#!/bin/sh
# Calls a world's Campus Martius open, out of its hours, for so many minutes
# from now, as an admin, such as "scripts/campus.sh Ember 10", or with 0 ends
# the call, leaving it to its hours. The call goes into Redis, which the campus
# reads each second, and which drops it once it's over. The time is this
# machine's, so its clock needs to be the servers'.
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
