#!/bin/sh
# Builds and starts the release in nanommo.next, which becomes nanommo once its tests pass.
set -eu

cd "$(dirname "$0")/../.."
if [ -d nanommo ]; then
  cp nanommo/.env nanommo.next/
  # A release without certificates keeps the ones the release before has.
  if [ ! -f nanommo.next/tls/server.key ]; then
    cp nanommo/tls/ca.crt nanommo/tls/server.crt nanommo/tls/server.key \
      nanommo.next/tls/
  fi
else
  # The first release on a server needs the server's address, from deploy.sh.
  : "${public_host:?the first release on a server comes from deploy.sh}"
  # The password and the key are for this user alone.
  (umask 077 && printf "%s\n" COMPOSE_FILE=compose.yaml:compose.prod.yaml \
    "NANOMMO_MYSQL_PASSWORD=$(openssl rand -hex 16)" \
    "NANOMMO_APP_KEY=base64:$(openssl rand -base64 32)" > nanommo.next/.env)
fi
grep -q "^NANOMMO_PUBLIC_HOST=" nanommo.next/.env ||
  echo "NANOMMO_PUBLIC_HOST=$public_host" >> nanommo.next/.env
# A build or a test that fails leaves the running release as it is.
(cd nanommo.next && docker compose --profile next build)
if [ -d nanommo ]; then
  rm -rf nanommo.previous
  mv nanommo nanommo.previous
fi
mv nanommo.next nanommo
cd nanommo
# A container left running would keep the folder it started from, now nanommo.previous.
# The worlds start again one at a time, for their players to play on.
docker compose up -d --wait --force-recreate \
  $(docker compose config --services | grep -vx -e server -e frost)
scripts/handover.sh server
scripts/handover.sh frost
