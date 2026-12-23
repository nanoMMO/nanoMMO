#!/bin/sh
# Starts the runner for the repository $1 with the registration token $2, from
# gh api -X POST repos/nenuadrian/nanoMMO/actions/runners/registration-token --jq .token
set -eu

cd "$(dirname "$0")"
RUNNER_URL=$1 RUNNER_TOKEN=$2 NANOMMO_USER="$(id -u):$(id -g)" \
  DOCKER_GROUP=$(stat -c %g /var/run/docker.sock) docker compose up -d --build
