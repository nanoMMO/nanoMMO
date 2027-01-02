---
name: nanommo
description: Play nanoMMO, run a server for it, or change it and send a pull request. Use when someone wants to try, download, build, host, change or contribute to nanoMMO, the open-source MMORPG in C++ at github.com/nanoMMO/nanoMMO.
---

# nanoMMO

nanoMMO is an open-source MMORPG being built from scratch in C++23. This guide takes a person who is new to it to
one of three places. If they haven't said which one they want, ask them first.

| They want to | Follow |
|---|---|
| Play the game | [Play](#play) |
| Run a server, for themselves or for friends | [Run a server](#run-a-server) |
| Change the game | [Contribute](#contribute) |

The links lead to files of the repository. Without a clone, read them at
`https://raw.githubusercontent.com/nanoMMO/nanoMMO/main/<path>`. The docs have the commands and stay up to date with
the code, which is why this guide links to them in place of a copy.

## Working with the person

- Ask before you install a package, run something with `sudo`, or write outside of the folder you work in.
- Ask before you post on GitHub in their name, which includes a comment, a fork, an issue and a pull request.
- Ask before `docker compose down -v`, which deletes the accounts and the players of a server.
- Say how long a step takes and how much disk it needs before you start it. The table at the top of
  [Build from source](../../docs/getting-started.md#build-from-source) has the numbers.
- When a step fails, look the message up in the table of
  [frequently encountered problems](../../docs/getting-started.md#frequently-encountered-problems) before you try
  something else.
- Report what you saw a command print. A build that ran without the tests is a build, and you say that the tests
  are still to run.

## Play

The quickest way is the [web client](https://nanommo.github.io/play/), which runs in a browser with WebGL 2. It joins
the public server of the project, where a person makes an account and meets the other players.

The download runs on Linux, macOS and Windows. It plays offline, or on a server whose address the person has.

1. Find the newest version with `gh release view -R nanoMMO/nanoMMO`, or at
   `https://api.github.com/repos/nanoMMO/nanoMMO/releases/latest`. The versions in the docs are examples.
2. Download the client for their system and processor, which the table of
   [binaries](../../docs/getting-started.md#binaries) lists, along with `SHA256SUMS`. The archives named
   `nanommo-server-` hold the servers.
3. Check the archive against `SHA256SUMS`, with `sha256sum --ignore-missing -c SHA256SUMS` on Linux,
   `shasum -a 256 <archive>` on macOS or `Get-FileHash <archive>` in PowerShell, and unpack it into a folder that they
   choose.
4. Start `nanommo_client`, `nanoMMO.app` or `nanommo_client.exe`. macOS and Windows stop a download from an unknown
   developer the first time, and the person decides whether to allow it.

Play offline on the login screen starts a world on their machine without an account. The Server field starts with
`localhost`, for a server on the same machine, and takes the address of another one. The first login there shows a fingerprint, which the person compares with the one that the owner
of the server gave them. Leave that comparison and the Trust button to them.

[The keys](../../docs/getting-started.md#5-play) and [Gameplay](../../docs/gameplay.md) explain how to play.

## Run a server

On a Linux machine with Docker, the images of a release run it without a build.
[From a release](../../docs/deployment.md#from-a-release) has the steps. Take the version from the newest release in
place of the one in the commands. `docker compose up -d --wait` returns once the servers are healthy, and
`docker compose ps` lists them.

On Windows, the servers run in a Linux virtual machine or on a Linux machine.

On macOS, or to change the code as well, follow [Build from source](../../docs/getting-started.md#build-from-source)
from step 1 to step 5.

1. Run `scripts/doctor.sh` until it exits with 0. It prints the command that installs what is missing. A line with `!`
   is a note, such as the certificates that step 4 of the page makes.
2. Build and run the tests before you start the servers.
3. The login server and the world keep running, which takes a terminal or a background process for each. Read their
   output to see that they started.
4. The server is ready once a person can make an account and a character in the client and press Enter Ember. The
   client says "No worlds are up." when the login server runs without a world.

For friends on other computers, [Play from another computer](../../docs/getting-started.md#6-play-from-another-computer)
has the certificate, the address and the ports. Opening a port on a router or a firewall is up to the person.

## Contribute

1. Clone the repository, and read [AGENTS.md](../../AGENTS.md) and [CONTRIBUTING.md](../../CONTRIBUTING.md).
   `AGENTS.md` has the commands, the rules of the code and the known pitfalls.
2. Ask what they would like to change. Without an idea, list
   [the open tasks for a start](https://github.com/nanoMMO/nanoMMO/issues?q=is%3Aissue+is%3Aopen+label%3A%22good+first+issue%22),
   also in `gh issue list -R nanoMMO/nanoMMO -l "good first issue"` once `gh` is logged in. Read the comments and the
   open pull requests to see which ones are taken, and offer two or three that fit what they know.
3. Once they pick one, offer to say so in a comment on the issue. An idea without an issue gets one first.
4. Make the change, in one of two ways.
   - A monster, an item, a quest or a recipe is text in `data/`, and needs the download, a text editor and Python 3.
     [Add a monster with the game open](../../CONTRIBUTING.md#add-a-monster-with-the-game-open) goes through one, on
     the tag of the client they downloaded. Copy the new entries out of the clone before the `git restore data` there, which
     discards them, and add them again on a branch from `main`.
   - A change to the code needs the build from [Run a server](#run-a-server), up to the tests. It goes on a branch from
     `main`, with one change in it.
5. Have the person try the change in the game, which lets them answer questions about it in the review. A change that
   players can see requires a screenshot from the game in the pull request, and one of before when it changes what was
   there. Ask them to take it.
6. Run all the tests and the lint stage, which take Docker or the build. For a change to `data/` on a machine without
   them, run `scripts/po.py check`, and say in the pull request that the tests are left to CI.
7. Fork the repository, push the branch to the fork, and fill in
   [the template](../../.github/pull_request_template.md). Show the text to the person, and open the pull request once
   they agree. It is done when the pull request is open. CI starts after a maintainer approves it, which can take a
   while.
