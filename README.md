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

![A party runs through the Meadows, the village comes into view, a mammoth grazes, Morgan faces the Brood Mother, Gawain cuts a Sigma in the air and Whirlwind scatters a circle of skeletons](docs/screens/game.gif)

</div>

<table>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/palisade.webp"><img src="docs/screens/palisade.webp" alt="The Meadows town at sunset, with the houses, tower and market stall of its village inside the palisade and the lake just beyond it"></a><br><sub>The Meadows town at sunset, with the houses, tower and market stall of its village inside the palisade and the lake just beyond it</sub></td>
    <td width="50%" align="center"><a href="docs/screens/village.webp"><img src="docs/screens/village.webp" alt="Timber-framed and stone houses on the square of the Meadows town, placed from data"></a><br><sub>Timber-framed and stone houses on the square of the Meadows town, placed from data</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/brood-mother.webp"><img src="docs/screens/brood-mother.webp" alt="The Brood Mother and her spiders in the Meadows"></a><br><sub>The Brood Mother and her spiders in the Meadows</sub></td>
    <td width="50%" align="center"><a href="docs/screens/new-character.webp"><img src="docs/screens/new-character.webp" alt="Choosing a build, skin tone, hairstyle and shirt color for Elaine"></a><br><sub>Choosing a build, skin tone, hairstyle and shirt color for Elaine</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/mammoth.webp"><img src="docs/screens/mammoth.webp" alt="A Woolly Mammoth and a Grove Stag beside Elaine, who carries a spear, in the Meadows"></a><br><sub>A Woolly Mammoth and a Grove Stag beside Elaine, who carries a spear, in the Meadows</sub></td>
    <td width="50%" align="center"><a href="docs/screens/rain-at-sunset.webp"><img src="docs/screens/rain-at-sunset.webp" alt="Rain at sunset on the Meadows coast"></a><br><sub>Rain at sunset on the Meadows coast</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/waterfall.webp"><img src="docs/screens/waterfall.webp" alt="Water falls off a cliff into a river of the Meadows"></a><br><sub>Water falls off a cliff into a river of the Meadows</sub></td>
    <td width="50%" align="center"><a href="docs/screens/drake.webp"><img src="docs/screens/drake.webp" alt="An Ash Drake and a Magma Beetle face Morgan, who carries a battle axe, in the Ashlands"></a><br><sub>An Ash Drake and a Magma Beetle face Morgan, who carries a battle axe, in the Ashlands</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/meadows.webp"><img src="docs/screens/meadows.webp" alt="Adrian by the faction heralds and the gate to the Ashlands"></a><br><sub>Adrian by the faction heralds and the gate to the Ashlands</sub></td>
    <td width="50%" align="center"><a href="docs/screens/herald.webp"><img src="docs/screens/herald.webp" alt="The Herald of Concordia offers passage to Campus Martius"></a><br><sub>The Herald of Concordia offers passage to Campus Martius</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/sigma-cut.webp"><img src="docs/screens/sigma-cut.webp" alt="Gawain cuts a Σ in the air with a greatsword, the first of three sword skills shaped after Greek letters"></a><br><sub>Gawain cuts a Σ in the air with a greatsword, the first of three sword skills shaped after Greek letters</sub></td>
    <td width="50%" align="center"><a href="docs/screens/campus-martius.webp"><img src="docs/screens/campus-martius.webp" alt="Fortuna leads in Campus Martius after taking a tower of Victoria"></a><br><sub>Fortuna leads in Campus Martius after taking a tower of Victoria</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/world-boss.webp"><img src="docs/screens/world-boss.webp" alt="The Bone Colossus glows as it winds up a sweeping attack"></a><br><sub>The Bone Colossus glows as it winds up a sweeping attack</sub></td>
    <td width="50%" align="center"><a href="docs/screens/centipede.webp"><img src="docs/screens/centipede.webp" alt="A Tomb Centipede and a Grave Spider close in on Elaine, who holds a crystal staff, in the Crypt"></a><br><sub>A Tomb Centipede and a Grave Spider close in on Elaine, who holds a crystal staff, in the Crypt</sub></td>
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
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/item-1-82cbcb9cbd.webp" width="48" alt="Sword"><br><sub>Sword</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/item-2-ddafe4b138.webp" width="48" alt="Health Potion"><br><sub>Health Potion</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/item-3-a29891f1db.webp" width="48" alt="Bone"><br><sub>Bone</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/item-4-fa55b2ea01.webp" width="48" alt="Leather Cap"><br><sub>Leather Cap</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/item-5-e9bb273ac3.webp" width="48" alt="Leather Tunic"><br><sub>Leather Tunic</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/item-6-b79aba34c3.webp" width="48" alt="Ash Blade"><br><sub>Ash Blade</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/item-7-b642778ccd.webp" width="48" alt="Ash Buckler"><br><sub>Ash Buckler</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/item-8-c21d26f68a.webp" width="48" alt="Linen Shirt"><br><sub>Linen Shirt</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/item-9-b747a457ee.webp" width="48" alt="Cloth Trousers"><br><sub>Cloth Trousers</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/item-10-0c687a9ae5.webp" width="48" alt="Plain Shoes"><br><sub>Plain Shoes</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/item-11-7b0e4545b8.webp" width="48" alt="Leather Boots"><br><sub>Leather Boots</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/item-12-af6758ac8b.webp" width="48" alt="Bone Buckler"><br><sub>Bone Buckler</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/item-13-aca90456a1.webp" width="48" alt="Bone Sword"><br><sub>Bone Sword</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/item-14-30e7054b8c.webp" width="48" alt="Minor Health Potion"><br><sub>Minor Health Potion</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/item-15-486cdfa699.webp" width="48" alt="Greater Health Potion"><br><sub>Greater Health Potion</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/item-16-2b0038f29b.webp" width="48" alt="Strength Potion"><br><sub>Strength Potion</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/item-17-b1a05bcdd8.webp" width="48" alt="Fishing Rod"><br><sub>Fishing Rod</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/icon-f578-3919266989.webp" width="48" alt="Minnow"><br><sub>Minnow</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/icon-f578-3919266989.webp" width="48" alt="Herring"><br><sub>Herring</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/icon-f578-3919266989.webp" width="48" alt="Golden Eel"><br><sub>Golden Eel</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/icon-f578-3919266989.webp" width="48" alt="Ember Eel"><br><sub>Ember Eel</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/icon-f578-3919266989.webp" width="48" alt="Pale Eel"><br><sub>Pale Eel</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/item-23-292c0b8dbc.webp" width="48" alt="Greatsword"><br><sub>Greatsword</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/item-24-b82ab6bb3f.webp" width="48" alt="Spear"><br><sub>Spear</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/item-25-aa5994765f.webp" width="48" alt="Battle Axe"><br><sub>Battle Axe</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/item-26-558f86c00d.webp" width="48" alt="War Hammer"><br><sub>War Hammer</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/item-27-9c250220eb.webp" width="48" alt="Crystal Staff"><br><sub>Crystal Staff</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/item-28-9cf6d192a4.webp" width="48" alt="Sabre"><br><sub>Sabre</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/item-29-8dc8a47721.webp" width="48" alt="Halberd"><br><sub>Halberd</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/item-30-1e5b0d4518.webp" width="48" alt="Morning Star"><br><sub>Morning Star</sub></td>
  </tr>
