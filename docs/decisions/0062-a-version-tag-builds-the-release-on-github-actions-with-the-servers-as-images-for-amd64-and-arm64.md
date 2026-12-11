# 62. A version tag builds the release on GitHub Actions, with the servers as images for amd64 and arm64

## Status

Accepted

## Context

Since episode 59 a version has had a tag, `v` and the version
([0020](0020-one-version-for-the-whole-game.md)), and the public repository had no release on
GitHub to go with it. Running the game meant building it, as
[Getting started](../getting-started.md) does on a laptop and as a deploy does on our server, where
`scripts/release.sh` builds the images from the source, which takes about fifteen minutes on 2 vCPUs
([0016](0016-deploy-with-compose-to-one-server.md)). CI built the servers' images on each push and
kept none of them.

Episode 115 starts the episodes that make downloads of the game, with the servers first, for
someone who wants a server of their own without the toolchain, on a machine with either an Intel or
an Arm processor.

## Decision

- **A tag builds the release.** A tag `v` and the version, pushed to the public repository, starts
  `.github/workflows/release.yml`, which stops unless the tag names the version in `CMakeLists.txt`.
  The release's notes are the version's section of `CHANGELOG.md`, from
  `scripts/release-notes.sh`, with its links made absolute at the tag. A run by hand, in either
  repository, makes a draft. The private repository gets the same tags and builds none of them.
- **Images for both processors.** The `linux` job builds the `server`, `login`, `saver`, `gateway`
  and `certificates` targets of the Dockerfile, and `db/Dockerfile`'s migrations, natively on
  `ubuntu-24.04` for amd64 and on `ubuntu-24.04-arm` for arm64, with ccache's files kept as CI keeps
  them. The images copy their programs from the `test` stage, as before, which ties an image to a
  build whose tests passed. They go to GHCR as `<name>:<version>-<arch>`, and the `images` job joins
  the two in a manifest list under `<version>`, and `latest` on a tag. Their names are
  `ghcr.io/<owner>/<repository>/<name>`, in lower case, which keeps the private repository's
  rehearsals apart from the public's releases.
- **Self-hosting from the release.** The release carries `deploy/compose.yaml` and `env.example`,
  which run the game, the gateway and their databases from the images. `.env` names the version, the
  images, `NANOMMO_PUBLIC_HOST` and MySQL's password, and the certificates are signed for
  `NANOMMO_PUBLIC_HOST`. The storyteller, the website, ClickHouse and the monitoring stay in the
  repository's own `compose.yaml`.
- **The servers' programs, checksums and provenance.** The `server-package` stage writes the
  programs out of the same build, and the release has them as
  `nanommo-server-<version>-linux-<arch>.tar.gz`, with the content and the migrations, beside
  `SHA256SUMS`. In the public repository, `actions/attest-build-provenance` signs a statement of the
  files' provenance and one for the index of each image, which GHCR keeps beside it.

## Alternatives considered

- Building arm64 on an amd64 runner with QEMU, through `docker buildx --platform`. One runner
  builds both, while the C++ for arm64 compiles at an emulator's pace, and a cold build of protobuf
  and Abseil may not fit in a job's time.
- Keeping the servers as a build from the source, as deploys are
  ([0016](0016-deploy-with-compose-to-one-server.md)). It suits our server, which has the
  repository, and asks a self-hoster for the toolchain and a quarter of an hour.
- Flyway mounting `./db`, as the repository's Compose file has it. A machine that downloaded the
  release has no `db/`, and on the first try in episode 115 Flyway migrated an empty folder, and
  the login server refused logins on a missing table. Letting `db/` into the game's build context,
  for a stage of the Dockerfile, would build the C++ again for a new migration.
- Docker Hub in place of GHCR, which wasn't weighed. GHCR takes the job's own token, and links a
  package to its repository.

## Consequences

- A release is a push of the tag and a wait for the runners, and the deploy to our own server stays
  as it was.
- GitHub starts no workflow for a push of more than three tags, so a version's tag goes in a push of
  its own, after the episode's steps.
- GitHub stores attestations for public repositories and for private ones on Enterprise Cloud
  alone, which leaves the private repository's rehearsals without them.
- GHCR starts a user's packages private, and each image is made public once, after the first
  release.
- The Compose file from a release has no next instances, and a newer release restarts the worlds,
  which sends their players to the login screen.
- The servers' programs need Ubuntu 26.04's libraries. The clients come in the next episodes, with
  a downloaded client that has to find its server and trust its authority.
