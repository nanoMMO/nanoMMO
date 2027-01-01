# nanoMMO - An MMO Built from Scratch in C++

Learn how a Massive Multiplayer Online Role-Playing Game brings together the most fundamental and advanced techniques and algorithms to drive a persistent world as a distributed-system simulation at scale. nanoMMO is an open-source MMORPG (attempt) being built from scratch in C++ (and other languages). Alongside the project, a video series documents many of the decisions and programming needed to engineer such a complex project, from the client that draws the world to the servers that keep it running. The mission statement of the project is to have an as professional as possible project that works and is representative of what you might find yourself facing if you went to work as a senior software engineer in the industry even in the age of AI.

To accomplish this, A.I. is used throughout the development project, including the process of making the videos. However, this is done with attention to detail, care, dedication, and continuous improvement, with little left to chance. I would like anyone who digs into the project even a little bit, or watches even one video, to feel like they have learnt something.

<p align="center">
  <a href="https://github.com/nanoMMO/nanoMMO/releases/latest"><img src="https://img.shields.io/github/v/release/nanoMMO/nanoMMO?style=for-the-badge&amp;label=Download&amp;color=e8553e" alt="Download the latest release"></a>
  <a href="https://nanommo-live.nenuadrian.com/play/"><img src="https://img.shields.io/badge/LIVE-Web%20Client-2ea44f?style=for-the-badge" alt="LIVE Web Client"></a>
  <a href="https://nanommo-live.nenuadrian.com/"><img src="https://img.shields.io/badge/LIVE-Website-2ea44f?style=for-the-badge" alt="LIVE Website"></a>
  <a href="https://discord.gg/VN4FYCXth5"><img src="https://img.shields.io/badge/Discord-Join%20the%20chat-5865F2?style=for-the-badge&amp;logo=discord&amp;logoColor=white" alt="Join the chat on Discord"></a>
  <a href="https://www.reddit.com/r/nanoMMO/"><img src="https://img.shields.io/badge/Reddit-r%2FnanoMMO-FF4500?style=for-the-badge&amp;logo=reddit&amp;logoColor=white" alt="The community on Reddit"></a>
</p>

<p align="center">
  <a href="docs/getting-started.md">Build locally</a> ·
  <a href="docs/networking.md">Explore the architecture</a> ·
  <a href="CONTRIBUTING.md">Contribute</a> ·
  <a href="https://www.youtube.com/playlist?list=PLJcOiy0pkaG4">Watch the series</a> ·
  <a href="https://nanommo.github.io">Documentation</a> ·
  <a href="https://nanommo-live.nenuadrian.com/">Rankings and shop of the live game</a>
</p>

<div align="center">
  <a href="https://www.youtube.com/playlist?list=PLJcOiy0pkaG4"><img src="https://img.shields.io/badge/YouTube-watch%20the%20series-FF0000?logo=youtube&amp;logoColor=white" alt="YouTube"></a>
  <a href="https://github.com/nanoMMO/nanoMMO/actions/workflows/ci.yml"><img src="https://github.com/nanoMMO/nanoMMO/actions/workflows/ci.yml/badge.svg" alt="CI"></a>
  <a href="https://github.com/nanoMMO/nanoMMO/actions/workflows/dependencies.yml"><img src="https://github.com/nanoMMO/nanoMMO/actions/workflows/dependencies.yml/badge.svg" alt="Dependencies"></a>
  <a href="https://github.com/nanoMMO/nanoMMO/actions/workflows/ci.yml"><img src="https://img.shields.io/github/check-runs/nanoMMO/nanoMMO/main?nameFilter=build&amp;label=Linux" alt="Linux"></a>
  <a href="https://github.com/nanoMMO/nanoMMO/actions/workflows/ci.yml"><img src="https://img.shields.io/github/check-runs/nanoMMO/nanoMMO/main?nameFilter=windows&amp;label=Windows" alt="Windows"></a>
  <a href="https://github.com/nanoMMO/nanoMMO/actions/workflows/ci.yml"><img src="https://img.shields.io/github/check-runs/nanoMMO/nanoMMO/main?nameFilter=tidy&amp;label=clang-tidy" alt="clang-tidy"></a>
  <a href="https://github.com/nanoMMO/nanoMMO/actions/workflows/ci.yml"><img src="https://img.shields.io/github/check-runs/nanoMMO/nanoMMO/main?nameFilter=sanitize%20%28asan%29&amp;label=ASan%20%2B%20UBSan" alt="AddressSanitizer and UBSan"></a>
  <a href="https://github.com/nanoMMO/nanoMMO/actions/workflows/ci.yml"><img src="https://img.shields.io/github/check-runs/nanoMMO/nanoMMO/main?nameFilter=sanitize%20%28tsan%29&amp;label=TSan" alt="ThreadSanitizer"></a>
  <a href="https://github.com/nanoMMO/nanoMMO/actions/workflows/ci.yml"><img src="https://img.shields.io/github/check-runs/nanoMMO/nanoMMO/main?nameFilter=fuzz&amp;label=fuzzing" alt="Fuzzing"></a>
  <a href="https://huggingface.co/nenuadrian"><img src="https://img.shields.io/badge/Hugging%20Face-trained%20models-FFD21E?logo=huggingface&amp;logoColor=black" alt="The trained models on Hugging Face"></a>
  <a href="https://nanommo.github.io/coverage/"><img src="https://img.shields.io/endpoint?url=https%3A%2F%2Fnanommo.github.io%2Fcoverage%2Fbadge.json" alt="Coverage"></a>
