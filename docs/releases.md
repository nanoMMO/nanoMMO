# Versions and dependencies

## Versions

The client and all servers share one version, set by `project(nanommo VERSION ...)` in the top
`CMakeLists.txt`. CMake configures `common/protocol/version.h.in` into `common/protocol/version.h`
in the build folder, which gives the code `nanommo::kVersion`.

| Where | Shows the version as |
|---|---|
| client login screen | text in the bottom right corner |
| client, login server, world server | the first line at start, such as `nanommo server: version 0.59.0` |
| world server metrics | the `version` label of `nanommo_build_info`, always 1, which shows which worlds run the new version during a rolling deploy |

Versions are MAJOR.MINOR.PATCH, after [Semantic Versioning](https://semver.org/). While the major
version is 0, each episode's code is a minor version (0.59.0 for episode 59), and a patch fixes a
minor version without changing the protocol between client and servers.

A login has the version of the client (`LoginRequest.version`), and the login server accepts
it when major and minor match the servers' (`Compatible`). Other versions are refused with an error
that names the version to get, and a client from before versions, which sends none, is told it is
too old. The error is English, in the `error` field of `LoginReply`, which all clients read, and from
0.96.0 also a sentence in `why`, which clients of 0.96.0 or later show in their player's language. A
deploy that changes the minor version therefore refuses older clients at their next login. The reply has the
version of the servers too, which newer clients show with the way to the newest client
([Accounts](accounts.md)).

## Releases

A release changes the version in `CMakeLists.txt`, adds it to `CHANGELOG.md` with the date and
changes, and tags the commit `v` plus the version, such as `v0.59.0`.

## GitHub releases

A version tag pushed to the public repository builds the release on GitHub Actions
(`.github/workflows/release.yml`). This is separate from `scripts/release.sh`, which deploys a commit
to a server from source ([Deployment](deployment.md)). The workflow first checks that the tag names
the version in `CMakeLists.txt`, as `v0.115.0` names 0.115.0, which stops a tag on the wrong commit
before it builds. The release notes are the version's section of `CHANGELOG.md`, with links pointed
at the docs at the tag, and `scripts/release-notes.sh` prints them locally as the workflow does.

```bash
scripts/release-notes.sh 0.115.0
```

| Job | Does |
|---|---|
| `linux` | once the tests pass, builds the server images from the Dockerfile stages on `ubuntu-24.04` (amd64) and `ubuntu-24.04-arm` (arm64), pushes them to GitHub's container registry, and packs the server programs and the Linux client on the same runners |
| `web` | builds the browser client |
| `windows` | packs the Windows client with OpenSSL and the C++ runtime beside it, and starts it once |
| `macos` | packs the macOS client as an app on `macos-15` (arm64) and `macos-15-intel` (amd64), without MySQL's library and libsodium, which the servers alone use, signs it ad hoc, and checks that it links macOS libraries alone |
| `images` | joins the two builds of each image into a manifest list, from which Docker pulls the one for the processor it runs on |

The packed clients are built with `NANOMMO_PACKAGE`, which starts their Server field at
`nanommo-live.nenuadrian.com`. `client/assets/authorities/` has the certificate of that server's authority, in a file
named after the address as in the player's folder
([decision 75](decisions/0075-a-downloaded-client-starts-at-our-server-and-ships-its-authority.md)). A release for other
servers sets `-DNANOMMO_SERVER=play.example.com` and adds the authority of that server.

| Image | Runs |
|---|---|
| `ghcr.io/nanommo/nanommo/server` | A world, or a Campus Martius |
| `ghcr.io/nanommo/nanommo/login` | The login server |
| `ghcr.io/nanommo/nanommo/saver` | The saver |
| `ghcr.io/nanommo/nanommo/gateway` | The gateway that takes browsers' pages to the servers |
| `ghcr.io/nanommo/nanommo/certificates` | `scripts/certificates.sh`, which makes the authority and the servers' certificate |
| `ghcr.io/nanommo/nanommo/migrations` | Flyway with `db/` in it (`db/Dockerfile`) |

Image tags are the version, such as `0.115.0`, `latest` for the newest release, and `0.115.0-amd64`
and `0.115.0-arm64` for a single processor.

```bash
docker buildx imagetools inspect ghcr.io/nanommo/nanommo/server:0.115.0
```

The release holds these files, beside the source archives GitHub adds.

| File | What it holds |
|---|---|
| `compose.yaml`, `env.example` | The game from the release's images, on your machine ([From a release](deployment.md#from-a-release)) |
| `nanommo-server-0.116.0-linux-amd64.tar.gz`, `nanommo-server-0.116.0-linux-arm64.tar.gz` | The servers' programs for a Linux machine without Docker, built on Ubuntu 26.04, with the content, the migrations, `scripts/certificates.sh` and a README |
| `nanommo-0.116.0-linux-amd64.tar.gz`, `nanommo-0.116.0-linux-arm64.tar.gz` | The client for Linux, built on Ubuntu 24.04, with the folders it reads, the content sealed in `content.pack` ([The content pack](content.md#the-content-pack)), and a README ([Download it](getting-started.md#binaries)) |
| `nanommo-0.118.80-windows-amd64.zip` | The client for Windows 10 and 11, with a README |
| `nanommo-0.118.80-macos-arm64.zip`, `nanommo-0.118.80-macos-amd64.zip` | `nanoMMO.app` for macOS 15 and newer, on Apple silicon and on Intel, with a README |
| `nanommo-0.116.0-web.zip` | The client for a browser, with `index.html` and a README ([The release zip](web.md#the-release-zip)) |
| `SHA256SUMS` | The SHA-256 of the files above |

### Checking a download

`SHA256SUMS` shows that a file arrived as built, and an attestation shows that this repository's
workflow built it. The release has a Sigstore-signed provenance attestation for the files, naming the
workflow, commit and repository, and GHCR keeps one beside each image. GitHub's CLI checks them.

```bash
sha256sum --ignore-missing -c SHA256SUMS
gh attestation verify nanommo-server-0.115.0-linux-arm64.tar.gz -R nanoMMO/nanoMMO
gh attestation verify oci://ghcr.io/nanommo/nanommo/server:0.115.0 -R nanoMMO/nanoMMO
```

GitHub stores attestations for public repositories, and for private ones on GitHub Enterprise Cloud
alone. The workflow makes them in the public repository, while a rehearsal in the private one
releases without them.

### Making one

The private repository gets the same tags as the public one, and tags build in the public one,
where Actions minutes are free. A manual run builds in either repository and makes a draft release
on that commit, visible to collaborators. The images go to the repository's names,
`ghcr.io/nanommo/nanommo-dev/*` from the private one. GitHub allows manual runs once the workflow
file is on the default branch.

```bash
gh workflow run release.yml --ref ep115/end -R nenuadrian/nanoMMO-dev
```

GitHub starts no workflow for a push of more than three tags, and releasing an episode pushes the
step tags with `--follow-tags`. The version tag is made after the episode is pushed, in a separate
push.

```bash
git push --follow-tags public
git tag -a v0.115.0 -m "nanoMMO 0.115.0" && git push public v0.115.0
```

GHCR creates new packages as private, which leaves the first release's images private
until their packages are made public in their settings, once.

## Dependencies

Dependencies are pinned, which keeps builds reproducible from day to day.

| Dependency | Pinned by |
|---|---|
| C++ libraries | a release, tag or commit, with the SHA-256 of the download (`URL_HASH`) |
| images | tag |
| actions | version |
| website packages | `composer.lock` |
| storyteller packages | `requirements-server.txt` |

`scripts/dependencies.py` lists the libraries that `CMakeLists.txt` fetches from GitHub, the pinned
version of each, and the newest, which is the latest release, or the newest version tag for a library
without releases, or the newest commit for one pinned to a commit. `--update` writes the newest into
`CMakeLists.txt` with the hash. It reads `GITHUB_TOKEN`, when set, for GitHub's higher request limit.

```bash
scripts/dependencies.py             # what's behind
scripts/dependencies.py --update    # moves each to the newest, pinned by hash
```

These run weekly in the public repository.

- Dependabot (`.github/dependabot.yml`) opens pull requests for the ecosystems it reads, which are
  the actions, the images in the Dockerfiles and compose files, the website PHP packages and the
  storyteller Python packages. Minor and patch updates of an ecosystem share one pull request, and
  major updates get one each.
- The Dependencies workflow (`.github/workflows/dependencies.yml`) runs
  `scripts/dependencies.py --update` and opens the `dependencies/cmake` pull request with the
  changes, or updates the open one. A pull request opened with the workflow token starts no
  workflows, which is why it starts CI on the branch by hand. It needs the repository's Actions
  settings to allow GitHub Actions to create pull requests.

CI checks these pull requests like others. Updates that pass go into the next episode with a commit
each, and the pull request is closed.
