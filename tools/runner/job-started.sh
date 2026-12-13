#!/bin/sh
# Runs before each job, from the runner's image, out of reach of pull requests.
# The runner has the server's Docker, which is why it takes deploys of pushes to
# main alone and fails others before their first step.
if [ "$GITHUB_EVENT_NAME" != push ] || [ "$GITHUB_REF" != refs/heads/main ]; then
  echo "nanommo runner: refused a $GITHUB_EVENT_NAME on $GITHUB_REF," \
    "as it only deploys pushes to main" >&2
  exit 1
fi
