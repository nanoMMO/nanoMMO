# Getting started

A release's binaries play the game straight away on Linux, Windows, macOS or in a browser, while
building from source, on macOS or Ubuntu 24.04, runs your servers too. The live game needs no download
and opens in a browser at [nanommo-live.nenuadrian.com/play](https://nanommo-live.nenuadrian.com/play/),
beside the [website](https://nanommo-live.nenuadrian.com/) with the rankings, the guilds and the shop.

## With a coding agent

An agent such as Claude Code or Codex can take you through this page. Give it the prompt below, and it asks if you want
to play, run a server or contribute, then follows `skills/nanommo/SKILL.md`.

```text
Set up nanoMMO with me from https://github.com/nanoMMO/nanoMMO
and read skills/nanommo/SKILL.md first.
```

## Binaries

GitHub releases carry the clients beside the servers
([GitHub releases](releases.md#github-releases)).

| Download | Runs on |
|---|---|
| `nanommo-<version>-linux-amd64.tar.gz`, `-linux-arm64.tar.gz` | Linux with glibc 2.38 or newer (Ubuntu 24.04, Debian 13) and the system's OpenGL, X11 and OpenSSL 3 |
| `nanommo-<version>-windows-amd64.zip` | Windows 10 and 11 with OpenGL 3.3 |
| `nanommo-<version>-macos-arm64.zip` | macOS 15 and newer on Apple silicon |
| `nanommo-<version>-macos-amd64.zip` | macOS 15 and newer on Intel |
| `nanommo-<version>-web.zip` | a browser, served from the server machine ([The client in a browser](web.md#the-release-zip)) |

```bash
tar -xzf nanommo-0.116.0-linux-amd64.tar.gz
cd nanommo-0.116.0-linux-amd64
./nanommo_client
```

The Windows and macOS downloads aren't signed by a known developer, which makes both systems stop
them the first time. On Windows, More info in the SmartScreen message has Run anyway. On macOS, open
the app once, then choose Open Anyway under System Settings, Privacy & Security.

- Server, under the login, starts at our server, `nanommo-live.nenuadrian.com`, whose authority comes
  with the client ([decision 75](decisions/0075-a-downloaded-client-starts-at-our-server-and-ships-its-authority.md)).
- It takes the address of other servers, such as `192.168.1.20` or `play.example.com:7800`, and Play
  offline beside it plays the Meadows locally.
- The first login at another address shows the SHA-256 fingerprint of the authority the server sent.
  The owner reads theirs in `docker compose logs certificates` or at the end of
  `scripts/certificates.sh`, and Trust saves it once they match
  ([decision 63](decisions/0063-a-downloaded-client-asks-for-its-server-and-trusts-a-servers-authority-once-its-player-has-compared-its-fingerprint.md)).
- If the authority later changes, the login is refused and the screen shows the trusted and new
  fingerprints, with Trust for the new one once the owner confirms it.

An Android download is still to come, and builds from source ([Android](android.md)).

## Build from source

From a clone to playing, on macOS or Ubuntu 24.04.

| | macOS | Ubuntu 24.04 |
|---|---|---|
| Packages from | Homebrew | apt |
| Docker | Docker Desktop | Ubuntu's `docker.io`, with the Compose and buildx plugins |
| The first build | a few minutes | about four minutes on four cores |
| The first `docker compose up` | about ten minutes, building the saver image | the same |
| Disk | about 1 GB for the build, and 10 GB for Docker images | the same |

| Other systems | |
|---|---|
| Ubuntu 22.04 | CMake 3.22 and compilers too old for C++23, where the game needs CMake 3.28 and GCC 14 |
| Windows | Visual Studio 2026 and [vcpkg](https://vcpkg.io), with `VCPKG_ROOT` set to the vcpkg folder. `cmake --workflow --preset windows` from a Developer PowerShell for VS builds and tests, as CI does |
| Other Linux | Not tested |

### 1. Get the code

```bash
git clone https://github.com/nanoMMO/nanoMMO.git
cd nanoMMO
```

| To build | |
|---|---|
| The newest code | `main`, as cloned |
| An episode's code | `git checkout ep065/end`, or another episode number |
| A version | `git checkout v0.65.0` |

### 2. Install what it needs

```bash
scripts/doctor.sh
```

It checks tools, libraries, Docker, ports and certificates, and ends with one command installing
the missing packages, which on a new machine is the following.

| | Run |
|---|---|
| macOS | [Homebrew](https://brew.sh), `xcode-select --install`, `brew install cmake ninja pkgconf mysql-client libsodium openssl@3`, and [Docker Desktop](https://docs.docker.com/desktop/setup/install/mac-install/) |
| Ubuntu 24.04 | `sudo apt update && sudo apt install git cmake ninja-build build-essential g++-14 pkg-config libmysqlclient-dev libsodium-dev libssl-dev xorg-dev libgl1-mesa-dev docker.io docker-compose-v2 docker-buildx` |
| Ubuntu 24.04's compiler | GCC 13 is too old for C++23, which needs GCC 14 via `echo 'export CXX=g++-14' >> ~/.bashrc` and a new terminal |
| Ubuntu, once | `sudo usermod -aG docker $USER`, then log out and in again |

Rerun `scripts/doctor.sh` until it ends without a missing tool. A line with `!` is a note, such as the certificates,
which [step 4](#4-start-the-servers) makes.

### 3. Build and test

```bash
cmake --preset release
cmake --build --preset release
ctest --preset release
```

The release preset builds into `build/`. `cmake --list-presets` lists the others, the sanitizers
and the rest of [the checks](checks.md), each in a separate folder.

| Where | Tests |
|---|---|
| With a screen | `ctest --preset release` |
| Without one, such as over SSH | `sudo apt install xvfb`, then `xvfb-run -a ctest --preset release` |
| With the database tests, once step 4's services are up | `NANOMMO_MYSQL_HOST=127.0.0.1 NANOMMO_REDIS_HOST=127.0.0.1 NANOMMO_CONSUL_HOST=127.0.0.1 ctest --preset release` |

| You see | It means |
|---|---|
| The first build takes minutes | CMake fetches and builds the libraries the system lacks, from GoogleTest, raylib, Dear ImGui, rlImGui, abseil, protobuf, Asio, Tracy, EnTT, prometheus-cpp, hiredis, nlohmann/json, cpp-httplib and smollerGraph |
| Warnings from `_deps/` | They come from the libraries, built as shipped. The game code builds warning-free |
| `100% tests passed`, and some `(Skipped)` | It's built. The skipped tests need MySQL, Redis and Consul, as in the last row above |
| `Can't connect to local MySQL server through socket` | MySQL's library reads `localhost` as the socket file, which `127.0.0.1` avoids |

### 4. Start the servers

```bash
docker compose up -d --build mysql redis consul saver
scripts/certificates.sh
./build/bin/nanommo_login
```

Start a world in another terminal.

```bash
./build/bin/nanommo_server
```

| Runs | What it is | Port |
|---|---|---|
| `docker compose up` | MySQL, Redis, Consul, and the saver moving players from Redis to MySQL | 3306, 6379, 8500 |
| `scripts/certificates.sh` | The certificates, once. More in [TLS](accounts.md#tls) | |
| `nanommo_login` | The login server | 7778 |
| `nanommo_server` | A world, Ember | 7777 TCP and UDP, 9464 for metrics |

| To also have | Run |
|---|---|
| The storyteller's stories, which are off by default | `docker compose up -d --build storyteller`, then the world with `NANOMMO_STORYTELLER_HOST=127.0.0.1` in front. More in [The storyteller](ai/storyteller.md#turning-it-on) |
| A second world | `NANOMMO_WORLD=Frost NANOMMO_METRICS_PORT=9465 ./build/bin/nanommo_server 7787`. More in [Worlds](worlds.md) |
| Ten bots, playing | `./build/bin/nanommo_bot localhost localhost 10 10`. More in [Monitoring](monitoring.md) |
| Playing in a browser, online | `./build/bin/nanommo_gateway`, on port 8090, and the web build. More in [The client in a browser](web.md#online-through-the-gateway) |

### 5. Play

```bash
./build/bin/nanommo_client
```

The client logs in at `localhost`, the default of `NANOMMO_SERVER` in a build from source.

| Step | Do |
|---|---|
| Login | New account the first time, a name and a password, then Create account. Log in after that |
| New character | A name, a build, a skin and hair, then Create. An account without characters comes here at once |
| Characters | Enter Ember with the one played last, or pick another with the arrow keys or a click. A drag turns the one in front |
| Choose a world | With a second world up, Change world lists them, with who plays there |

On a computer these keys play it, and Help (H) lists them in the game too.

| Key | Does |
|---|---|
| W A S D | Walk, and dash on a double tap ([Dashing](movement.md#dashing)) |
| S | Walk backwards, and with Shift turn round and run ([Walking and running](movement.md#walking-and-running)) |
| Shift | Run |
| Space | Jump, higher while it is held ([Jumping](movement.md#jumping)) |
| V | Dash the way the movement keys lead, or straight ahead without them ([Dashing](movement.md#dashing)) |
| V and Space, in deep water | Dive and rise ([Swimming](movement.md#swimming)) |
| Space held, on a mount with wings | Takes off, then climbs, while V sinks and lands ([Flying](pets-and-mounts.md#flying)) |
| 1 to 9 and 0, and with Shift | The skills on the hotbar's two rows, with Strike on 1, which swings what you hold at the monster picked or at the nearest, running up to it first |
| A click on a monster | Picks it, to fight, and swings at it in reach |
| R | Picks the nearest monster on the screen, and the next one with each press |
| B, or a click on the potion beside the hotbar | Drinks a healing potion from the bag ([Potions](items.md#potions)) |
| A double click on the ground | Walks there |
| F | Picks up what your kills left on the ground near you |
| A click on something on the ground | Picks it up, after a walk to it when it's far |
| F beside someone | Talks to them, turns the pages and takes the quest |
| A click on someone | Talks, teaches or gives a quest, after a walk to them when they're far |
| F at a gate without loot in reach, or a click on the magic in it | Goes through the gate to another land |
| F or a click at a crystal, with a pickaxe, or at a foxglove, a fire lily or a glowcap | Harvests it, after a walk to it when it's far |
| A click on the water, with a fishing rod | Casts a line, and a click on the water again reels it in |
| A drag of the open ground, or with the right button from anywhere | Turns the camera, with the mouse or with three fingers on a Mac's trackpad |
| The arrows, or Q and E | Turn the camera to the sides, and up and down with the arrows |
| The mouse wheel | Zooms |
| M, or Tab while it's held | The map |
| C | The character |
| I | The bag |
| Shift and a click on an item in the bag | Links it in the chat line |
| T | The quests |
| G or Y | The guild and the party |
| L | The friends |
| K | Crafting |
| P | The skills, which a number or a drag puts on the hotbar |
| H | Help |
| O | Settings |
| X | Gets on the mount in the mount slot, and off it |
| Z | Photo mode, which hides the interface and shows the world alone, and Z again brings it back |
| N | Stats for nerds, a window with the numbers of the frame and of the network, which also shows the world as wires ([Stats for nerds](frame.md#stats-for-nerds)) |
| Enter | The chat, with `/g` and a space first for the guild |
| Escape | Closes what's open, or opens the menu, whose tabs have the character, the skills, the quests, the map, crafting, the party, the guild, the friends and the settings with Log out |
| Q and E, or the arrows, in the menu | Turn the tabs |
| Cmd or Ctrl with 1 to 9, in the menu | The tabs by number, from the top |
| Dragging an item out of the bag | Throws it away |

On a phone, or in a page opened with `?touch=1`, the client switches to touch controls
([Phones](phones.md#fingers)). More in [Gameplay](gameplay.md), and for the Android app in
[The client on Android](android.md).

`./build/bin/nanommo_client --offline`, or Play offline on the login screen, plays a local Meadows
world for one player, without servers or saving ([Offline](web.md#offline)).

The client takes these options and environment variables.

| Option or variable | Does |
|---|---|
| `<host> [tcp\|udp]` | Logs in to a server at that address, over UDP by default ([Packet loss](networking.md#packet-loss-over-tcp-and-udp)) |
| `--offline` | Plays the local world, as above |
| `--watch <folder> [land]` | Plays offline from the content in that folder, read again as the files are saved, in the land named ([Content](content.md#editing-with-the-game-open)) |
| `--view <folder> [name]` | Shows one creature, or a character with items, skills and emotes, from the content in that folder, in the land, the hour and the weather picked ([Content](content.md#the-content-viewer)) |
| `--pack <file>`, before the rest | Reads the content from that sealed pack in place of the content folder ([Content](content.md#the-content-pack)) |
| `NANOMMO_TLS_CA` | The certificate authority to trust for servers without a saved one ([Accounts](accounts.md)) |
| `NANOMMO_FPS_FILE` | A file the client writes the frames a second to, once a second, which a recording or a test reads |
| `NANOMMO_NUMBERS_FILE` | A file the client writes the network numbers to while in a world, twice a second, one name and value per line. They are `round_trip` in milliseconds, `received` and `sent` in bytes a second, and `updates`, the snapshots a second |

### 6. Play from another computer

On the server computer, at `192.168.1.20` in this example, make certificates naming the address and
start the servers.

```bash
scripts/certificates.sh tls 192.168.1.20
./build/bin/nanommo_login
NANOMMO_PUBLIC_HOST=192.168.1.20 ./build/bin/nanommo_server
```

`scripts/certificates.sh` ends with the SHA-256 fingerprint of the authority it made.

- A downloaded client at the same version takes `192.168.1.20` in the Server field and, at the first
  login, shows the server authority fingerprint with Trust for when the two match.
- A client built from another clone checks an untrusted server against the `tls/ca.crt` of that clone, which
  doesn't match. A copy of the server's authority in the authorities folder for that address takes
  precedence. The folder sits beside the settings, in `~/.config/nanommo/authorities` on Linux, in
  `~/Library/Application Support/nanoMMO/authorities` on macOS, and in
  `%APPDATA%\nanoMMO\authorities` on Windows.

On the other computer, these commands copy the server `ca.crt` into that folder and start the
client.

```bash
mkdir -p ~/.config/nanommo/authorities
scp you@192.168.1.20:nanoMMO/tls/ca.crt ~/.config/nanommo/authorities/server-192.168.1.20_7778.pem
./build/bin/nanommo_client 192.168.1.20
```

| Why | |
|---|---|
| `scripts/certificates.sh tls 192.168.1.20` | The certificate has to name the address the client asks for |
| `NANOMMO_PUBLIC_HOST` | A world tells players where to find it, `localhost` without this |
| The fingerprint, or the copied file | The client trusts the authority signing the server certificate once the player compared the fingerprint, or once the file is in the authorities folder for the address |
| The same version | The login server turns away a client of another minor version |
| A firewall | Let in 7778 over TCP and 7777 over TCP and UDP, with `sudo ufw allow 7778/tcp && sudo ufw allow 7777` |
| macOS | Give the terminal Local Network access, in System Settings, Privacy & Security, Local Network |

### 7. Stop and start over

| To | Run |
|---|---|
| Stop a server | Ctrl-C in the terminal it runs in |
| Stop the services | `docker compose down` |
| Start over, without accounts or players | `docker compose down -v` |
| See the saver's log | `docker compose logs saver` |
| Find who holds a port | `scripts/doctor.sh` |

## Frequently encountered problems

| You see | Why | Do |
|---|---|---|
| `cmake: command not found`, or `CMake 3.28 or higher is required` | CMake is missing or old | `scripts/doctor.sh` says which, and what to install |
| `too old for C++23` from `scripts/doctor.sh`, or errors at `this auto self` | A compiler predating the C++23 features the game uses, such as Ubuntu 24.04's GCC 13 | GCC 14, as in step 2. CMake keeps the compiler of the first run, which makes `rm -rf build` necessary before rebuilding |
| `permission denied while trying to connect to the Docker daemon socket` | Docker belongs to the docker group | `sudo usermod -aG docker $USER`, then log out and in again |
| `the --mount option requires BuildKit` | buildx is missing | `sudo apt install docker-buildx` |
| `could not determine a constructor for the tag '!override'` | Compose 1, from `apt install docker-compose` | `sudo apt install docker-compose-v2`, and `docker compose`, with a space |
| `address already in use`, or `port is already allocated` | Another process holds one of the ports | `scripts/doctor.sh` says which |
| Renderer, Sea and other client tests fail, and `DISPLAY` is missing | The machine has no screen | `xvfb-run -a ctest --preset release` |
| `No worlds are up.` | No world has registered with Consul | Start `nanommo_server`, which the list shows within five seconds |
| `the certificate doesn't name 192.168.1.20` | The certificate lacks the requested address | `scripts/certificates.sh tls 192.168.1.20` on the server, then restart the servers |
| `the certificate has expired` | Server certificates last 825 days | `scripts/certificates.sh` on the server, then restart the servers |
| `the certificate isn't from the authority we trust` | The client has another clone's `ca.crt` | Copy the server's `tls/ca.crt` into the authorities folder as `server-<address>_7778.pem`, as in step 6 |
| Another authority, with two fingerprints | The server sent a certificate from an authority other than the one trusted for the address, as after the certificates were remade | Ask the owner, and Trust the new one once the fingerprint is theirs |
| Another authority, whose file holds no certificate | The saved file was truncated or garbled | Compare the new fingerprint with the owner's, and Trust it |
| `the server sends a certificate without the authority` | The server certificate predates 0.116.0 | `scripts/certificates.sh` on the server, then restart the servers |
| `Ember says it's at localhost` | The world was started without an address | `NANOMMO_PUBLIC_HOST=<the address> ./build/bin/nanommo_server` |
| `couldn't serve metrics on port 9464` | Another world runs on this machine | Give this one another port and `NANOMMO_METRICS_PORT` |
| `This client is 0.64.0, and the servers are 0.65.0` | The client and servers were built at different versions | Build both at the same tag |
| `No route to host`, on macOS | The terminal may not use the local network | System Settings, Privacy & Security, Local Network |
| The storyteller doesn't offer a story | Stories are off by default | [Turning it on](ai/storyteller.md#turning-it-on) |
| The storyteller says it can't think of a story | It isn't running | `docker compose up -d --build storyteller` |

[Debugging](debugging.md) covers gdb on a debug build, attached to a running server, and reading a
core, for behaviour the logs don't explain.
