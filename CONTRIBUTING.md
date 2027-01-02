# Contributing to nanoMMO

Thanks for having a look! I (Adrian) build nanoMMO in the open, and I would like it to become a game
that other people build with me. You don't have to know MMOs, or C++, to begin, since the monsters,
quests, items and recipes are text files in `data/` that you can change while the game runs.

## Find something to do

- The issues labeled
  [good first issue](https://github.com/nanoMMO/nanoMMO/issues?q=is%3Aissue+is%3Aopen+label%3A%22good+first+issue%22)
  are small, name the files to change and say when the work is done. I keep them for contributors.
- Those labeled
  [help wanted](https://github.com/nanoMMO/nanoMMO/issues?q=is%3Aissue+is%3Aopen+label%3A%22help+wanted%22)
  are larger, and suit you if you have built the game before.
- A comment on the issue that you're taking it keeps two people from writing the same change.
- For an idea that isn't in the list, open an issue first, where we can talk it through before you
  write the code. A fix for a bug or a typo can go straight to a pull request.
- For a question, or company while you build, join us on [Discord](https://discord.gg/VN4FYCXth5)
  or [Reddit](https://www.reddit.com/r/nanoMMO/).

More labels say what a task takes.

| Label | What to expect |
|---|---|
| [no compiler needed](https://github.com/nanoMMO/nanoMMO/issues?q=is%3Aissue+is%3Aopen+label%3A%22no+compiler+needed%22) | Content, text, a script or the website, without building the game |
| [intermediate](https://github.com/nanoMMO/nanoMMO/issues?q=is%3Aissue+is%3Aopen+label%3A%22intermediate%22) | Several files in one or two parts of the game |
| [advanced](https://github.com/nanoMMO/nanoMMO/issues?q=is%3Aissue+is%3Aopen+label%3A%22advanced%22) | A design to agree on first, or a task that goes deep into one part |
| [full stack](https://github.com/nanoMMO/nanoMMO/issues?q=is%3Aissue+is%3Aopen+label%3A%22full+stack%22) | A feature that goes from the content and the server to the database and the client |
| [accessibility](https://github.com/nanoMMO/nanoMMO/issues?q=is%3Aissue+is%3Aopen+label%3A%22accessibility%22) | Makes the game easier to play for people with a disability |

## Add a monster with the game open

A change to the content takes the download and a text editor, without a compiler.

1. Unpack the client for your system from the
   [latest release](https://github.com/nanoMMO/nanoMMO/releases/latest).
2. Get the content at the version you downloaded, since a client can refuse the files of a newer one.
   Here that is 0.118.63.

   ```bash
   git clone https://github.com/nanoMMO/nanoMMO.git
   cd nanoMMO
   git switch --detach v0.118.63
   ```

3. Start the client from the clone with `--watch data`, which plays offline on those files.

   | System | Command, with the folder you unpacked in place of `<client>` |
   |---|---|
   | Linux | `<client>/nanommo_client --watch data` |
   | macOS | `<client>/nanoMMO.app/Contents/MacOS/nanommo_client --watch data` |
   | Windows | `<client>\nanommo_client.exe --watch data` |

4. Add this to the end of `data/monsters.txtpb` and save. An id is the next free one in the file, 28
   in this version.

   ```protobuf
   kinds {
     id: 28
     name: "Old Boar"
     level: 4
     max_health: 160
     experience: 140
     fight {
       damage: 12
       swing_ms: 1300
       hit_ms: 520
       reach: 1.6
       sight: 5
       leash: 8
       wander: 4
       walk_speed: 1
       run_speed: 3.8
     }
     look {
       body: "boar"
       height: 1.3
       swing: 29
     }
     loot { item: 15 chance: 0.3 }
     gold { min: 4 max: 12 }
   }

   spawns { kind: 28 land: "Meadows" x: 52 z: 26 }
   ```

The client reads the folder again as you save, and the Old Boar stands outside the town wall, on the
side of the gates to the other lands. When a file has a mistake, the events window shows the error
with the file, and the game goes on with the content it had. [Monsters](docs/monsters.md) explains
the fields, and [Content](docs/content.md) lists the other files with the page of each.

To send the change, copy your entries out of the file and add them again on a branch from the newest
code, where the file has probably moved on since the release.

```bash
git restore data
git switch -c old-boar origin/main
```

If another monster has taken your id there, move yours to the next free one. The new name then goes
into the translations, which takes Python 3.

```bash
scripts/po.py extract
scripts/po.py update
git commit -am "Add the Old Boar"
```

## Change the code

`scripts/doctor.sh` lists what your machine is missing, and
[Getting started](docs/getting-started.md#build-from-source) goes from a clone to your servers.
With Docker alone, these two build the game, run the tests and check the style as CI does.

```bash
docker build --target test .
docker build --target lint .
```

| Folder | What is in it | Where to read about it |
|---|---|---|
| `data/` | The monsters, items, quests, skills and lands | [Content](docs/content.md) |
| `client/` | The game that a player runs, with the shaders and windows | [Client](docs/client.md) |
| `server/` | The login server, the worlds and the saving of players | [Networking](docs/networking.md), [Saving players](docs/saving.md) |
| `common/` | What the client and the servers share, such as the protocol and the terrain | [Networking](docs/networking.md) |
| `web/` | The website with the rankings, in Laravel | [Website](docs/website.md) |
| `monitoring/` | The dashboards and alerts | [Monitoring](docs/monitoring.md) |

The style is in [Code style and checks](docs/checks.md), and the reasons behind the larger choices are
in the [decision records](docs/decisions/README.md). The [design guide](docs/design.md) has the direction of the
look and the sound, the palettes, and what to check for a new land, monster, item, skill or window.

## Open the pull request

- Push your branch to your fork and open the pull request against `main`, with one change per pull
  request.
- A change that players can see needs a screenshot from the running game in the pull request, and I
  wait for one before I merge. This covers windows and the HUD, figures, items, buildings, lands,
  effects and shaders, also when the change is a few numbers in `data/`. Add a picture of before if you
  change what was there, and a short video for something that moves. You can drag the files into the
  text of the pull request on GitHub.
- You don't need to ask for a review, since GitHub requests mine when you open the pull request.
- GitHub waits for my approval before it runs CI on a pull request from outside, which means that the
  checks can sit still for a while. They then build the game and run the tests, clang-tidy, the
  sanitizers and the fuzzers.
- If a check fails in code that you didn't touch, say so in the pull request, since that one is mine
  to fix.
- Characters, buildings, weapons and their animations come from numbers and C++ in this repository
  ([Drawn from code](docs/graphics.md#drawn-from-code)), in place of downloaded models and textures.
  Please build new ones the same way.
- The code is under the [MIT license](LICENSE), and your contribution goes out under it too.

## Ask a question

Questions are welcome in the [discussions](https://github.com/nanoMMO/nanoMMO/discussions), or on the
issue that you're working on, including the ones that feel too small to ask.
