# Versions and dependencies

## Versions

The game has one version, for the client and all the servers, set by `project(nanommo VERSION ...)`
in the top `CMakeLists.txt`. CMake writes it into `common/protocol/version.h`, in the build folder, from
`common/protocol/version.h.in`, as it configures the build, so the code has it as `nanommo::kVersion`.

- The client shows it in the bottom right corner of the login screen.
- The client, the login server and the world server print it first thing as they start,
  in a line like `nanommo server: version 0.59.0`.
- Each world server's metrics carry it, as the `version` label of `nanommo_build_info`, which is
  always 1. While a deploy hands the worlds over one at a time, `nanommo_build_info` shows which of
  them run the new version.

A version is MAJOR.MINOR.PATCH, after [Semantic Versioning](https://semver.org/). While the major
version is 0, each episode's code is a minor version, 0.59.0 for episode 59's, and a patch fixes a
minor version without changing what the client and the servers say to each other.

The client sends its version with each login (`LoginRequest.version`), and the login server lets
it in when its major and minor version match the servers' (`Compatible`). It turns any
other away, with an error that names the version to get, and a client from before versions, which
sends none, is told it's too old. The error is English, in `LoginReply`'s `error`, as every client
reads it there, and from 0.96.0 it's a sentence too, in `why`, which a client of 0.96.0 or later
says in its player's language. So a deploy that changes the minor version turns away the
clients built before it, at their next login.

## Releases

A release changes the version in `CMakeLists.txt`, adds it to `CHANGELOG.md`, with its date and
what changed, and tags its commit `v` and the version, such as `v0.59.0`.

## GitHub releases

A version's tag, pushed to the public repository, builds the version's release on GitHub Actions
(`.github/workflows/release.yml`). It's a different thing from `scripts/release.sh`, which deploys
a commit to a server from its source ([Deployment](deployment.md)). The workflow checks first that
the tag names the version in `CMakeLists.txt`, as `v0.115.0` names 0.115.0, which stops a tag on
the wrong commit before it builds. The release's notes are the version's section of `CHANGELOG.md`,
with its links pointing at the docs at the tag, which `scripts/release-notes.sh` prints on a laptop
as it does in the workflow.

```bash
scripts/release-notes.sh 0.115.0
```

The `linux` job builds the servers' images for both processors on GitHub's runners, on
`ubuntu-24.04` for amd64 and `ubuntu-24.04-arm` for arm64, from the Dockerfile's stages, once the
tests pass there, and pushes them to GitHub's container registry. It packs the servers' programs
and the client for Linux on the same runners, while the `web` job builds the client for a browser.
The `images` job joins the two builds of an image in a manifest list, from which Docker pulls the
one for its own processor.

| Image | What it runs |
|---|---|
| `ghcr.io/nenuadrian/nanommo/server` | A world, or its Campus Martius |
| `ghcr.io/nenuadrian/nanommo/login` | The login server |
| `ghcr.io/nenuadrian/nanommo/saver` | The saver |
| `ghcr.io/nenuadrian/nanommo/gateway` | The gateway that takes browsers' pages to the servers |
| `ghcr.io/nenuadrian/nanommo/certificates` | `scripts/certificates.sh`, which makes the authority and the servers' certificate |
| `ghcr.io/nenuadrian/nanommo/migrations` | Flyway with `db/` in it (`db/Dockerfile`) |

An image's tags are its version, such as `0.115.0`, `latest` for the newest release, and
`0.115.0-amd64` and `0.115.0-arm64` for one processor's build.

```bash
docker buildx imagetools inspect ghcr.io/nenuadrian/nanommo/server:0.115.0
```

The release holds these files, with the source's archives, which GitHub adds.

| File | What it holds |
|---|---|
| `compose.yaml`, `env.example` | The game from the release's images, on a machine of your own ([From a release](deployment.md#from-a-release)) |
| `nanommo-server-0.116.0-linux-amd64.tar.gz`, `nanommo-server-0.116.0-linux-arm64.tar.gz` | The servers' programs for a Linux machine without Docker, built on Ubuntu 26.04, with the content, the migrations, `scripts/certificates.sh` and a README |
| `nanommo-0.116.0-linux-amd64.tar.gz`, `nanommo-0.116.0-linux-arm64.tar.gz` | The client for Linux, built on Ubuntu 24.04, with the folders it reads and a README ([Download it](getting-started.md#download-it)) |
| `nanommo-0.116.0-web.zip` | The client for a browser, with `index.html` and a README ([The release zip](web.md#the-release-zip)) |
| `SHA256SUMS` | The SHA-256 of the files above |

### Checking a download

`SHA256SUMS` shows that a file arrived as it was built, and an attestation shows that this
repository's workflow built it. The release has an attestation of the files' provenance, which
names the workflow, the commit and the repository that built them, signed with Sigstore, and GHCR
keeps one beside each image. GitHub's CLI checks them.

```bash
sha256sum --ignore-missing -c SHA256SUMS
gh attestation verify nanommo-server-0.115.0-linux-arm64.tar.gz -R nenuadrian/nanoMMO
gh attestation verify oci://ghcr.io/nenuadrian/nanommo/server:0.115.0 -R nenuadrian/nanoMMO
```

GitHub stores attestations for public repositories, and for private ones on GitHub Enterprise
Cloud alone. The workflow makes them in the public repository, and a rehearsal in the private one
releases without them.

### Making one

The private repository gets the same tags as the public one, and a tag builds in the public one
alone, where Actions' minutes are free. A run by hand builds in either and makes a draft release on
the commit it ran on, which the repository's collaborators see and the public doesn't. Its images
go to the repository's own names, `ghcr.io/nenuadrian/nanommo-dev/*` from the private one, apart
from the public's. GitHub runs a workflow by hand once its file is on the repository's default
branch.

```bash
gh workflow run release.yml --ref ep115/end -R nenuadrian/nanoMMO-dev
```

GitHub starts no workflow for a push of more than three tags, while releasing an episode pushes
its steps' tags with `--follow-tags`. The version's tag is made once the episode is pushed, and
goes in a push of its own.

```bash
git push --follow-tags public
git tag -a v0.115.0 -m "nanoMMO 0.115.0" && git push public v0.115.0
```

GHCR starts a user's new packages private, which leaves the images of the first release private
until their packages are made public in their settings, once.

## Dependencies

Each dependency is pinned, so that a build is the same from one day to the next. The C++ libraries
are pinned to a release, a tag or a commit, each with the SHA-256 of what CMake downloads
(`URL_HASH`), the images to their tags, the actions to their versions, and the website's and the
storyteller's packages in `composer.lock` and `requirements-server.txt`.

`scripts/dependencies.py` lists the libraries `CMakeLists.txt` fetches from GitHub, the version each
is pinned to, and the newest, which is the latest release, or the newest tag that's a version, for a
library without releases, or the newest commit, for one pinned to a commit. With `--update`, it
writes the newest into `CMakeLists.txt`, with its hash. It reads `GITHUB_TOKEN`, when it's set, for
GitHub's higher limit on requests.

```bash
scripts/dependencies.py             # what's behind
scripts/dependencies.py --update    # moves each to its newest, pinned by its hash
```

These run once a week, in the public repository.

- Dependabot (`.github/dependabot.yml`) opens a pull request for each kind of dependency it can
  read with a newer version. The kinds are the actions, the images in the Dockerfiles and the
  compose files, the website's PHP packages and the storyteller's Python ones. The minor and patch
  updates of a kind go in one pull request, and each major update in one of its own.
- The Dependencies workflow (`.github/workflows/dependencies.yml`) runs
  `scripts/dependencies.py --update` and opens a pull request, `dependencies/cmake`, with what it
  changed, or brings the open one up to date. A pull request opened with the workflow's token starts
  no workflows, so it starts CI on the branch by hand. It needs the repository's Actions settings to
  allow GitHub Actions to create pull requests.

CI checks each pull request like any other. The updates that pass go into the game in the next
episode, as a commit of their own, and the pull request is closed.