</table>

### Monsters

<table>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/monsters-0-7275119b59.webp" height="96" alt="Skeleton"><br><sub>Skeleton</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/monsters-1-5ab27fc846.webp" height="96" alt="Ash Skeleton"><br><sub>Ash Skeleton</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/monsters-2-1680a9f523.webp" height="96" alt="Crypt Skeleton"><br><sub>Crypt Skeleton</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/monsters-3-86ab39b9cf.webp" height="96" alt="Bone Colossus"><br><sub>Bone Colossus</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/monsters-4-0258985780.webp" height="96" alt="Warden of Mars"><br><sub>Warden of Mars</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/monsters-5-e67b94ac1b.webp" height="96" alt="Guardian"><br><sub>Guardian</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/monsters-6-9cd89212ff.webp" height="96" alt="Tower"><br><sub>Tower</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/monsters-7-feee2830cc.webp" height="96" alt="Spider"><br><sub>Spider</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/monsters-8-16ae4a6acd.webp" height="96" alt="Brood Mother"><br><sub>Brood Mother</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/monsters-9-6b0e8473d2.webp" height="96" alt="Wildcat"><br><sub>Wildcat</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/monsters-10-f589bcce8a.webp" height="96" alt="Cinder Scorpion"><br><sub>Cinder Scorpion</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/monsters-11-57e2c954ed.webp" height="96" alt="Ember Salamander"><br><sub>Ember Salamander</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/monsters-12-4a08e6c8cb.webp" height="96" alt="Bone Hound"><br><sub>Bone Hound</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/monsters-13-bdbd39b656.webp" height="96" alt="Grove Stag"><br><sub>Grove Stag</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/monsters-14-30bdd26dc3.webp" height="96" alt="Tusked Boar"><br><sub>Tusked Boar</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/monsters-15-3b12041251.webp" height="96" alt="Mossback Tortoise"><br><sub>Mossback Tortoise</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/monsters-16-4b95b8971a.webp" height="96" alt="Blade Mantis"><br><sub>Blade Mantis</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/monsters-17-8e229ba5bb.webp" height="96" alt="Woolly Mammoth"><br><sub>Woolly Mammoth</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/monsters-18-275b2dadd0.webp" height="96" alt="Magma Beetle"><br><sub>Magma Beetle</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/monsters-19-2e6ead567e.webp" height="96" alt="Ash Drake"><br><sub>Ash Drake</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/monsters-20-e3a1c1bfcb.webp" height="96" alt="Ash Raptor"><br><sub>Ash Raptor</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/monsters-21-4b0f72f18a.webp" height="96" alt="Grave Spider"><br><sub>Grave Spider</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/monsters-22-53ec71442c.webp" height="96" alt="Tomb Centipede"><br><sub>Tomb Centipede</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/monsters-23-b3b735372f.webp" height="96" alt="Plague Rat"><br><sub>Plague Rat</sub></td>
  </tr>
