# Runner

GitHub's self-hosted Actions runner with Docker Compose, in a container on the game's server. It runs
the `deploy` job of `.github/workflows/ci.yml` for pushes to `main`, through the server's Docker socket.

| File | Role |
|---|---|
| `start.sh` | Builds and starts the container, with the repository's URL and a registration token |
| `compose.yaml` | A separate Compose project, `nanommo-runner`, which a deploy of the game doesn't restart |
| `entrypoint.sh` | Registers the runner on its first start, then waits for jobs |
| `job-started.sh` | Refuses jobs other than pushes to `main` |

```bash
token=$(gh api -X POST repos/nanoMMO/nanoMMO/actions/runners/registration-token --jq .token)
ssh debian@203.0.113.7 "nanommo/tools/runner/start.sh https://github.com/nanoMMO/nanoMMO $token"
gh variable set NANOMMO_DEPLOY --body true --repo nanoMMO/nanoMMO
```

The token lasts an hour, and the container keeps its registration through restarts. The job is skipped
unless `NANOMMO_DEPLOY` is `true`. [Deploying on push](../../docs/deployment.md#deploying-on-push) has
the details, with the security of a runner on a public repository.
