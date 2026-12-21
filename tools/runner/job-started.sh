#!/bin/sh
# In the image, out of reach of pull requests, as jobs get the server's Docker.
if [ "$GITHUB_EVENT_NAME" != push ] || [ "$GITHUB_REF" != refs/heads/main ]; then
  echo "nanommo runner: refused a $GITHUB_EVENT_NAME on $GITHUB_REF," \
    "as it only deploys pushes to main" >&2
  exit 1
fi
