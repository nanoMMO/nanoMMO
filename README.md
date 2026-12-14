# nanoMMO - An MMO Built from Scratch in C++

<p align="center">
  <a href="https://nanommo.nenuadrian.com">Website</a> ·
  <a href="https://nenuadrian.github.io/nanoMMO/">Documentation</a> ·
  <a href="docs/web.md#offline">Play in Browser (limited, no server)</a>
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

nanoMMO is an open-source MMO built from scratch in C++, with a focus on both gameplay and the
engineering behind it. The project includes a C++ server and client, alongside the systems and
tools needed to build, test, deploy and operate them. It explores ambitious ideas such as
player-created skills, sharing the implementation, trade-offs and challenges along the way.

<div align="center">

![Playing nanoMMO, from the login screen and a character to the meadow by the heralds and into Campus Martius](docs/screens/game.gif)

</div>

<table>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/new-character.webp"><img src="docs/screens/new-character.webp" alt="Making a character, with a build, a skin, hair and its colour to choose"></a><br><sub>Making a character, with a build, a skin, hair and its colour to choose</sub></td>
    <td width="50%" align="center"><a href="docs/screens/character.webp"><img src="docs/screens/character.webp" alt="The character screen, with arthur at level 6 in the Meadows"></a><br><sub>The character screen, with arthur at level 6 in the Meadows</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/meadows.webp"><img src="docs/screens/meadows.webp" alt="arthur by the heralds and the spires in the Meadows, with skeletons on the grass"></a><br><sub>arthur by the heralds and the spires in the Meadows, with skeletons on the grass</sub></td>
    <td width="50%" align="center"><a href="docs/screens/herald.webp"><img src="docs/screens/herald.webp" alt="The Herald of Concordia, with Campus Martius open for 29 more minutes"></a><br><sub>The Herald of Concordia, with Campus Martius open for 29 more minutes</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/campus-martius.webp"><img src="docs/screens/campus-martius.webp" alt="Campus Martius, as Fortuna takes a tower of Concordia"></a><br><sub>Campus Martius, as Fortuna takes a tower of Concordia</sub></td>
    <td width="50%" align="center"><a href="docs/screens/world-boss.webp"><img src="docs/screens/world-boss.webp" alt="The Bone Colossus, a world boss with 6000 health and three phases"></a><br><sub>The Bone Colossus, a world boss with 6000 health and three phases</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/character-window.webp"><img src="docs/screens/character-window.webp" alt="The character window, with arthur's gear and Concordia under the bars"></a><br><sub>The character window, with arthur's gear and Concordia under the bars</sub></td>
    <td width="50%" align="center"><a href="docs/screens/bag.webp"><img src="docs/screens/bag.webp" alt="The bag, with its items drawn as pictures of them and a Health Potion's tooltip"></a><br><sub>The bag, with its items drawn as pictures of them and a Health Potion's tooltip</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/quests.webp"><img src="docs/screens/quests.webp" alt="The quest log, with Ash and Bone under way at 3 of 5 Ash Skeletons"></a><br><sub>The quest log, with Ash and Bone under way at 3 of 5 Ash Skeletons</sub></td>
    <td width="50%" align="center"><a href="docs/screens/crafting.webp"><img src="docs/screens/crafting.webp" alt="The crafting window, with its recipes in a list and a Bone Buckler picked"></a><br><sub>The crafting window, with its recipes in a list and a Bone Buckler picked</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/rain-at-sunset.webp"><img src="docs/screens/rain-at-sunset.webp" alt="Rain at sunset over the sea"></a><br><sub>Rain at sunset over the sea</sub></td>
    <td width="50%" align="center"><a href="docs/screens/lightning.webp"><img src="docs/screens/lightning.webp" alt="Lightning over the sea in a storm at dusk"></a><br><sub>Lightning over the sea in a storm at dusk</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/fireflies.webp"><img src="docs/screens/fireflies.webp" alt="Fireflies in the Meadows after dusk"></a><br><sub>Fireflies in the Meadows after dusk</sub></td>
    <td width="50%" align="center"><a href="docs/screens/wisps.webp"><img src="docs/screens/wisps.webp" alt="Wisps over the glowing water of the Crypt at night"></a><br><sub>Wisps over the glowing water of the Crypt at night</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/fire-rain.webp"><img src="docs/screens/fire-rain.webp" alt="Fire raining into the lava in the Ashlands"></a><br><sub>Fire raining into the lava in the Ashlands</sub></td>
    <td width="50%" align="center"><a href="docs/screens/ash.webp"><img src="docs/screens/ash.webp" alt="Ash falling at night in the Ashlands, with sparks rising off the lava"></a><br><sub>Ash falling at night in the Ashlands, with sparks rising off the lava</sub></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><a href="docs/screens/help.webp"><img width="50%" src="docs/screens/help.webp" alt="/help in the chat, with a game master's commands"></a><br><sub>/help in the chat, with a game master's commands</sub></td>
  </tr>
