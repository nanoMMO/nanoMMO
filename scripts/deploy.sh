#!/bin/sh
# Sends a commit to a server over SSH, with certificates from scripts/certificates.sh, and starts
# it there with release.sh.
set -eu

host=$1
certificates=$2
ref=${3:-HEAD}
public_host=${host#*@}

# One SSH connection, as ufw's limit refuses a sixth within 30 seconds.
git archive --format=tar --prefix=tls/ --add-file="$certificates/ca.crt" \
  --add-file="$certificates/server.crt" --add-file="$certificates/server.key" \
  --prefix= "$ref" | ssh "$host" "public_host=$public_host" '
  set -eu
  rm -rf nanommo.next
  mkdir nanommo.next
  tar -x -C nanommo.next
  public_host=$public_host nanommo.next/scripts/release.sh
'
