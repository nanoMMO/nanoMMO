#!/bin/sh
# Runs on the server. Builds nanommo.next, renames it to nanommo if the tests pass, and starts it.
set -eu

cd "$(dirname "$0")/../.."
if [ -d nanommo ]; then
  cp nanommo/.env nanommo.next/
  # Keep the previous certificates if the release brings none.
  if [ ! -f nanommo.next/tls/server.key ]; then
    cp nanommo/tls/ca.crt nanommo/tls/server.crt nanommo/tls/server.key \
      nanommo.next/tls/
  fi
else
  # deploy.sh passes public_host.
  : "${public_host:?the first release on a server comes from deploy.sh}"
  # Generated secrets, readable by this user alone.
  (umask 077 && printf "%s\n" COMPOSE_FILE=compose.yaml:compose.prod.yaml \
    "NANOMMO_MYSQL_PASSWORD=$(openssl rand -hex 16)" \
    "NANOMMO_APP_KEY=base64:$(openssl rand -base64 32)" > nanommo.next/.env)
fi
grep -q "^NANOMMO_PUBLIC_HOST=" nanommo.next/.env ||
  echo "NANOMMO_PUBLIC_HOST=$public_host" >> nanommo.next/.env
# A failed build or test leaves the running release untouched. The flag replaces COMPOSE_PROFILES of
# .env, whose services the second build adds.
(cd nanommo.next && docker compose --profile next build && docker compose build)
if [ -d nanommo ]; then
  rm -rf nanommo.previous
  mv nanommo nanommo.previous
fi
mv nanommo.next nanommo
cd nanommo
# --force-recreate, or running containers keep the bind mounts of nanommo.previous. The worlds
# follow one by one, with a handover of their players.
docker compose up -d --wait --force-recreate \
  $(docker compose config --services | grep -vx -e server -e frost)
scripts/handover.sh server
scripts/handover.sh frost