</table>

### NPCs

<table>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/npcs-0-b0812e296f.webp" height="96" alt="Guard"><br><sub>Guard</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/npcs-1-7e3066c3a8.webp" height="96" alt="Merchant"><br><sub>Merchant</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/npcs-2-be3d57c2b3.webp" height="96" alt="Healer"><br><sub>Healer</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/npcs-3-425a2705d7.webp" height="96" alt="Ash Warden"><br><sub>Ash Warden</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/npcs-4-8eb3308acd.webp" height="96" alt="Storyteller"><br><sub>Storyteller</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/npcs-5-2171973326.webp" height="96" alt="Trainer"><br><sub>Trainer</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/npcs-6-7cbafe0ed0.webp" height="96" alt="Herald of Concordia"><br><sub>Herald of Concordia</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/npcs-7-beae4b72d8.webp" height="96" alt="Herald of Fortuna"><br><sub>Herald of Fortuna</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/npcs-8-d0ed55ac14.webp" height="96" alt="Herald of Victoria"><br><sub>Herald of Victoria</sub></td>
  </tr>
</table>

### Skills

<table>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-1-still-79c9d658a1.webp" width="128" alt="Thrust"><br><sub>Thrust</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-2-still-81ba57e801.webp" width="128" alt="Kick"><br><sub>Kick</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-3-still-0fe92b2aae.webp" width="128" alt="Second Wind"><br><sub>Second Wind</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-4-still-1ce1dee54a.webp" width="128" alt="Whirlwind"><br><sub>Whirlwind</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-5-still-9b2a526b05.webp" width="128" alt="Strike"><br><sub>Strike</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-6-still-036e5799c0.webp" width="128" alt="Earthsplitter"><br><sub>Earthsplitter</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-7-still-4ae1247e58.webp" width="128" alt="Frost Nova"><br><sub>Frost Nova</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-8-still-da0bdea6e8.webp" width="128" alt="Searing Arc"><br><sub>Searing Arc</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-9-still-079f51ef44.webp" width="128" alt="Stormcaller"><br><sub>Stormcaller</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-10-still-4b5db22ab3.webp" width="128" alt="Phantom Rush"><br><sub>Phantom Rush</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-11-still-4c2c37b4a1.webp" width="128" alt="Tempest Flurry"><br><sub>Tempest Flurry</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-12-still-caf545253f.webp" width="128" alt="Skyrend"><br><sub>Skyrend</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-13-still-b1ccf410c6.webp" width="128" alt="Cyclone"><br><sub>Cyclone</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-14-still-5b718f204f.webp" width="128" alt="Severing Moon"><br><sub>Severing Moon</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-15-still-0485c4bf52.webp" width="128" alt="Return Cut"><br><sub>Return Cut</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-16-still-d4007dcecd.webp" width="128" alt="Overhead Cut"><br><sub>Overhead Cut</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-17-still-2391e3e8a6.webp" width="128" alt="Cast a Line"><br><sub>Cast a Line</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-18-still-a6d997572a.webp" width="128" alt="Wait for a Bite"><br><sub>Wait for a Bite</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-19-still-b71e20350a.webp" width="128" alt="Feel a Bite"><br><sub>Feel a Bite</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-20-still-784fe43f48.webp" width="128" alt="Reel In"><br><sub>Reel In</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-21-still-be16d9b173.webp" width="128" alt="Sigma Cut"><br><sub>Sigma Cut</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-22-still-c63ec0c298.webp" width="128" alt="Omega Cut"><br><sub>Omega Cut</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-23-still-b1b9466770.webp" width="128" alt="Psi Cut"><br><sub>Psi Cut</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-24-still-bbd75231db.webp" width="128" alt="Pounce"><br><sub>Pounce</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-25-still-8307a300ab.webp" width="128" alt="Sting"><br><sub>Sting</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-26-still-e1562d8127.webp" width="128" alt="Ember Bite"><br><sub>Ember Bite</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-27-still-e6b7ff4a08.webp" width="128" alt="Grave Bite"><br><sub>Grave Bite</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-28-still-28330cba9a.webp" width="128" alt="Antler Charge"><br><sub>Antler Charge</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-29-still-3edc9e30df.webp" width="128" alt="Gore"><br><sub>Gore</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-30-still-dbd3098576.webp" width="128" alt="Snapping Bite"><br><sub>Snapping Bite</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-31-still-9bb5cefa03.webp" width="128" alt="Scythe Strike"><br><sub>Scythe Strike</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-32-still-ea71a020bc.webp" width="128" alt="Tusk Sweep"><br><sub>Tusk Sweep</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-33-still-09da1365ff.webp" width="128" alt="Horn Toss"><br><sub>Horn Toss</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-34-still-88c24585f3.webp" width="128" alt="Flame Snap"><br><sub>Flame Snap</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-35-still-ba9f890fbd.webp" width="128" alt="Rending Claw"><br><sub>Rending Claw</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-36-still-2fac194e09.webp" width="128" alt="Venom Fang"><br><sub>Venom Fang</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-37-still-29390442da.webp" width="128" alt="Pincer Bite"><br><sub>Pincer Bite</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/skill-38-still-1943d239c8.webp" width="128" alt="Gnaw"><br><sub>Gnaw</sub></td>
  </tr>
