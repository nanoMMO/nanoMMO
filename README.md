# nanoMMO - An MMO Built from Scratch in C++

nanoMMO is an open-source MMORPG that I'm building from scratch in C++, alongside a video series
about what it takes to make one, from the client that draws the world to the servers that keep it
running. You can play it, read how each part works, or build and run your own world.

<p align="center">
  <a href="docs/getting-started.md#download-it">Play</a> ·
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

## Contents

- [Get started](#get-started)
- [Explore the engineering](#explore-the-engineering)
- [Catalog preview](#catalog-preview), with [items](#items), [monsters](#monsters), [NPCs](#npcs),
  [skills](#skills), [lands](#lands) and [character previews](#character-previews)
- [Contributing](#contributing)
- [Licence](#licence)

<div align="center">

![A party runs through the Meadows, the town comes into view, Morgan faces the Brood Mother and Whirlwind scatters a circle of skeletons](docs/screens/game.gif)

</div>

<table>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/palisade.webp"><img src="docs/screens/palisade.webp" alt="The Meadows town, with four campfires inside the palisade and the lake just beyond it"></a><br><sub>The Meadows town, with four campfires inside the palisade and the lake just beyond it</sub></td>
    <td width="50%" align="center"><a href="docs/screens/meadows.webp"><img src="docs/screens/meadows.webp" alt="Arthur by the faction heralds and the gate to the Ashlands"></a><br><sub>Arthur by the faction heralds and the gate to the Ashlands</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/brood-mother.webp"><img src="docs/screens/brood-mother.webp" alt="The Brood Mother and her spiders in the Meadows"></a><br><sub>The Brood Mother and her spiders in the Meadows</sub></td>
    <td width="50%" align="center"><a href="docs/screens/world-boss.webp"><img src="docs/screens/world-boss.webp" alt="The Bone Colossus winds up for a sweeping attack"></a><br><sub>The Bone Colossus winds up for a sweeping attack</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/whirlwind.webp"><img src="docs/screens/whirlwind.webp" alt="Whirlwind catches a circle of skeletons in the Meadows"></a><br><sub>Whirlwind catches a circle of skeletons in the Meadows</sub></td>
    <td width="50%" align="center"><a href="docs/screens/campus-martius.webp"><img src="docs/screens/campus-martius.webp" alt="Fortuna takes a tower from Concordia in Campus Martius"></a><br><sub>Fortuna takes a tower from Concordia in Campus Martius</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/new-character.webp"><img src="docs/screens/new-character.webp" alt="Choosing a build, skin tone, hairstyle and shirt colour for Elaine"></a><br><sub>Choosing a build, skin tone, hairstyle and shirt colour for Elaine</sub></td>
    <td width="50%" align="center"><a href="docs/screens/character.webp"><img src="docs/screens/character.webp" alt="Arthur on the character selection screen"></a><br><sub>Arthur on the character selection screen</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/character-window.webp"><img src="docs/screens/character-window.webp" alt="Arthur’s gear, health and experience"></a><br><sub>Arthur’s gear, health and experience</sub></td>
    <td width="50%" align="center"><a href="docs/screens/bag.webp"><img src="docs/screens/bag.webp" alt="A Health Potion and the contents of Arthur’s bag"></a><br><sub>A Health Potion and the contents of Arthur’s bag</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/crafting.webp"><img src="docs/screens/crafting.webp" alt="The recipe for a Bone Buckler"></a><br><sub>The recipe for a Bone Buckler</sub></td>
    <td width="50%" align="center"><a href="docs/screens/quests.webp"><img src="docs/screens/quests.webp" alt="Tracking Ash and Bone in the quest log"></a><br><sub>Tracking Ash and Bone in the quest log</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/herald.webp"><img src="docs/screens/herald.webp" alt="The Herald of Concordia offers passage to Campus Martius"></a><br><sub>The Herald of Concordia offers passage to Campus Martius</sub></td>
    <td width="50%" align="center"><a href="docs/screens/help.webp"><img src="docs/screens/help.webp" alt="The game master’s chat commands in /help"></a><br><sub>The game master’s chat commands in /help</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/rain-at-sunset.webp"><img src="docs/screens/rain-at-sunset.webp" alt="Rain at sunset on the Meadows coast"></a><br><sub>Rain at sunset on the Meadows coast</sub></td>
    <td width="50%" align="center"><a href="docs/screens/lightning.webp"><img src="docs/screens/lightning.webp" alt="Lightning over the sea at dusk"></a><br><sub>Lightning over the sea at dusk</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/fireflies.webp"><img src="docs/screens/fireflies.webp" alt="Fireflies inside the town walls after dusk"></a><br><sub>Fireflies inside the town walls after dusk</sub></td>
    <td width="50%" align="center"><a href="docs/screens/wisps.webp"><img src="docs/screens/wisps.webp" alt="Wisps over the glowing water of the Crypt"></a><br><sub>Wisps over the glowing water of the Crypt</sub></td>
  </tr>
  <tr>
    <td width="50%" align="center"><a href="docs/screens/fire-rain.webp"><img src="docs/screens/fire-rain.webp" alt="Fire rains down on the lava of the Ashlands"></a><br><sub>Fire rains down on the lava of the Ashlands</sub></td>
    <td width="50%" align="center"><a href="docs/screens/ash.webp"><img src="docs/screens/ash.webp" alt="Ash falls over the lava at night"></a><br><sub>Ash falls over the lava at night</sub></td>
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

## Explore the engineering

The game and the systems around it are open to read, from the messages a client sends to the
reasons behind each design choice.

- [Networking](docs/networking.md) explains how clients and servers exchange game messages.
- [Saving players](docs/saving.md) follows player data through Redis and MySQL.
- [Code style and checks](docs/checks.md) covers tests, static analysis, sanitizers and fuzzing.
- [Architecture decisions](docs/decisions/README.md) record the choices behind the game and their trade-offs.
- [Postmortems](docs/postmortems/README.md) document failures and what was learned from them.

## Catalog preview

[Explore the full catalogue](https://nanommo.nenuadrian.com/about/#in-the-game) to see each skill in motion and inspect the maps up close.

### Items

<table>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/item-1-989d5a0a8f.webp" width="48" alt="Sword"><br><sub>Sword</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/item-2-62710df2cb.webp" width="48" alt="Health Potion"><br><sub>Health Potion</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/item-3-88aeac24ef.webp" width="48" alt="Bone"><br><sub>Bone</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/item-4-df24ca3e9b.webp" width="48" alt="Leather Cap"><br><sub>Leather Cap</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/item-5-ebcd65b4f2.webp" width="48" alt="Leather Tunic"><br><sub>Leather Tunic</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/item-6-11ea7a32b0.webp" width="48" alt="Ash Blade"><br><sub>Ash Blade</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/item-7-cd96675a11.webp" width="48" alt="Ash Buckler"><br><sub>Ash Buckler</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/item-8-50f2eba172.webp" width="48" alt="Linen Shirt"><br><sub>Linen Shirt</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/item-9-b3cbf67c83.webp" width="48" alt="Cloth Trousers"><br><sub>Cloth Trousers</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/item-10-62ad049aad.webp" width="48" alt="Plain Shoes"><br><sub>Plain Shoes</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/item-11-cc1c75d903.webp" width="48" alt="Leather Boots"><br><sub>Leather Boots</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/item-12-273a2f1850.webp" width="48" alt="Bone Buckler"><br><sub>Bone Buckler</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/item-13-faea67be92.webp" width="48" alt="Bone Sword"><br><sub>Bone Sword</sub></td>
  </tr>
</table>

### Monsters

<table>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/monsters-0-168d16319f.webp" height="96" alt="Skeleton"><br><sub>Skeleton</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/monsters-1-656f571a66.webp" height="96" alt="Ash Skeleton"><br><sub>Ash Skeleton</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/monsters-2-201ac92648.webp" height="96" alt="Crypt Skeleton"><br><sub>Crypt Skeleton</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/monsters-3-22ebd95be3.webp" height="96" alt="Bone Colossus"><br><sub>Bone Colossus</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/monsters-4-42543318f1.webp" height="96" alt="Warden of Mars"><br><sub>Warden of Mars</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/monsters-5-8df4fa4768.webp" height="96" alt="Guardian"><br><sub>Guardian</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/monsters-6-97b73c5dbd.webp" height="96" alt="Tower"><br><sub>Tower</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/monsters-7-fdf312fac3.webp" height="96" alt="Spider"><br><sub>Spider</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/monsters-8-d6171b7e32.webp" height="96" alt="Brood Mother"><br><sub>Brood Mother</sub></td>
  </tr>
</table>

### NPCs

<table>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/npcs-0-de9d27fd2d.webp" height="96" alt="Guard"><br><sub>Guard</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/npcs-1-8d820faa6f.webp" height="96" alt="Merchant"><br><sub>Merchant</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/npcs-2-08ff3b27f6.webp" height="96" alt="Healer"><br><sub>Healer</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/npcs-3-b6798da081.webp" height="96" alt="Ash Warden"><br><sub>Ash Warden</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/npcs-4-10a054d44c.webp" height="96" alt="Storyteller"><br><sub>Storyteller</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/npcs-5-23fee995c3.webp" height="96" alt="Trainer"><br><sub>Trainer</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/npcs-6-e6d4b812c8.webp" height="96" alt="Herald of Concordia"><br><sub>Herald of Concordia</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/npcs-7-318b6fb237.webp" height="96" alt="Herald of Fortuna"><br><sub>Herald of Fortuna</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/npcs-8-fe627cfc27.webp" height="96" alt="Herald of Victoria"><br><sub>Herald of Victoria</sub></td>
  </tr>
</table>

### Skills

<table>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/skill-1-still-46ae29137c.webp" width="128" alt="Thrust"><br><sub>Thrust</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/skill-2-still-67ed5e6ed0.webp" width="128" alt="Kick"><br><sub>Kick</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/skill-3-still-3e95312378.webp" width="128" alt="Second Wind"><br><sub>Second Wind</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/skill-4-still-ade4586ab3.webp" width="128" alt="Whirlwind"><br><sub>Whirlwind</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/skill-5-still-d1b6566cee.webp" width="128" alt="Strike"><br><sub>Strike</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/skill-6-still-2a976a52cd.webp" width="128" alt="Earthsplitter"><br><sub>Earthsplitter</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/skill-7-still-470a051d78.webp" width="128" alt="Frost Nova"><br><sub>Frost Nova</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/skill-8-still-0673c7bc62.webp" width="128" alt="Searing Arc"><br><sub>Searing Arc</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/skill-9-still-774d4db885.webp" width="128" alt="Stormcaller"><br><sub>Stormcaller</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/skill-10-still-7b9ec6f297.webp" width="128" alt="Phantom Rush"><br><sub>Phantom Rush</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/skill-11-still-b303c8182e.webp" width="128" alt="Tempest Flurry"><br><sub>Tempest Flurry</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/skill-12-still-5f54766d8d.webp" width="128" alt="Skyrend"><br><sub>Skyrend</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/skill-13-still-503274799c.webp" width="128" alt="Cyclone"><br><sub>Cyclone</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/skill-14-still-0d66f9e72c.webp" width="128" alt="Severing Moon"><br><sub>Severing Moon</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/skill-15-still-402fc390c3.webp" width="128" alt="Return Cut"><br><sub>Return Cut</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/skill-16-still-28b6f4ed9f.webp" width="128" alt="Overhead Cut"><br><sub>Overhead Cut</sub></td>
  </tr>
</table>

### Lands

<table>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/land-0-f148cc516a.webp" width="144" alt="Meadows"><br><sub>Meadows</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/land-1-b1f035f58d.webp" width="144" alt="Ashlands"><br><sub>Ashlands</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/land-2-ca191516b2.webp" width="144" alt="Crypt"><br><sub>Crypt</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/land-3-c9f14df37a.webp" width="144" alt="Campus Martius"><br><sub>Campus Martius</sub></td>
  </tr>
</table>

### Character previews

<table>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/characters-0-21e4481b47.webp" height="96" alt="Slight, Short"><br><sub>Slight, Short</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/characters-1-93e09a7fd6.webp" height="96" alt="Slight, Long"><br><sub>Slight, Long</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/characters-2-03166e3cc4.webp" height="96" alt="Slight, Tied back"><br><sub>Slight, Tied back</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/characters-3-3910760c14.webp" height="96" alt="Slight, Short, with a beard"><br><sub>Slight, Short, with a beard</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/characters-4-48ff4cb5d0.webp" height="96" alt="Slight, Bald, with a beard"><br><sub>Slight, Bald, with a beard</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/characters-5-04825de9c6.webp" height="96" alt="Slight, Bald"><br><sub>Slight, Bald</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/characters-6-e34e8224cc.webp" height="96" alt="Broad, Short"><br><sub>Broad, Short</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/characters-7-4d910781bc.webp" height="96" alt="Broad, Long"><br><sub>Broad, Long</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/characters-8-f55d659901.webp" height="96" alt="Broad, Tied back"><br><sub>Broad, Tied back</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/characters-9-508a08d9b1.webp" height="96" alt="Broad, Short, with a beard"><br><sub>Broad, Short, with a beard</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/characters-10-633e74e21d.webp" height="96" alt="Broad, Bald, with a beard"><br><sub>Broad, Bald, with a beard</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/characters-11-769006b88c.webp" height="96" alt="Broad, Bald"><br><sub>Broad, Bald</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/characters-12-281698b4f8.webp" height="96" alt="Strong, Short"><br><sub>Strong, Short</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/characters-13-e3f06803d7.webp" height="96" alt="Strong, Long"><br><sub>Strong, Long</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/characters-14-268c3433d0.webp" height="96" alt="Strong, Tied back"><br><sub>Strong, Tied back</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/characters-15-1f63a29b77.webp" height="96" alt="Strong, Short, with a beard"><br><sub>Strong, Short, with a beard</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/characters-16-27155c812f.webp" height="96" alt="Strong, Bald, with a beard"><br><sub>Strong, Bald, with a beard</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/characters-17-c5c1cc7602.webp" height="96" alt="Strong, Bald"><br><sub>Strong, Bald</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/characters-18-6311916988.webp" height="96" alt="Heavy, Short"><br><sub>Heavy, Short</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/characters-19-f5dacec497.webp" height="96" alt="Heavy, Long"><br><sub>Heavy, Long</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/characters-20-634b1a3920.webp" height="96" alt="Heavy, Tied back"><br><sub>Heavy, Tied back</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/characters-21-412109833c.webp" height="96" alt="Heavy, Short, with a beard"><br><sub>Heavy, Short, with a beard</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/characters-22-5a154de4ff.webp" height="96" alt="Heavy, Bald, with a beard"><br><sub>Heavy, Bald, with a beard</sub></td>
    <td align="center"><img src="https://raw.githubusercontent.com/nenuadrian/nanommo-site/40e29dbc0d27499d846dc0ac59ca97f49a1245eb/catalogue/characters-23-c1138041b1.webp" height="96" alt="Heavy, Bald"><br><sub>Heavy, Bald</sub></td>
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
