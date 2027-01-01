#!/bin/sh
# Runs cmake with the given arguments, up to three times. A download of a library that GitHub answers with an error 502
# ends CMake's attempts at the first one.
#   scripts/configure.sh --preset release
for wait in 15 45; do
  cmake "$@" && exit 0
  echo "configuring failed, next attempt in $wait s" >&2
  sleep "$wait"
done
exec cmake "$@"
