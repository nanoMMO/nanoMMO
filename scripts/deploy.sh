#!/bin/sh
# Sends a commit and the certificates to a server over SSH, where release.sh builds and starts it.
set -eu

host=$1
certificates=$2
ref=${3:-HEAD}
public_host=${host#*@}

# A single SSH connection, since ufw's limit rejects the sixth within 30 s.
git archive --format=tar --prefix=tls/ --add-file="$certificates/ca.crt" \
  --add-file="$certificates/server.crt" --add-file="$certificates/server.key" \
  --prefix= "$ref" | ssh "$host" "public_host=$public_host" '
  set -eu
  rm -rf nanommo.next
  mkdir nanommo.next
  tar -x -C nanommo.next
  public_host=$public_host nanommo.next/scripts/release.sh
'