</table>

### Lands

<table>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/land-0-10a76ac101.webp" width="144" alt="Meadows"><br><sub>Meadows</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/land-1-bcd6f1539d.webp" width="144" alt="Ashlands"><br><sub>Ashlands</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/land-2-76007a5b34.webp" width="144" alt="Crypt"><br><sub>Crypt</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/land-3-86260fdc62.webp" width="144" alt="Campus Martius"><br><sub>Campus Martius</sub></td>
  </tr>
</table>

### Character previews

<table>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/characters-0-4cd029e2e7.webp" height="96" alt="Slight, Short"><br><sub>Slight, Short</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/characters-1-3b9c3337de.webp" height="96" alt="Slight, Long"><br><sub>Slight, Long</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/characters-2-d8025bd421.webp" height="96" alt="Slight, Tied back"><br><sub>Slight, Tied back</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/characters-3-4a0a00d5ea.webp" height="96" alt="Slight, Short, with a beard"><br><sub>Slight, Short, with a beard</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/characters-4-ae6cf82458.webp" height="96" alt="Slight, Bald, with a beard"><br><sub>Slight, Bald, with a beard</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/characters-5-4192c0aa86.webp" height="96" alt="Slight, Bald"><br><sub>Slight, Bald</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/characters-6-8955b38cd3.webp" height="96" alt="Broad, Short"><br><sub>Broad, Short</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/characters-7-5dce9ca894.webp" height="96" alt="Broad, Long"><br><sub>Broad, Long</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/characters-8-cb54803f9d.webp" height="96" alt="Broad, Tied back"><br><sub>Broad, Tied back</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/characters-9-5ac1916a90.webp" height="96" alt="Broad, Short, with a beard"><br><sub>Broad, Short, with a beard</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/characters-10-4547ff0fea.webp" height="96" alt="Broad, Bald, with a beard"><br><sub>Broad, Bald, with a beard</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/characters-11-8a59e5ac25.webp" height="96" alt="Broad, Bald"><br><sub>Broad, Bald</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/characters-12-c851e3ca2d.webp" height="96" alt="Strong, Short"><br><sub>Strong, Short</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/characters-13-bebd6d7bc1.webp" height="96" alt="Strong, Long"><br><sub>Strong, Long</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/characters-14-7d720f7e36.webp" height="96" alt="Strong, Tied back"><br><sub>Strong, Tied back</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/characters-15-59c20115ae.webp" height="96" alt="Strong, Short, with a beard"><br><sub>Strong, Short, with a beard</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/characters-16-0e3dce8bdd.webp" height="96" alt="Strong, Bald, with a beard"><br><sub>Strong, Bald, with a beard</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/characters-17-1578ea0d7c.webp" height="96" alt="Strong, Bald"><br><sub>Strong, Bald</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/characters-18-af92ae025f.webp" height="96" alt="Heavy, Short"><br><sub>Heavy, Short</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/characters-19-c6d3993efd.webp" height="96" alt="Heavy, Long"><br><sub>Heavy, Long</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/characters-20-7bdba5f84c.webp" height="96" alt="Heavy, Tied back"><br><sub>Heavy, Tied back</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/characters-21-c5792ec7f6.webp" height="96" alt="Heavy, Short, with a beard"><br><sub>Heavy, Short, with a beard</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/characters-22-f9d36ee9d5.webp" height="96" alt="Heavy, Bald, with a beard"><br><sub>Heavy, Bald, with a beard</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/424556faa802625b3b2493a98962be0fc7c9e035/catalogue/characters-23-88006c88b2.webp" height="96" alt="Heavy, Bald"><br><sub>Heavy, Bald</sub></td>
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