</table>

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
# The docs in site/, with the API's under site/api.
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

## Similar projects

Other open-source MMOs, and what nanoMMO brings beside each. Procedural means its land and models
come from code.

| Project | Built with | nanoMMO USP |
|---|---|---|
| [World of ClaudeCraft](https://github.com/levy-street/world-of-claudecraft) | TypeScript, Three.js, Postgres | C++, educational, production-minded, procedural |
| [OpenMMO](https://github.com/Julian-adv/OpenMMO) | Rust, agents over MCP | C++, educational, production-minded, procedural |
| [Hyperia](https://github.com/PlayHyperia/hyperforge) | Hyperfy, ElizaOS agents | C++, educational, production-minded, procedural |
| [Ryzom](https://github.com/ryzom/ryzomcore) | C++, AGPL-3.0 | Educational, procedural, MIT |
| [Veloren](https://gitlab.com/veloren/veloren) | Rust, GPL-3.0 | C++, educational, models in code |
| [Stendhal](https://github.com/arianne/stendhal) | Java, GPL | C++, educational, 3D, procedural |
| [The Mana World](https://www.themanaworld.org) | C++, GPL | Educational, 3D, procedural |
| [Crossfire](https://sourceforge.net/p/crossfire/) | C, GPL | C++, educational, 3D, production-minded |

## Catalog preview

The full [catalog](https://github.com/nenuadrian/nanommo-site/tree/main/catalogue), arranged in compact grids.

### Items

<table>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/item-1-989d5a0a8f.webp" width="48" alt="Sword"><br><sub>Sword</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/item-2-62710df2cb.webp" width="48" alt="Health Potion"><br><sub>Health Potion</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/item-3-88aeac24ef.webp" width="48" alt="Bone"><br><sub>Bone</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/item-4-6dd8bebe16.webp" width="48" alt="Leather Cap"><br><sub>Leather Cap</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/item-5-10f8e4b2ad.webp" width="48" alt="Leather Tunic"><br><sub>Leather Tunic</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/item-6-11ea7a32b0.webp" width="48" alt="Ash Blade"><br><sub>Ash Blade</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/item-7-d56f3b8a45.webp" width="48" alt="Ash Buckler"><br><sub>Ash Buckler</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/item-8-8321350a98.webp" width="48" alt="Linen Shirt"><br><sub>Linen Shirt</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/item-9-b3cbf67c83.webp" width="48" alt="Cloth Trousers"><br><sub>Cloth Trousers</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/item-10-62ad049aad.webp" width="48" alt="Plain Shoes"><br><sub>Plain Shoes</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/item-11-cc1c75d903.webp" width="48" alt="Leather Boots"><br><sub>Leather Boots</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/item-12-21eb061ad6.webp" width="48" alt="Bone Buckler"><br><sub>Bone Buckler</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/item-13-faea67be92.webp" width="48" alt="Bone Sword"><br><sub>Bone Sword</sub></td>
  </tr>
</table>

### Monsters

<table>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/monsters-0-1a5af186f7.webp" height="96" alt="Skeleton"><br><sub>Skeleton</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/monsters-1-6ed2e68874.webp" height="96" alt="Ash Skeleton"><br><sub>Ash Skeleton</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/monsters-2-a39939a429.webp" height="96" alt="Crypt Skeleton"><br><sub>Crypt Skeleton</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/monsters-3-1e7694bbd6.webp" height="96" alt="Bone Colossus"><br><sub>Bone Colossus</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/monsters-4-a688372ecd.webp" height="96" alt="Warden of Mars"><br><sub>Warden of Mars</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/monsters-5-81d4c01b2a.webp" height="96" alt="Guardian"><br><sub>Guardian</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/monsters-6-97b73c5dbd.webp" height="96" alt="Tower"><br><sub>Tower</sub></td>
  </tr>
</table>

### NPCs

<table>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/npcs-0-64a5186886.webp" height="96" alt="Guard"><br><sub>Guard</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/npcs-1-11ca61fc25.webp" height="96" alt="Merchant"><br><sub>Merchant</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/npcs-2-0519a3e3b6.webp" height="96" alt="Healer"><br><sub>Healer</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/npcs-3-4b814ff16b.webp" height="96" alt="Ash Warden"><br><sub>Ash Warden</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/npcs-4-92cabeb950.webp" height="96" alt="Storyteller"><br><sub>Storyteller</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/npcs-5-12d9b30596.webp" height="96" alt="Trainer"><br><sub>Trainer</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/npcs-6-3e5a4c3856.webp" height="96" alt="Herald of Concordia"><br><sub>Herald of Concordia</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/npcs-7-35d9283eca.webp" height="96" alt="Herald of Fortuna"><br><sub>Herald of Fortuna</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/npcs-8-d370e30691.webp" height="96" alt="Herald of Victoria"><br><sub>Herald of Victoria</sub></td>
  </tr>
</table>

### Skills

<table>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/skill-1-still-a712d5f077.webp" width="128" alt="Thrust"><br><sub>Thrust</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/skill-2-still-1954b0e635.webp" width="128" alt="Kick"><br><sub>Kick</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/skill-3-still-6a6e44ecd5.webp" width="128" alt="Second Wind"><br><sub>Second Wind</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/skill-4-still-4b21bfe63f.webp" width="128" alt="Whirlwind"><br><sub>Whirlwind</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/skill-5-still-ebecc21161.webp" width="128" alt="Strike"><br><sub>Strike</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/skill-6-still-ee9f6c5da1.webp" width="128" alt="Earthsplitter"><br><sub>Earthsplitter</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/skill-7-still-182ae87d5b.webp" width="128" alt="Frost Nova"><br><sub>Frost Nova</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/skill-8-still-bdb7d58c76.webp" width="128" alt="Searing Arc"><br><sub>Searing Arc</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/skill-9-still-3b4bdafc8a.webp" width="128" alt="Stormcaller"><br><sub>Stormcaller</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/skill-10-still-06da0dd888.webp" width="128" alt="Phantom Rush"><br><sub>Phantom Rush</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/skill-11-still-d8f87491eb.webp" width="128" alt="Tempest Flurry"><br><sub>Tempest Flurry</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/skill-12-still-0bf13340af.webp" width="128" alt="Skyrend"><br><sub>Skyrend</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/skill-13-still-9477ebfb68.webp" width="128" alt="Cyclone"><br><sub>Cyclone</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/skill-14-still-6bb7fa69ad.webp" width="128" alt="Severing Moon"><br><sub>Severing Moon</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/skill-15-still-b4a515268a.webp" width="128" alt="Return Cut"><br><sub>Return Cut</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/skill-16-still-0f06a12a16.webp" width="128" alt="Overhead Cut"><br><sub>Overhead Cut</sub></td>
  </tr>
</table>

### Lands

<table>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/land-0-cac1044350.webp" width="144" alt="Meadows"><br><sub>Meadows</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/land-1-569e7d2c09.webp" width="144" alt="Ashlands"><br><sub>Ashlands</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/land-2-9e233ed9a6.webp" width="144" alt="Crypt"><br><sub>Crypt</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/land-3-959758e50c.webp" width="144" alt="Campus Martius"><br><sub>Campus Martius</sub></td>
  </tr>
</table>

### Character previews

<table>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/characters-0-069a3d4653.webp" height="96" alt="Character preview 1"><br><sub>Character 1</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/characters-1-e180e0a18c.webp" height="96" alt="Character preview 2"><br><sub>Character 2</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/characters-2-87a4d7d756.webp" height="96" alt="Character preview 3"><br><sub>Character 3</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/characters-3-a2c5da3adb.webp" height="96" alt="Character preview 4"><br><sub>Character 4</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/characters-4-3bf6307690.webp" height="96" alt="Character preview 5"><br><sub>Character 5</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/characters-5-bfb72be6b4.webp" height="96" alt="Character preview 6"><br><sub>Character 6</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/characters-6-138c55c19b.webp" height="96" alt="Character preview 7"><br><sub>Character 7</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/characters-7-3d64073b92.webp" height="96" alt="Character preview 8"><br><sub>Character 8</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/characters-8-b6fea06ab8.webp" height="96" alt="Character preview 9"><br><sub>Character 9</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/characters-9-d5e791dca1.webp" height="96" alt="Character preview 10"><br><sub>Character 10</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/characters-10-f1663cc289.webp" height="96" alt="Character preview 11"><br><sub>Character 11</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/main/catalogue/characters-11-c9823502d6.webp" height="96" alt="Character preview 12"><br><sub>Character 12</sub></td>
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
which sits beside them in `assets/fonts`. The music and the weather's
sound effects are Pixabay's, whose licence keeps them out of git, and
[assets/music](assets/music/README.md) and [assets/sounds](assets/sounds/README.md) say where to
download them.
