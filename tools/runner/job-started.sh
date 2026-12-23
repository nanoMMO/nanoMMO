#!/bin/sh
# Part of the image, so pull requests can't change it. Jobs have access to the server's Docker.
if [ "$GITHUB_EVENT_NAME" != push ] || [ "$GITHUB_REF" != refs/heads/main ]; then
  echo "nanommo runner: refused a $GITHUB_EVENT_NAME on $GITHUB_REF," \
    "as it only deploys pushes to main" >&2
  exit 1
fi
