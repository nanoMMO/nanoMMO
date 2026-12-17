# nanoMMO - An MMO Built from Scratch in C++

Learn how a Massive Multiplayer Online Role-Playing Game brings together the most fundamental and advanced techniques and algorithms to drive a persistent world as a distributed-system simulation at scale. nanoMMO is an open-source MMORPG (attempt) that I'm building from scratch in C++ (and other languages). Alongside the project, a video series documents many of the decisions and programming needed to engineer such a complex project, from the client that draws the world to the servers that keep it running. The mission statement of the project is to have an as professional as possible project that works and is representative of what you might find yourself facing if you went to work as a senior software engineer in the industry even in the age of AI.

To accomplish this, A.I. is used extensively throughout the development project, including the process of making the videos. However, this is done with attention to detail, care, dedication, and continuous improvement, with little left to chance. I would like anyone who digs into the project even a little bit, or watches even one video, to feel like they have learnt something.

<p align="center">
  <a href="docs/getting-started.md#binaries">Play</a> ·
  <a href="docs/getting-started.md">Build locally</a> ·
  <a href="docs/networking.md">Explore the architecture</a> ·
  <a href="https://www.youtube.com/playlist?list=PLJcOiy0pkaG4">Watch the series</a> ·
  <a href="https://nanommo.nenuadrian.com">Website</a> ·
  <a href="https://nenuadrian.github.io/nanoMMO/">Documentation</a> ·
  <a href="docs/web.md#offline">Offline browser client</a>
</p>

<div align="center">
  <a href="https://www.youtube.com/playlist?list=PLJcOiy0pkaG4"><img src="https://img.shields.io/badge/YouTube-watch%20the%20series-FF0000?logo=youtube&amp;logoColor=white" alt="YouTube"></a>
  <a href="https://github.com/nenuadrian/nanommo/actions/workflows/ci.yml"><img src="https://github.com/nenuadrian/nanommo/actions/workflows/ci.yml/badge.svg" alt="CI"></a>
  <a href="https://github.com/nenuadrian/nanommo/actions/workflows/dependencies.yml"><img src="https://github.com/nenuadrian/nanommo/actions/workflows/dependencies.yml/badge.svg" alt="Dependencies"></a>
  <a href="https://github.com/nenuadrian/nanoMMO/actions/workflows/ci.yml"><img src="https://img.shields.io/github/check-runs/nenuadrian/nanoMMO/main?nameFilter=build&amp;label=Linux" alt="Linux"></a>
  <a href="https://github.com/nenuadrian/nanoMMO/actions/workflows/ci.yml"><img src="https://img.shields.io/github/check-runs/nenuadrian/nanoMMO/main?nameFilter=windows&amp;label=Windows" alt="Windows"></a>
  <a href="https://github.com/nenuadrian/nanoMMO/actions/workflows/ci.yml"><img src="https://img.shields.io/github/check-runs/nenuadrian/nanoMMO/main?nameFilter=tidy&amp;label=clang-tidy" alt="clang-tidy"></a>
  <a href="https://github.com/nenuadrian/nanoMMO/actions/workflows/ci.yml"><img src="https://img.shields.io/github/check-runs/nenuadrian/nanoMMO/main?nameFilter=sanitize%20%28asan%29&amp;label=ASan%20%2B%20UBSan" alt="AddressSanitizer and UBSan"></a>
  <a href="https://github.com/nenuadrian/nanoMMO/actions/workflows/ci.yml"><img src="https://img.shields.io/github/check-runs/nenuadrian/nanoMMO/main?nameFilter=sanitize%20%28tsan%29&amp;label=TSan" alt="ThreadSanitizer"></a>
  <a href="https://github.com/nenuadrian/nanoMMO/actions/workflows/ci.yml"><img src="https://img.shields.io/github/check-runs/nenuadrian/nanoMMO/main?nameFilter=fuzz&amp;label=fuzzing" alt="Fuzzing"></a>
  <a href="https://nenuadrian.github.io/nanoMMO/coverage/"><img src="https://img.shields.io/endpoint?url=https%3A%2F%2Fnenuadrian.github.io%2FnanoMMO%2Fcoverage%2Fbadge.json" alt="Coverage"></a>