</div>

Long-term questions:

 * Can we develop an engaging educational project that can be leveraged in courses of incremental levels of difficulty (from high school to university or other venues)?
 * Can we build an MMO A.I. harness in a framework flexible enough that the world can evolve in a way that allows an agent (or multiple) to adapt the world to its players and create on the fly while being able to dynamically and efficiently stream the needed content to players?
 * Can we incorporate effectively other elements of machine learning such as using Reinforcement Learning for training monsters to act in the world, and create a process for doing that in an educational and scalable manner?
 * Is it possible to have a long-term, hosted, community-developed MMO, with AI in the loop even at runtime, that both humans and AI would play? Incorporated with streaming technology for edutainment?
 
## Contents

- [Drawn from code](#drawn-from-code)
- [Get started](#get-started)
- [Architecture](#architecture)
- [Performance](#performance)
- [Observability](#observability)
- [Catalog preview](#catalog-preview), with [items](#items), [monsters](#monsters), [NPCs](#npcs)
  and [lands](#lands)
- [Contributing](#contributing)
- [Licence](#licence)

<div align="center">

![A player logs in, picks a character on a Griffin and arrives in the square of Kindlewick. Heart of Stone splits open under a herd of mammoths, Scorched Earth blows up around the Bone Colossus, two guilds fight a war, and the Griffin flies over the town to a floating island](docs/screens/game.gif)

</div>

<table>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/town.webp"><img src="docs/screens/town.webp" alt="Kindlewick, the walled town of the Meadows, from above at sunset"></a><br><sub>Kindlewick, the walled town of the Meadows, from above at sunset</sub></td>
    <td width="50%" align="center"><a href="docs/screens/high-street.webp"><img src="docs/screens/high-street.webp" alt="The high street of Kindlewick at night, with crooked houses, shop signs and lanterns grown from a few numbers in a file"></a><br><sub>The high street of Kindlewick at night, with crooked houses, shop signs and lanterns grown from a few numbers in a file</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/village.webp"><img src="docs/screens/village.webp" alt="The square of Kindlewick in the morning, with its fountain, fir and clock tower"></a><br><sub>The square of Kindlewick in the morning, with its fountain, fir and clock tower</sub></td>
    <td width="50%" align="center"><a href="docs/screens/automatons.webp"><img src="docs/screens/automatons.webp" alt="A clockwork violinist plays in the square for Elaine and Nimue"></a><br><sub>A clockwork violinist plays in the square for Elaine and Nimue</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/christmas-tree.webp"><img src="docs/screens/christmas-tree.webp" alt="Elaine by the Christmas tree in the town square after sunset, a fir that wears lights, baubles, a star and presents"></a><br><sub>Elaine by the Christmas tree in the town square after sunset, a fir that wears lights, baubles, a star and presents</sub></td>
    <td width="50%" align="center"><a href="docs/screens/pets.webp"><img src="docs/screens/pets.webp" alt="Three players cross the square with their pets, a Kitten, a Drakeling and a Bone Pup"></a><br><sub>Three players cross the square with their pets, a Kitten, a Drakeling and a Bone Pup</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/griffin.webp"><img src="docs/screens/griffin.webp" alt="A player rides the Griffin over the meadows, below the floating islands"></a><br><sub>A player rides the Griffin over the meadows, below the floating islands</sub></td>
    <td width="50%" align="center"><a href="docs/screens/islands.webp"><img src="docs/screens/islands.webp" alt="A floating island, whose stream falls off its edge"></a><br><sub>A floating island, whose stream falls off its edge</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/castle.webp"><img src="docs/screens/castle.webp" alt="The castle of Candlemere, at the end of its bridge"></a><br><sub>The castle of Candlemere, at the end of its bridge</sub></td>
    <td width="50%" align="center"><a href="docs/screens/corrupted.webp"><img src="docs/screens/corrupted.webp" alt="Gawain faces a corrupted Woolly Mammoth, whose flank has turned into black squares"></a><br><sub>Gawain faces a corrupted Woolly Mammoth, whose flank has turned into black squares</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/heart-of-stone.webp"><img src="docs/screens/heart-of-stone.webp" alt="Heart of Stone raises a rock out of the ground, which splits open on violet crystals"></a><br><sub>Heart of Stone raises a rock out of the ground, which splits open on violet crystals</sub></td>
    <td width="50%" align="center"><a href="docs/screens/scorched-earth.webp"><img src="docs/screens/scorched-earth.webp" alt="Scorched Earth blows up around a player"></a><br><sub>Scorched Earth blows up around a player</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/omega-cut.webp"><img src="docs/screens/omega-cut.webp" alt="Gawain cuts an Ω in the air with a greatsword, one of two sword skills shaped after Greek letters"></a><br><sub>Gawain cuts an Ω in the air with a greatsword, one of two sword skills shaped after Greek letters</sub></td>
    <td width="50%" align="center"><a href="docs/screens/constellation.webp"><img src="docs/screens/constellation.webp" alt="Nimue strikes the Bone Colossus from six places with Constellation, which joins them with stars"></a><br><sub>Nimue strikes the Bone Colossus from six places with Constellation, which joins them with stars</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/world-boss.webp"><img src="docs/screens/world-boss.webp" alt="The Bone Colossus charges at a player in the desert of the Ashlands"></a><br><sub>The Bone Colossus charges at a player in the desert of the Ashlands</sub></td>
    <td width="50%" align="center"><a href="docs/screens/brood-mother.webp"><img src="docs/screens/brood-mother.webp" alt="Morgan in front of the Brood Mother and her spiders in the Meadows"></a><br><sub>Morgan in front of the Brood Mother and her spiders in the Meadows</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/guild-war.webp"><img src="docs/screens/guild-war.webp" alt="Two guilds at war in the Meadows, with their kills on the board at the top"></a><br><sub>Two guilds at war in the Meadows, with their kills on the board at the top</sub></td>
    <td width="50%" align="center"><a href="docs/screens/faction-battle.webp"><img src="docs/screens/faction-battle.webp" alt="Fortuna fights its way into the fort of Concordia in Campus Martius, whose towers throw magic"></a><br><sub>Fortuna fights its way into the fort of Concordia in Campus Martius, whose towers throw magic</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/mammoth.webp"><img src="docs/screens/mammoth.webp" alt="A Woolly Mammoth and a Grove Stag beside Elaine, who carries a spear, in the Meadows"></a><br><sub>A Woolly Mammoth and a Grove Stag beside Elaine, who carries a spear, in the Meadows</sub></td>
    <td width="50%" align="center"><a href="docs/screens/meadows.webp"><img src="docs/screens/meadows.webp" alt="A player and a Drakeling between the warp gates and a pair of mammoths, outside the town wall"></a><br><sub>A player and a Drakeling between the warp gates and a pair of mammoths, outside the town wall</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/waterfall.webp"><img src="docs/screens/waterfall.webp" alt="Water falls off a cliff into a river of the Meadows"></a><br><sub>Water falls off a cliff into a river of the Meadows</sub></td>
    <td width="50%" align="center"><a href="docs/screens/rain-at-sunset.webp"><img src="docs/screens/rain-at-sunset.webp" alt="Rain at sunset on the Meadows coast"></a><br><sub>Rain at sunset on the Meadows coast</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/drake.webp"><img src="docs/screens/drake.webp" alt="An Ash Drake and a Magma Beetle face Morgan, who carries a battle axe, in the Ashlands"></a><br><sub>An Ash Drake and a Magma Beetle face Morgan, who carries a battle axe, in the Ashlands</sub></td>
    <td width="50%" align="center"><a href="docs/screens/centipede.webp"><img src="docs/screens/centipede.webp" alt="A Tomb Centipede and a Grave Spider close in on Elaine, who holds a crystal staff, in the Crypt"></a><br><sub>A Tomb Centipede and a Grave Spider close in on Elaine, who holds a crystal staff, in the Crypt</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/wires.webp"><img src="docs/screens/wires.webp" alt="A standing glass sends a wave through the Meadows that shows the triangles the land is drawn with"></a><br><sub>A standing glass sends a wave through the Meadows that shows the triangles the land is drawn with</sub></td>
    <td width="50%" align="center"><a href="docs/screens/merchant.webp"><img src="docs/screens/merchant.webp" alt="The Merchant sells each item of the game for aurei, in a tab per kind"></a><br><sub>The Merchant sells each item of the game for aurei, in a tab per kind</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/login.webp"><img src="docs/screens/login.webp" alt="The login, in front of the town of the Meadows at dusk"></a><br><sub>The login, in front of the town of the Meadows at dusk</sub></td>
    <td width="50%" align="center"><a href="docs/screens/character.webp"><img src="docs/screens/character.webp" alt="Choosing who to play, with the last one already picked"></a><br><sub>Choosing who to play, with the last one already picked</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/new-character.webp"><img src="docs/screens/new-character.webp" alt="Choosing a build, skin tone, face and hairstyle for Rowan"></a><br><sub>Choosing a build, skin tone, face and hairstyle for Rowan</sub></td>
    <td width="50%" align="center"><a href="docs/screens/character-window.webp"><img src="docs/screens/character-window.webp" alt="The gear, health and experience of a character"></a><br><sub>The gear, health and experience of a character</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/bag.webp"><img src="docs/screens/bag.webp" alt="The bag, with a potion picked"></a><br><sub>The bag, with a potion picked</sub></td>
    <td width="50%" align="center"><a href="docs/screens/crafting.webp"><img src="docs/screens/crafting.webp" alt="The recipe for a Bone Shield"></a><br><sub>The recipe for a Bone Shield</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/quests.webp"><img src="docs/screens/quests.webp" alt="Meeting the people of Kindlewick in the quest log"></a><br><sub>Meeting the people of Kindlewick in the quest log</sub></td>
    <td width="50%" align="center"><a href="docs/screens/help.webp"><img src="docs/screens/help.webp" alt="The help on moving, beside the settings"></a><br><sub>The help on moving, beside the settings</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/lightning.webp"><img src="docs/screens/lightning.webp" alt="Lightning over the sea at dusk"></a><br><sub>Lightning over the sea at dusk</sub></td>
    <td width="50%" align="center"><a href="docs/screens/fireflies.webp"><img src="docs/screens/fireflies.webp" alt="Fireflies over the grass outside the town wall after dusk"></a><br><sub>Fireflies over the grass outside the town wall after dusk</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/wisps.webp"><img src="docs/screens/wisps.webp" alt="Wisps over the glowing water of the Crypt"></a><br><sub>Wisps over the glowing water of the Crypt</sub></td>
    <td width="50%" align="center"><a href="docs/screens/fire-rain.webp"><img src="docs/screens/fire-rain.webp" alt="Fire rains down on the lava of the Ashlands"></a><br><sub>Fire rains down on the lava of the Ashlands</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/ash.webp"><img src="docs/screens/ash.webp" alt="Ash falls over the crust and glowing seams of the lava at night"></a><br><sub>Ash falls over the crust and glowing seams of the lava at night</sub></td>
    <td width="50%" align="center"><a href="docs/screens/gates.webp"><img src="docs/screens/gates.webp" alt="The Tapers, a platform of worn stone with the gates to the Crypt, the Ashlands and Candlemere"></a><br><sub>The Tapers, a platform of worn stone with the gates to the Crypt, the Ashlands and Candlemere</sub></td>
  </tr>
</table>

## Drawn from code

I'm striving for code to drive the entire graphics pipeline, which means the characters and their
animations, the buildings, the weapons and the rest of the assets come from maths and C++ in this
repository, in place of models, textures and animations made in an editor and downloaded. The world
in the pictures above is built that way, from a few numbers in `data/` that the client turns into
meshes as it loads, such as a sword's blade and guard, the rig and limbs of a figure, or a town's
houses and campfires. I think this is worth doing because a change to how the game looks becomes a
diff that's reviewed and tested like the rest of the code, and a look made of numbers is one an agent
could write while a world runs, which is one of the long-term questions above. The game started on Mixamo's characters and
Quaternius's sword and skeleton, which are all gone now, while the fonts, the icons, the music and
the sounds of the skills and the weather are files ([Drawn from code](docs/graphics.md#drawn-from-code)
has the full list).

## Get started

[Getting started](docs/getting-started.md) goes from a clone to playing, a step at a time, on macOS
and Ubuntu 24.04, with what each error means. A coding agent can take you through it, whether you
want to play, run a server or contribute, once you give it this prompt.

```text
Set up nanoMMO with me from https://github.com/nanoMMO/nanoMMO
and read skills/nanommo/SKILL.md first.
```

The short version takes you as far as the login server.

```bash
git clone https://github.com/nanoMMO/nanoMMO.git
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

Then start the world and the game, each in a new terminal.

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
[Migrations](docs/saving.md#migrations)). The clients talk to the servers over TLS, with
certificates from a private authority, which `scripts/certificates.sh` makes the first time (see
[TLS](docs/accounts.md#tls)). The client asks the login server on `localhost`, or on the host you
give it, and how to play from another computer is in
[Getting started](docs/getting-started.md#6-play-from-another-computer).

`common/protocol/nanommo.proto` is the contract between the client and the servers. The build runs protoc on
it, and all sides use the C++ it generates. Items, monsters and NPCs are data (see
[Content](docs/content.md)).

## Architecture

The game and the systems around it are open to read, from the messages a client sends to the
reasons behind each design choice.

<p align="center">
  <a href="docs/screens/architecture.webp"><img src="docs/screens/architecture.webp" alt="The architecture in columns. The desktop client, the bots and the browser client through its WebSocket gateway reach the login server, the worlds Ember and Frost and the Campus Martius of both over protobuf on TLS, TCP and UDP. The servers share Redis and Consul, pass their chat on through a stream in Redis, and keep players in MySQL, which the saver fills from Redis, while the recorder sends events to ClickHouse. Prometheus, Alloy, Pyroscope, Alertmanager, Loki and Tempo watch it all for Grafana's dashboards, beside mvGPT, which writes the stories, and smollerGraph, which checks the content"></a><br>
  <sub>The clients, the servers and what runs beside them, as <code>compose.yaml</code> runs them</sub>
</p>

- [Networking](docs/networking.md) explains how clients and servers exchange game messages.
- [Anti-cheat](docs/anti-cheat.md) lists what the servers check and what a modified client gets when it breaks a rule.
- [Saving players](docs/saving.md) follows player data through Redis and MySQL.
- [Code style and checks](docs/checks.md) covers tests, static analysis, sanitizers and fuzzing.
- [Patterns in the code](docs/patterns.md) lists the design patterns that the code follows, with the book chapters and articles that explain them.
- [Algorithms in the code](docs/algorithms.md) lists the algorithms and data structures from Sedgewick and Wayne's *Algorithms, 4th Edition* that the code uses, with links to the book's site.
- [AI](docs/ai/README.md) covers the storyteller, the reinforcement learning that taught a spider to walk, and the plan for agents that change a world as it runs. The [trained models](docs/ai/models.md) are on Hugging Face.
- [Architecture decisions](docs/decisions/README.md) record the choices behind the game and their trade-offs.
- [Postmortems](docs/postmortems/README.md) document failures and what was learned from them.

## Performance

The server has 50 ms for a tick and the client 16.7 ms for a frame. [Performance](docs/performance.md) has more
measurements, the machines, and the commands to repeat them.

| Measured on December 31, 2026 and January 1, 2027 | Machine | Result |
|---|---|---|
| The hosted world with 61 players and 824 monsters in a war of two guilds | 2 vCPUs of an AMD EPYC 9J14 | 20 ticks a second, 4.6 ms a tick, p99 16.8 ms, 13% of a vCPU, 79 MB |
| A tick for 400 players within 70 m, without sockets | The same | 13.4 ms, p99 35.3 ms |
| One world with 1,000 bots that log in, hunt and do quests | Apple M4 Pro | 20 ticks a second, 42.5 ms a tick, p99 49.9 ms |
| A frame of the town with 100 other players, at 1920×1080 on High | The same | 10.0 ms, p99 11.8 ms |
| Loading the Meadows, which are 512 m wide and have the town in them | The same | 0.9 s |
| The browser client in Chrome, from opening the page to the loading screen and to the town | The same | 0.9 and 5.5 s on a first visit, 0.5 and 3.7 s later |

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

[Explore the full catalogue](https://nanommo.github.io/catalogue/) to see the skills in motion and inspect the maps up close.

### Items

<table>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/item-1-9370bb152b.webp" width="48" alt="Sword"><br><sub>Sword</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/item-2-be54251d89.webp" width="48" alt="Health Potion"><br><sub>Health Potion</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/item-3-74228ad3a0.webp" width="48" alt="Bone"><br><sub>Bone</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/item-4-da3cdbed67.webp" width="48" alt="Leather Cap"><br><sub>Leather Cap</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/item-5-c90104e854.webp" width="48" alt="Leather Tunic"><br><sub>Leather Tunic</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/item-6-99ea968195.webp" width="48" alt="Ash Blade"><br><sub>Ash Blade</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/item-7-d8be748946.webp" width="48" alt="Ash Shield"><br><sub>Ash Shield</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/item-8-1982f19ffc.webp" width="48" alt="Linen Shirt"><br><sub>Linen Shirt</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/item-9-1949c2c645.webp" width="48" alt="Cloth Trousers"><br><sub>Cloth Trousers</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/item-10-9843c1e2a5.webp" width="48" alt="Plain Shoes"><br><sub>Plain Shoes</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/item-11-2eb23d3986.webp" width="48" alt="Leather Boots"><br><sub>Leather Boots</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/item-12-f1f93d268d.webp" width="48" alt="Bone Shield"><br><sub>Bone Shield</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/item-13-a92df4e730.webp" width="48" alt="Bone Sword"><br><sub>Bone Sword</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/item-14-336d025277.webp" width="48" alt="Minor Health Potion"><br><sub>Minor Health Potion</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/item-15-4dfe895721.webp" width="48" alt="Greater Health Potion"><br><sub>Greater Health Potion</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/item-16-d781033f41.webp" width="48" alt="Strength Potion"><br><sub>Strength Potion</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/item-17-a427750ef2.webp" width="48" alt="Fishing Rod"><br><sub>Fishing Rod</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/icon-f578-3919266989.webp" width="48" alt="Minnow"><br><sub>Minnow</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/icon-f578-3919266989.webp" width="48" alt="Herring"><br><sub>Herring</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/icon-f578-3919266989.webp" width="48" alt="Golden Eel"><br><sub>Golden Eel</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/icon-f578-3919266989.webp" width="48" alt="Ember Eel"><br><sub>Ember Eel</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/icon-f578-3919266989.webp" width="48" alt="Pale Eel"><br><sub>Pale Eel</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/item-23-350823bedc.webp" width="48" alt="Greatsword"><br><sub>Greatsword</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/item-24-a28b97e597.webp" width="48" alt="Spear"><br><sub>Spear</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/item-25-d279500603.webp" width="48" alt="Battle Axe"><br><sub>Battle Axe</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/item-26-26fc948599.webp" width="48" alt="War Hammer"><br><sub>War Hammer</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/item-27-09e8f2d4a3.webp" width="48" alt="Crystal Staff"><br><sub>Crystal Staff</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/item-28-ca5f25f893.webp" width="48" alt="Sabre"><br><sub>Sabre</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/item-29-a654611341.webp" width="48" alt="Halberd"><br><sub>Halberd</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/item-30-1480afbb15.webp" width="48" alt="Morning Star"><br><sub>Morning Star</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/item-31-e0e23530b2.webp" width="48" alt="Kitten"><br><sub>Kitten</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/item-32-b4d988ab56.webp" width="48" alt="Bone Pup"><br><sub>Bone Pup</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/item-33-93c7d3fed9.webp" width="48" alt="Drakeling"><br><sub>Drakeling</sub></td>
  </tr>
</table>

### Monsters

<table>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/monsters-0-898cb7bb5c.webp" height="96" alt="Skeleton"><br><sub>Skeleton</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/monsters-1-17f2b45d14.webp" height="96" alt="Ash Skeleton"><br><sub>Ash Skeleton</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/monsters-2-3b1a839971.webp" height="96" alt="Crypt Skeleton"><br><sub>Crypt Skeleton</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/monsters-3-bcaa450bc7.webp" height="96" alt="Bone Colossus"><br><sub>Bone Colossus</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/monsters-4-f4c076b560.webp" height="96" alt="Warden of Mars"><br><sub>Warden of Mars</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/monsters-5-61833533a5.webp" height="96" alt="Guardian"><br><sub>Guardian</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/monsters-6-c596bd5f45.webp" height="96" alt="Tower"><br><sub>Tower</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/monsters-7-f86e3a7616.webp" height="96" alt="Spider"><br><sub>Spider</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/monsters-8-c19d4c292b.webp" height="96" alt="Brood Mother"><br><sub>Brood Mother</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/monsters-9-967820e6f1.webp" height="96" alt="Wildcat"><br><sub>Wildcat</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/monsters-10-490df1c5e1.webp" height="96" alt="Cinder Scorpion"><br><sub>Cinder Scorpion</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/monsters-11-4ec3377f5d.webp" height="96" alt="Ember Salamander"><br><sub>Ember Salamander</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/monsters-12-1c9885686e.webp" height="96" alt="Bone Hound"><br><sub>Bone Hound</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/monsters-13-ab22451615.webp" height="96" alt="Grove Stag"><br><sub>Grove Stag</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/monsters-14-26ee1c2304.webp" height="96" alt="Tusked Boar"><br><sub>Tusked Boar</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/monsters-15-33f8d03636.webp" height="96" alt="Mossback Tortoise"><br><sub>Mossback Tortoise</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/monsters-16-0b994ff0e0.webp" height="96" alt="Blade Mantis"><br><sub>Blade Mantis</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/monsters-17-5972d6f0c1.webp" height="96" alt="Woolly Mammoth"><br><sub>Woolly Mammoth</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/monsters-18-36020e3edc.webp" height="96" alt="Magma Beetle"><br><sub>Magma Beetle</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/monsters-19-4eb5769165.webp" height="96" alt="Ash Drake"><br><sub>Ash Drake</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/monsters-20-690c35d2ac.webp" height="96" alt="Ash Raptor"><br><sub>Ash Raptor</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/monsters-21-45ab104c43.webp" height="96" alt="Grave Spider"><br><sub>Grave Spider</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/monsters-22-4967de615c.webp" height="96" alt="Tomb Centipede"><br><sub>Tomb Centipede</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/monsters-23-c5865584d6.webp" height="96" alt="Plague Rat"><br><sub>Plague Rat</sub></td>
  </tr>
</table>

### NPCs

<table>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/npcs-0-1e25dbce73.webp" height="96" alt="Guard"><br><sub>Guard</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/npcs-1-d066434158.webp" height="96" alt="Merchant"><br><sub>Merchant</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/npcs-2-cb5c42960a.webp" height="96" alt="Healer"><br><sub>Healer</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/npcs-3-6b7b54efb6.webp" height="96" alt="Ash Warden"><br><sub>Ash Warden</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/npcs-4-190098d47e.webp" height="96" alt="Storyteller"><br><sub>Storyteller</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/npcs-5-d68f02e480.webp" height="96" alt="Trainer"><br><sub>Trainer</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/npcs-6-76441d0c5e.webp" height="96" alt="Herald of Concordia"><br><sub>Herald of Concordia</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/npcs-7-65f0130c74.webp" height="96" alt="Herald of Fortuna"><br><sub>Herald of Fortuna</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/npcs-8-bf21a86deb.webp" height="96" alt="Herald of Victoria"><br><sub>Herald of Victoria</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/npcs-9-92c2d64f33.webp" height="96" alt="Gate Guard"><br><sub>Gate Guard</sub></td>
  </tr>
</table>

### Lands

<table>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/land-0-c468a2f7e3.webp" width="144" alt="Meadows"><br><sub>Meadows</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/land-1-cb5aaef011.webp" width="144" alt="Ashlands"><br><sub>Ashlands</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/land-2-c0b8b77dcd.webp" width="144" alt="Crypt"><br><sub>Crypt</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/land-3-d71b3b6115.webp" width="144" alt="Campus Martius"><br><sub>Campus Martius</sub></td>
  </tr>
</table>

### Character previews

<table>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/characters-0-57a8ab89cb.webp" height="96" alt="Slight, Short"><br><sub>Slight, Short</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/characters-1-618ab84132.webp" height="96" alt="Slight, Long"><br><sub>Slight, Long</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/characters-2-fbb8d2a5f3.webp" height="96" alt="Slight, Tied back"><br><sub>Slight, Tied back</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/characters-3-725f3018cd.webp" height="96" alt="Slight, Short, with a beard"><br><sub>Slight, Short, with a beard</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/characters-4-8a2aecc9ca.webp" height="96" alt="Slight, Bald, with a beard"><br><sub>Slight, Bald, with a beard</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/characters-5-078600730c.webp" height="96" alt="Slight, Bald"><br><sub>Slight, Bald</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/characters-6-1c8d42c804.webp" height="96" alt="Broad, Short"><br><sub>Broad, Short</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/characters-7-a7e80ed966.webp" height="96" alt="Broad, Long"><br><sub>Broad, Long</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/characters-8-9e190197c4.webp" height="96" alt="Broad, Tied back"><br><sub>Broad, Tied back</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/characters-9-942817e7e0.webp" height="96" alt="Broad, Short, with a beard"><br><sub>Broad, Short, with a beard</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/characters-10-2b7cf5860a.webp" height="96" alt="Broad, Bald, with a beard"><br><sub>Broad, Bald, with a beard</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/characters-11-b19d362749.webp" height="96" alt="Broad, Bald"><br><sub>Broad, Bald</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/characters-12-78f50bc5cb.webp" height="96" alt="Strong, Short"><br><sub>Strong, Short</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/characters-13-f7f3fea647.webp" height="96" alt="Strong, Long"><br><sub>Strong, Long</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/characters-14-6f3e8dc5dd.webp" height="96" alt="Strong, Tied back"><br><sub>Strong, Tied back</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/characters-15-21b24d550c.webp" height="96" alt="Strong, Short, with a beard"><br><sub>Strong, Short, with a beard</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/characters-16-9cf4ffb671.webp" height="96" alt="Strong, Bald, with a beard"><br><sub>Strong, Bald, with a beard</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/characters-17-84c20a5874.webp" height="96" alt="Strong, Bald"><br><sub>Strong, Bald</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/characters-18-67a969806e.webp" height="96" alt="Heavy, Short"><br><sub>Heavy, Short</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/characters-19-ae546c2845.webp" height="96" alt="Heavy, Long"><br><sub>Heavy, Long</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/characters-20-f09cb1be17.webp" height="96" alt="Heavy, Tied back"><br><sub>Heavy, Tied back</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/characters-21-259b392f1f.webp" height="96" alt="Heavy, Short, with a beard"><br><sub>Heavy, Short, with a beard</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/characters-22-268110b62d.webp" height="96" alt="Heavy, Bald, with a beard"><br><sub>Heavy, Bald, with a beard</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nanoMMO/nanommo-site/c46b1bd84210dd9d93939b4788589f648fd4b0e6/catalogue/characters-23-a9a548f8b1.webp" height="96" alt="Heavy, Bald"><br><sub>Heavy, Bald</sub></td>
  </tr>
</table>

## Contributing

Pull requests are welcome, whether they fix a bug, add a test or bring a feature you'd like the game
to have. [CONTRIBUTING.md](CONTRIBUTING.md) lists where to find a small task, shows how to add a
monster with the game open and without a compiler, and says what happens to a pull request once you
open it.

### Contributors

- [ak5352](https://github.com/ak5352), [pull requests](https://github.com/nanoMMO/nanoMMO/pulls?q=is%3Apr+author%3Aak5352)
- [anshii360](https://github.com/anshii360), [pull requests](https://github.com/nanoMMO/nanoMMO/pulls?q=is%3Apr+author%3Aanshii360)
- [bugzee567](https://github.com/bugzee567), [pull requests](https://github.com/nanoMMO/nanoMMO/pulls?q=is%3Apr+author%3Abugzee567)
- [henilShah110](https://github.com/henilShah110), [pull requests](https://github.com/nanoMMO/nanoMMO/pulls?q=is%3Apr+author%3AhenilShah110)
- [nenuadrian](https://github.com/nenuadrian), [pull requests](https://github.com/nanoMMO/nanoMMO/pulls?q=is%3Apr+author%3Anenuadrian)
- [praya-sh](https://github.com/praya-sh), [pull requests](https://github.com/nanoMMO/nanoMMO/pulls?q=is%3Apr+author%3Apraya-sh)
- [Thakonkert](https://github.com/Thakonkert), [pull requests](https://github.com/nanoMMO/nanoMMO/pulls?q=is%3Apr+author%3AThakonkert)
- [umarcodes](https://github.com/umarcodes), [pull requests](https://github.com/nanoMMO/nanoMMO/pulls?q=is%3Apr+author%3Aumarcodes)
- [zzylos](https://github.com/zzylos), [pull requests](https://github.com/nanoMMO/nanoMMO/pulls?q=is%3Apr+author%3Azzylos)

## Licence

The code is under the [MIT licence](LICENSE), and the fonts are under the SIL Open Font License,
which sits beside them in `client/assets/fonts` and `docs/theme/fonts`. The
[music](client/assets/music/README.md) and the [sounds of the
skills](client/assets/sounds/README.md#the-skills) were made for the game. The weather's sound effects
are Pixabay's, whose licence keeps them out of git, and
[client/assets/sounds](client/assets/sounds/README.md) says where to download them.