</div>

Long-term questions:

 * Can we develop an engaging educational project that can be leveraged in courses of incremental levels of difficulty (from high school to university or other venues)?
 * Can we build an MMO A.I. harness in a framework flexible enough that the world can evolve in a way that allows an agent (or multiple) to adapt the world to its players and create on the fly while being able to dynamically and efficiently streaming the needed to players?
 * Can we incorporate effectively other elements of machine learning such as using Reinforcement Learning for training monsters to act in the world, and create a process for doing that in an educational and scalable manner?
 
## Contents

- [Drawn from code](#drawn-from-code)
- [Get started](#get-started)
- [Architecture](#architecture)
- [Observability](#observability)
- [Catalog preview](#catalog-preview), with [items](#items), [monsters](#monsters), [NPCs](#npcs),
  [skills](#skills) and [lands](#lands)
- [Contributing](#contributing)
- [Licence](#licence)

<div align="center">

![A party runs through the Meadows, the town comes into view at sunset, Morgan faces the Brood Mother and Whirlwind scatters a circle of skeletons](docs/screens/game.gif)

</div>

<table>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/palisade.webp"><img src="docs/screens/palisade.webp" alt="The Meadows town at sunset, with four campfires lit inside the palisade and the lake just beyond it"></a><br><sub>The Meadows town at sunset, with four campfires lit inside the palisade and the lake just beyond it</sub></td>
    <td width="50%" align="center"><a href="docs/screens/brood-mother.webp"><img src="docs/screens/brood-mother.webp" alt="The Brood Mother and her spiders in the Meadows"></a><br><sub>The Brood Mother and her spiders in the Meadows</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/new-character.webp"><img src="docs/screens/new-character.webp" alt="Choosing a build, skin tone, hairstyle and shirt colour for Elaine"></a><br><sub>Choosing a build, skin tone, hairstyle and shirt colour for Elaine</sub></td>
    <td width="50%" align="center"><a href="docs/screens/rain-at-sunset.webp"><img src="docs/screens/rain-at-sunset.webp" alt="Rain at sunset on the Meadows coast"></a><br><sub>Rain at sunset on the Meadows coast</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/meadows.webp"><img src="docs/screens/meadows.webp" alt="Adrian by the faction heralds and the gate to the Ashlands"></a><br><sub>Adrian by the faction heralds and the gate to the Ashlands</sub></td>
    <td width="50%" align="center"><a href="docs/screens/herald.webp"><img src="docs/screens/herald.webp" alt="The Herald of Concordia offers passage to Campus Martius"></a><br><sub>The Herald of Concordia offers passage to Campus Martius</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/campus-martius.webp"><img src="docs/screens/campus-martius.webp" alt="Fortuna leads in Campus Martius after taking a tower of Victoria"></a><br><sub>Fortuna leads in Campus Martius after taking a tower of Victoria</sub></td>
    <td width="50%" align="center"><a href="docs/screens/world-boss.webp"><img src="docs/screens/world-boss.webp" alt="The Bone Colossus glows as it winds up a sweeping attack"></a><br><sub>The Bone Colossus glows as it winds up a sweeping attack</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/whirlwind.webp"><img src="docs/screens/whirlwind.webp" alt="Whirlwind catches a circle of skeletons in the Meadows"></a><br><sub>Whirlwind catches a circle of skeletons in the Meadows</sub></td>
    <td width="50%" align="center"><a href="docs/screens/character.webp"><img src="docs/screens/character.webp" alt="Adrian on the character selection screen"></a><br><sub>Adrian on the character selection screen</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/character-window.webp"><img src="docs/screens/character-window.webp" alt="Adrian’s gear, health and experience"></a><br><sub>Adrian’s gear, health and experience</sub></td>
    <td width="50%" align="center"><a href="docs/screens/bag.webp"><img src="docs/screens/bag.webp" alt="A Health Potion and the contents of Adrian’s bag"></a><br><sub>A Health Potion and the contents of Adrian’s bag</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/crafting.webp"><img src="docs/screens/crafting.webp" alt="The recipe for a Bone Buckler"></a><br><sub>The recipe for a Bone Buckler</sub></td>
    <td width="50%" align="center"><a href="docs/screens/quests.webp"><img src="docs/screens/quests.webp" alt="Tracking Ash and Bone in the quest log"></a><br><sub>Tracking Ash and Bone in the quest log</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/lightning.webp"><img src="docs/screens/lightning.webp" alt="Lightning over the sea at dusk"></a><br><sub>Lightning over the sea at dusk</sub></td>
    <td width="50%" align="center"><a href="docs/screens/fireflies.webp"><img src="docs/screens/fireflies.webp" alt="Fireflies inside the town walls after dusk, by the light of a campfire"></a><br><sub>Fireflies inside the town walls after dusk, by the light of a campfire</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/wisps.webp"><img src="docs/screens/wisps.webp" alt="Wisps over the glowing water of the Crypt"></a><br><sub>Wisps over the glowing water of the Crypt</sub></td>
    <td width="50%" align="center"><a href="docs/screens/fire-rain.webp"><img src="docs/screens/fire-rain.webp" alt="Fire rains down on the lava of the Ashlands"></a><br><sub>Fire rains down on the lava of the Ashlands</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/ash.webp"><img src="docs/screens/ash.webp" alt="Ash falls over the crust and glowing seams of the lava at night"></a><br><sub>Ash falls over the crust and glowing seams of the lava at night</sub></td>
    <td width="50%" align="center"><a href="docs/screens/help.webp"><img src="docs/screens/help.webp" alt="The game master’s chat commands in /help"></a><br><sub>The game master’s chat commands in /help</sub></td>
  </tr>
</table>

## Drawn from code

I'm striving for code to drive the entire graphics pipeline, which means the characters and their
animations, the buildings, the weapons and the rest of the assets come from maths and C++ in this
repository, in place of models, textures and animations made in an editor and downloaded. The world
in the pictures above is built that way, from a few numbers in `data/` that the client turns into
meshes as it loads, such as a sword's blade and guard, the rig and limbs of a figure, or a town's
palisade and campfires. I think this is worth doing because a change to how the game looks becomes a
diff that's reviewed and tested like the rest of the code, and a look made of numbers is one an agent
could write while a world runs, which is one of the long-term questions above. The game started on Mixamo's characters and
Quaternius's sword and skeleton, which are all gone now, while the fonts, the icons, the music and
the weather's sound effects are still files ([Drawn from code](docs/graphics.md#drawn-from-code)
has the full list).

## Get started

[Getting started](docs/getting-started.md) goes from a clone to playing, a step at a time, on macOS
and Ubuntu 24.04, with what each error means. The short version takes you as far as the login
server.

```bash
git clone https://github.com/nenuadrian/nanoMMO.git
cd nanoMMO
# What this machine is missing, and the command that installs it.
scripts/doctor.sh
cmake --preset release
cmake --build --preset release
ctest --preset release
# MySQL, Redis, Consul and the saver, then the certificates, once.
docker compose up -d --build mysql redis consul saver
scripts/certificates.sh
./build/bin/nanommo_login
```

Then start the world and the game, each in a terminal of its own.

```bash
./build/bin/nanommo_server
./build/bin/nanommo_client
```

Or build and check it all with only Docker installed.

```bash
# Build and run the tests on Ubuntu.
docker build --target test .
# Check the code style, and the translations.
docker build --target lint .
# The server image, if the tests pass.
docker build --target server -t nanommo-server .
# The login server's image.
docker build --target login -t nanommo-login .
# The saver's image.
docker build --target saver -t nanommo-saver .
# The docs in site/, with the C++ API reference under site/api.
docker build --target docs --output site .
```

In Docker, the client's tests open their window on a virtual display from Xvfb, and render with
llvmpipe, Mesa's OpenGL driver that runs on the CPU. So they don't need a screen or a GPU.

The servers keep accounts in MySQL, and hand logins over through Redis. The game server saves the
players into Redis, and a saver takes them on to MySQL (see [Saving players](docs/saving.md)).
Each game server is a world, which registers with Consul, and the login server lists the worlds
from there (see [Worlds](docs/worlds.md)). Docker Compose runs MySQL, Redis, Consul and the saver, and
before them Flyway, which makes the tables from the migrations in `db/` (see
[Migrations](docs/saving.md#migrations)). The clients talk to the servers over TLS, with certificates from an
authority of our own, which `scripts/certificates.sh` makes the first time (see [TLS](docs/accounts.md#tls)).
The client asks the login server on `localhost`, or on the host you give it, and how to play from
another computer is in [Getting started](docs/getting-started.md#6-play-from-another-computer).

`common/protocol/nanommo.proto` is the contract between the client and the servers. The build runs protoc on
it, and all sides use the C++ it generates. Items, monsters and NPCs are data (see
[Content](docs/content.md)).

## Architecture

The game and the systems around it are open to read, from the messages a client sends to the
reasons behind each design choice.

<p align="center">
  <a href="docs/screens/architecture.webp"><img src="docs/screens/architecture.webp" alt="The architecture in columns. The desktop client, the bots and the browser client through its WebSocket gateway reach the login server and the worlds Ember and Frost over protobuf on TLS, TCP and UDP. The servers share Redis and Consul and keep players in MySQL, which the saver fills from Redis, while the recorder sends events to ClickHouse. Prometheus, Alloy, Pyroscope, Alertmanager, Loki and Tempo watch it all for Grafana's dashboards, beside mvGPT, which writes the stories, and smollerGraph, which checks the content"></a><br>
  <sub>The clients, the servers and what runs beside them, as <code>compose.yaml</code> runs them</sub>
</p>

- [Networking](docs/networking.md) explains how clients and servers exchange game messages.
- [Saving players](docs/saving.md) follows player data through Redis and MySQL.
- [Code style and checks](docs/checks.md) covers tests, static analysis, sanitizers and fuzzing.
- [AI](docs/ai/README.md) covers the storyteller, the reinforcement learning that taught a spider to walk, and the plan for agents that change a world as it runs.
- [Architecture decisions](docs/decisions/README.md) record the choices behind the game and their trade-offs.
- [Postmortems](docs/postmortems/README.md) document failures and what was learned from them.

## Observability

The servers are watched as a production service would be, with metrics in Prometheus, logs in Loki,
traces in Tempo, profiles in Pyroscope and game events in ClickHouse, all on Grafana dashboards that
`docker compose up` provisions ([Monitoring](docs/monitoring.md)). These were taken with 300 bots
playing on two worlds.

<p align="center">
  <a href="docs/screens/grafana-server.webp"><img src="docs/screens/grafana-server.webp" alt="The nanoMMO server dashboard with 300 bots: players online per land, 20 ticks a second on Ember and Frost, tick duration, bytes sent to clients and messages from them"></a><br>
  <sub>The server dashboard with 300 bots on Ember and Frost, at 20 ticks a second</sub>
</p>

<table>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/grafana-trace.webp"><img src="docs/screens/grafana-trace.webp" alt="A trace in Tempo of one player entering the world, 16 spans from the login server's Redis and MySQL calls to Ember loading the player"></a><br><sub>One player entering the world, traced from the login server into Ember</sub></td>
    <td width="50%" align="center"><a href="docs/screens/grafana-flame.webp"><img src="docs/screens/grafana-flame.webp" alt="A flame graph from Pyroscope of the worlds' CPU, most of it in Server::Broadcast and SendTo down into the kernel's UDP send"></a><br><sub>Where the worlds spend their CPU, sampled by eBPF without changing their code</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/grafana-traces.webp"><img src="docs/screens/grafana-traces.webp" alt="The traces dashboard, with a service map of the login server, Ember, MySQL, Redis and Consul, request rates and the slowest traces"></a><br><sub>Who calls whom, from the traces, with the slowest of them listed</sub></td>
    <td width="50%" align="center"><a href="docs/screens/grafana-game.webp"><img src="docs/screens/grafana-game.webp" alt="The game dashboard from ClickHouse, with players who did something, kills a minute by monster, quests taken and done, items in and out, and levels reached"></a><br><sub>What the players do, from the events in ClickHouse</sub></td>
  </tr>
</table>

## Catalog preview

[Explore the full catalogue](https://nanommo.nenuadrian.com/about/#in-the-game) to see each skill in motion and inspect the maps up close.

### Items

<table>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/item-1-82cbcb9cbd.webp" width="48" alt="Sword"><br><sub>Sword</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/item-2-ddafe4b138.webp" width="48" alt="Health Potion"><br><sub>Health Potion</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/item-3-a29891f1db.webp" width="48" alt="Bone"><br><sub>Bone</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/item-4-fa55b2ea01.webp" width="48" alt="Leather Cap"><br><sub>Leather Cap</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/item-5-e9bb273ac3.webp" width="48" alt="Leather Tunic"><br><sub>Leather Tunic</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/item-6-b79aba34c3.webp" width="48" alt="Ash Blade"><br><sub>Ash Blade</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/item-7-b642778ccd.webp" width="48" alt="Ash Buckler"><br><sub>Ash Buckler</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/item-8-c21d26f68a.webp" width="48" alt="Linen Shirt"><br><sub>Linen Shirt</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/item-9-b747a457ee.webp" width="48" alt="Cloth Trousers"><br><sub>Cloth Trousers</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/item-10-0c687a9ae5.webp" width="48" alt="Plain Shoes"><br><sub>Plain Shoes</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/item-11-7b0e4545b8.webp" width="48" alt="Leather Boots"><br><sub>Leather Boots</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/item-12-af6758ac8b.webp" width="48" alt="Bone Buckler"><br><sub>Bone Buckler</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/item-13-aca90456a1.webp" width="48" alt="Bone Sword"><br><sub>Bone Sword</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/item-14-30e7054b8c.webp" width="48" alt="Minor Health Potion"><br><sub>Minor Health Potion</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/item-15-486cdfa699.webp" width="48" alt="Greater Health Potion"><br><sub>Greater Health Potion</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/item-16-2b0038f29b.webp" width="48" alt="Strength Potion"><br><sub>Strength Potion</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/item-17-b1a05bcdd8.webp" width="48" alt="Fishing Rod"><br><sub>Fishing Rod</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/icon-f578-3919266989.webp" width="48" alt="Minnow"><br><sub>Minnow</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/icon-f578-3919266989.webp" width="48" alt="Herring"><br><sub>Herring</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/icon-f578-3919266989.webp" width="48" alt="Golden Eel"><br><sub>Golden Eel</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/icon-f578-3919266989.webp" width="48" alt="Ember Eel"><br><sub>Ember Eel</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/icon-f578-3919266989.webp" width="48" alt="Pale Eel"><br><sub>Pale Eel</sub></td>
  </tr>
</table>

### Monsters

<table>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/monsters-0-47fe2e3860.webp" height="96" alt="Skeleton"><br><sub>Skeleton</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/monsters-1-75bd6ab715.webp" height="96" alt="Ash Skeleton"><br><sub>Ash Skeleton</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/monsters-2-11f8b2c05f.webp" height="96" alt="Crypt Skeleton"><br><sub>Crypt Skeleton</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/monsters-3-e505017b36.webp" height="96" alt="Bone Colossus"><br><sub>Bone Colossus</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/monsters-4-a151e32b7d.webp" height="96" alt="Warden of Mars"><br><sub>Warden of Mars</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/monsters-5-b785a4d626.webp" height="96" alt="Guardian"><br><sub>Guardian</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/monsters-6-9cd89212ff.webp" height="96" alt="Tower"><br><sub>Tower</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/monsters-7-feee2830cc.webp" height="96" alt="Spider"><br><sub>Spider</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/monsters-8-16ae4a6acd.webp" height="96" alt="Brood Mother"><br><sub>Brood Mother</sub></td>
  </tr>
</table>

### NPCs

<table>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/npcs-0-f969657496.webp" height="96" alt="Guard"><br><sub>Guard</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/npcs-1-4150eb0ac7.webp" height="96" alt="Merchant"><br><sub>Merchant</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/npcs-2-b38f80fad2.webp" height="96" alt="Healer"><br><sub>Healer</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/npcs-3-14520bc7a2.webp" height="96" alt="Ash Warden"><br><sub>Ash Warden</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/npcs-4-bf60ea2f14.webp" height="96" alt="Storyteller"><br><sub>Storyteller</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/npcs-5-5c2c4605d2.webp" height="96" alt="Trainer"><br><sub>Trainer</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/npcs-6-b8e5bc5773.webp" height="96" alt="Herald of Concordia"><br><sub>Herald of Concordia</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/npcs-7-999cc09a80.webp" height="96" alt="Herald of Fortuna"><br><sub>Herald of Fortuna</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/npcs-8-36b20397a1.webp" height="96" alt="Herald of Victoria"><br><sub>Herald of Victoria</sub></td>
  </tr>
</table>

### Skills

<table>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/skill-1-still-b10845129a.webp" width="128" alt="Thrust"><br><sub>Thrust</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/skill-2-still-cc2cca06a0.webp" width="128" alt="Kick"><br><sub>Kick</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/skill-3-still-f61985e8b9.webp" width="128" alt="Second Wind"><br><sub>Second Wind</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/skill-4-still-cceb0ef781.webp" width="128" alt="Whirlwind"><br><sub>Whirlwind</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/skill-5-still-40b368ad58.webp" width="128" alt="Strike"><br><sub>Strike</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/skill-6-still-9079742b71.webp" width="128" alt="Earthsplitter"><br><sub>Earthsplitter</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/skill-7-still-79bff47aad.webp" width="128" alt="Frost Nova"><br><sub>Frost Nova</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/skill-8-still-104ea4da89.webp" width="128" alt="Searing Arc"><br><sub>Searing Arc</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/skill-9-still-c792138697.webp" width="128" alt="Stormcaller"><br><sub>Stormcaller</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/skill-10-still-ca79d54ab5.webp" width="128" alt="Phantom Rush"><br><sub>Phantom Rush</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/skill-11-still-280830f069.webp" width="128" alt="Tempest Flurry"><br><sub>Tempest Flurry</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/skill-12-still-1ddb602a7c.webp" width="128" alt="Skyrend"><br><sub>Skyrend</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/skill-13-still-53d6e8eedd.webp" width="128" alt="Cyclone"><br><sub>Cyclone</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/skill-14-still-80542c7bac.webp" width="128" alt="Severing Moon"><br><sub>Severing Moon</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/skill-15-still-e5fd66b799.webp" width="128" alt="Return Cut"><br><sub>Return Cut</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/skill-16-still-2662e71efe.webp" width="128" alt="Overhead Cut"><br><sub>Overhead Cut</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/skill-17-still-41382b6f67.webp" width="128" alt="Cast a Line"><br><sub>Cast a Line</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/skill-18-still-a5db880aa0.webp" width="128" alt="Wait for a Bite"><br><sub>Wait for a Bite</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/skill-19-still-95e307f612.webp" width="128" alt="Feel a Bite"><br><sub>Feel a Bite</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/skill-20-still-c6d634b737.webp" width="128" alt="Reel In"><br><sub>Reel In</sub></td>
  </tr>
</table>

### Lands

<table>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/land-0-b3fcab9b09.webp" width="144" alt="Meadows"><br><sub>Meadows</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/land-1-de2df77536.webp" width="144" alt="Ashlands"><br><sub>Ashlands</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/land-2-e4b8b6acdd.webp" width="144" alt="Crypt"><br><sub>Crypt</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/land-3-e3a9a801b2.webp" width="144" alt="Campus Martius"><br><sub>Campus Martius</sub></td>
  </tr>
</table>

### Character previews

<table>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/characters-0-35fb6ed9a1.webp" height="96" alt="Slight, Short"><br><sub>Slight, Short</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/characters-1-d35c9760f4.webp" height="96" alt="Slight, Long"><br><sub>Slight, Long</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/characters-2-5bfcfe6faa.webp" height="96" alt="Slight, Tied back"><br><sub>Slight, Tied back</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/characters-3-9db1af3ba2.webp" height="96" alt="Slight, Short, with a beard"><br><sub>Slight, Short, with a beard</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/characters-4-6b57012ddf.webp" height="96" alt="Slight, Bald, with a beard"><br><sub>Slight, Bald, with a beard</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/characters-5-580c7f9d8b.webp" height="96" alt="Slight, Bald"><br><sub>Slight, Bald</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/characters-6-0ed7a57338.webp" height="96" alt="Broad, Short"><br><sub>Broad, Short</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/characters-7-5ded938655.webp" height="96" alt="Broad, Long"><br><sub>Broad, Long</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/characters-8-ef82882d2c.webp" height="96" alt="Broad, Tied back"><br><sub>Broad, Tied back</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/characters-9-1ea5c56638.webp" height="96" alt="Broad, Short, with a beard"><br><sub>Broad, Short, with a beard</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/characters-10-17b7b43f49.webp" height="96" alt="Broad, Bald, with a beard"><br><sub>Broad, Bald, with a beard</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/characters-11-855be721fd.webp" height="96" alt="Broad, Bald"><br><sub>Broad, Bald</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/characters-12-50b9fc5331.webp" height="96" alt="Strong, Short"><br><sub>Strong, Short</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/characters-13-6757c063da.webp" height="96" alt="Strong, Long"><br><sub>Strong, Long</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/characters-14-ace6b9ba63.webp" height="96" alt="Strong, Tied back"><br><sub>Strong, Tied back</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/characters-15-ecae49600f.webp" height="96" alt="Strong, Short, with a beard"><br><sub>Strong, Short, with a beard</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/characters-16-49115b1f59.webp" height="96" alt="Strong, Bald, with a beard"><br><sub>Strong, Bald, with a beard</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/characters-17-31e1d7fa43.webp" height="96" alt="Strong, Bald"><br><sub>Strong, Bald</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/characters-18-63fff3c2ee.webp" height="96" alt="Heavy, Short"><br><sub>Heavy, Short</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/characters-19-351c08b7a6.webp" height="96" alt="Heavy, Long"><br><sub>Heavy, Long</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/characters-20-a18dbfa283.webp" height="96" alt="Heavy, Tied back"><br><sub>Heavy, Tied back</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/characters-21-c2be2e618c.webp" height="96" alt="Heavy, Short, with a beard"><br><sub>Heavy, Short, with a beard</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/characters-22-d3588aa3a5.webp" height="96" alt="Heavy, Bald, with a beard"><br><sub>Heavy, Bald, with a beard</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/b916575697f5bb1278fc11809fdd9e2d502664c2/catalogue/characters-23-842bf646a6.webp" height="96" alt="Heavy, Bald"><br><sub>Heavy, Bald</sub></td>
  </tr>
</table>

## Contributing

Pull requests are welcome, whether they fix a bug, add a test or bring a feature you'd like the game
to have, and an issue is a good place to talk an idea through before writing the code. GitHub holds
a pull request from someone new until I've read it, as the repository's settings ask
([Deploying on push](docs/deployment.md#deploying-on-push)), and CI then runs the tests, clang-tidy,
the sanitizers and the fuzzers on it. `docker build --target test .` and
`docker build --target lint .` run the tests and the style checks on your machine as CI does
([Code style and checks](docs/checks.md)), and the pull request's template asks a few things about
the change.

## Licence

The code is under the [MIT licence](LICENSE), and the fonts are under the SIL Open Font License,
which sits beside them in `client/assets/fonts`. The music and the weather's sound effects are
Pixabay's, whose licence keeps them out of git, and [client/assets/music](client/assets/music/README.md)
and [client/assets/sounds](client/assets/sounds/README.md) say where to download them.
