# Content

The game content is data in `data/`, seventeen files in protobuf text format that the world servers,
the client, the bots and the tools read. Their schemas are in `common/content`, beside the C++ that
reads and checks them, and the first two lines of each file, `# proto-file:` and `# proto-message:`,
name the schema for editors and tools that check text protos and complete their fields.

| File | Schema | Holds | Page |
|---|---|---|---|
| `world.txtpb` | `world.proto` | the lands, their gates and islands, and the biomes they look, sound and feel like, with their fish and catches | [The world file](world.md) |
| `monsters.txtpb` | `monsters.proto` | kinds of monsters, fixed homes, camps, the bodies they are drawn with, and the rigs of multiple creatures, from a cat to a centipede on eighteen legs | [Monsters](monsters.md) |
| `npcs.txtpb` | `npcs.proto` | kinds of NPC, where each NPC stands | [NPCs](npcs.md) |
| `items.txtpb` | `items.proto` | items, the kit (`starting`), `retired` ids | [Items](items.md) |
| `skills.txtpb` | `skills.proto` | skills, `starting`, `attack`, the poses of `fishing`, the arts of a `new_level` and of `quest_done` | [Skills](skills.md) |
| `emotes.txtpb` | `skills.proto` | emotes, their commands, sentences and moves | [Emotes](chat.md#emotes) |
| `quests.txtpb` | `quests.proto` | quests | [Quests](quests.md#the-quests-file) |
| `cinematics.txtpb` | `cinematics.proto` | the scenes that quests start in place of the game, made of the shots of `film.proto` | [Cinematics](cinematics.md) |
| `recipes.txtpb` | `recipes.proto` | recipes | [Crafting](crafting.md#the-recipes-file) |
| `resources.txtpb` | `resources.proto` | crystals and plants that players harvest | [Harvesting](crafting.md#the-resources-file) |
| `factions.txtpb` | `factions.proto` | factions | [Factions and Campus Martius](factions.md#the-factions-file) |
| `campus.txtpb` | `campus.proto` | Campus Martius hours and lobbies, bases, standards, towers, the lobby room and their looks | [Factions and Campus Martius](factions.md#the-campus-file) |
| `corruption.txtpb` | `corruption.proto` | how often a monster comes up corrupted and how strong it is then, and the corrupted patches of ground per land | [Corrupted monsters](monsters.md#corrupted-monsters), [Corrupted ground](gameplay.md#corrupted-ground) |
| `automatons.txtpb` | `automatons.proto` | clockwork figures of the town and a bard in the castle, their pieces, moves and programs | [Automatons](world.md#automatons) |
| `fireworks.txtpb` | `fireworks.proto` | kinds of fireworks, with the shape, the colors and the timing of their stars, and the shows over the lands | [Fireworks](sky.md#fireworks) |
| `figures.txtpb` | `figures.proto` | the players' body parts, skins, hair colours and hairs | [Figures and the rig](characters.md) |
| `rig.txtpb` | `rig.proto` | the skeleton, the legs, how it stands, idles, walks, runs and dies, `builds` | [Figures and the rig](characters.md) |
| `guilds.txtpb` | `guilds.proto` | the price of founding a guild | [The guilds file](guilds.md#the-guilds-file) |
| `combat.txtpb` | `combat.proto` | chances of a miss and of a critical hit, the damage of one, and how health comes back | [The combat file](combat.md#the-combat-file) |

The pages show each schema in full, an entry taken from the file as the docs build, the fields and
the checks that refuse a bad entry. The files of the quests, recipes, factions, guilds, combat and the campus
are shown whole.

A kind of monster and an item are entries that the code points to by id, which is the
[Type Object](https://gameprogrammingpatterns.com/type-object.html) pattern of Game Programming
Patterns, where a breed of monster is an object loaded from a file in place of a class. `MonsterOf`
(`server/world/monsters.cc`) gives a `Monster` the id of the `monsters::Kind` and a copy of the
numbers, and a stack in a bag has the id of the `items::Item`.

## How a land is made

A world is a `nanommo_server` with a name and a seed, which runs the lands of the world file
([Worlds and lands](worlds.md#lands)). A land is data, apart from what the climate does, which is
code.

| Part | Where | Read by |
|---|---|---|
| The world's name and seed | `NANOMMO_WORLD`, `NANOMMO_WORLD_SEED` | the world server, which sends the seed to the clients |
| Name, seed offset, whether it is a dungeon or the battle land, gates | the land's entry in `world.txtpb` | all programs, as the content loads |
| Island shape, lake, old wood, town, trees, rocks, stone colours | the land's entry in `world.txtpb`, with the defaults | the terrain, on servers and clients alike |
| Sky through the day, colours, sea, sounds, weather | the land's biome in `world.txtpb` | the client, and the server for the weather |
| What falls in the weather and what lives there | the biome's `climate`, which is code | the client |
| Monsters with a fixed home, and camps that the seed places | `spawns` and `camps` in `monsters.txtpb`, by the land's name | the world server |
| NPCs | `spawns` in `npcs.txtpb`, by the land's name | the world server |
| Bases, standards and towers of Campus Martius | `campus.txtpb` | the Campus Martius server, the client |

A land's island grows from the world's seed plus the land's offset, in the shape the entry in the
world file gives (`Terrain(seed, ShapeOf(world, land))`, see [The island](island.md)). The server
tells a client the land by position in the file, and the content checks that each gate has a gate
back and each dungeon a gate ([The world file](world.md#checks)). A new land takes an entry in the
world file, with a new biome or one that another land has, the gates and a gate back from
each land they lead to, the monsters and NPCs that stand in it, and the name translated in
`client/assets/po/ro.po`. Clients need the new world file, as it is in the content hash.

## Reading and checking

| Reader | Content folder |
|---|---|
| world servers and bots, from a checkout | `data` in the repository they were built from |
| world servers, from the servers' download | `content` beside them |
| world servers and bots, with `NANOMMO_CONTENT` set | that folder, which their images set to their copy in `/usr/local/share/nanommo/content` |
| client | the copy the build puts next to it |
| client built with `NANOMMO_PACK_CONTENT` | `content.pack` next to it, sealed ([The content pack](#the-content-pack)) |
| client with `--pack <file>` | that pack |
| client with `--watch <folder>` or `--view <folder>` | that folder, read again as the files are saved |

`common/content/content.h` (`nanommo_content`) reads the folder with protobuf's `TextFormat`, which
reports a field missing from the schema, or a value of the wrong type, with the file and line. Each
file is then checked for what types can't express, with the rules on the page for it, and `CheckContent`
checks references across the files. The server, the client and the bots refuse to start on content
that fails.

All files with ids refuse an id of 0, which protobuf gives a field left out, and an id that two
entries share (`ById`, `common/content/checks.h`). Spawns and camps name a kind and a land that exist
(`CheckSpawn`). `CheckContent` then checks the references below.

- Monsters drop and hold items in the items file, and swing with skills in the skills file, whose
  moves turn bones their body's rig has.
- NPC kinds wear items in the items file, have a hair in the figures file and teach skills in the
  skills file.
- Quest givers, the people to meet, monsters and prizes exist, givers and people stand in the land of
  a quest that names one, and recipe items exist in counts of at most a slot.
- Parts of the body, of hairs, of items and of monster bodies sit on joints of the rig, the rig a
  monster body names for the parts.
- Faction heralds are in the NPCs file, and each faction has a Campus Martius base.
- Campus Martius bases, standards and towers are for factions in the factions file and inside the
  clearing of the field, with standards held by boss kinds without adds and towers of a kind whose
  look is a tower.
- The catches of a biome are items in the items file.
- Resources grow as plants of biomes in the world file, give items of the items file, take a tool that an
  item is and have a pose in the skills file.

## Text and references

Names and quest text are English, hashed by `ClientHash` and used by the servers. The client
translates them by kind and id, such as `item 8`, as it shows them, which keeps languages out of the
content ([Translations](translations.md#how-it-works)), and server sentences name content by id for
the client to say in the player's language. Items also have a plural, "a Bone" and "$0 Bones", for
server sentences.

Fixed-home monsters, camps and NPCs name their kind by id and their land by name. A quest names the
giver's NPC kind, the monster kind and the prizes by id, a recipe names the items, and a faction the
herald's NPC kind. A resource names the items and the pose by id, and the plants by name.

## Ids, bags and the wire

- Ids start at 1, and an item or kind keeps the same id for good, as both are saved and sent by id.
  Protobuf omits a zero, and the client reads a missing weapon or kind as one it knows.
- A bag holds items by id ([Items](items.md)), saved with the player
  ([Saving players](saving.md)). A player without a bag gets the kit, which keeps the kit out of the
  database. The main-hand item is still saved in the `weapon` column of `players`, from V5, for
  servers from before bags.
- Player weapons, monsters and NPCs go to clients by id, once a second with names and levels, and
  the client looks up name and look in the content. The old fields for a monster's name and an
  NPC's name, colour, radius and talking are reserved in `nanommo.proto`. A monster of an unknown
  kind is drawn as a cube.

## Client hash

Each side reads a copy, which a client and a world have to agree on. A world computes
`ClientHash`, a 64-bit FNV-1a [hash](https://algs4.cs.princeton.edu/34hash/) over the deterministic
serialization of what the client reads, which covers the following.

- The figures and the rig, which draw characters the same on both. A rig's `idle` and `idles` stay out,
  since the client alone plays them ([Idles](characters.md#idles)).
- Items without their `weapon`.
- Monster kinds' ids, names, looks, `peaceful`, skills without `damage`, `cooldown_ms` and `range`, and phase
  start health, with the monsters' bodies and rigs. A body's `pieces`, `falls_apart` and `idles` stay
  out, since the client alone drops the pieces ([Monsters](monsters.md#pieces-that-come-off)) and plays
  the idles, and so does the `material` of a body or a look
  ([Monsters](monsters.md#what-a-monster-is-made-of)).
- NPC kinds' ids, names, `talks`, looks, `teaches`, `sells` and `lines`.
- Quests, recipes, resources, factions, and the guilds and campus files in full.
- The combat file without the `recovery`, which the world alone reads.
- Cinematics without their shots, their song and the song volume, which the client alone plays.
- Skills and parts without their `effect` and `art`, and skills without the `move`, the `variants` and
  the `casts` of their look, which change the picture alone, with the skills' `fishing` poses.
- The `beats` of skills without their cuts.
- The emotes in full.
- The world file, from which the clients build the islands as the servers do. It leaves out the biomes'
  catches, which the servers alone read, and what the clients alone read without a change to an
  island's shape, such as the biomes' `turf`, `floor` and `flyers`, the `plants` that no resource names, and
  the lands' `pastures`, `roads` and `landmarks`.

The world registers the hash with Consul, and the login server lists it with the world. A client
marks a world whose hash differs from that of the client and doesn't log in to it. Servers and client print
their hash at start. Fights and skill effects stay out, which lets a sword's damage or a skeleton's
leash change without a new client.

## Changing the content

A content change, such as the sword's reach, is a file edit and a restart of the world servers, plus
a client rebuild when it touches what the client reads. A new item or kind is a new entry with the
next id, as the Ash Skeleton was, and a monster drops an item once the loot of that kind names it.

## Editing with the game open

`./build/bin/nanommo_client --watch data`, run from the top of the repository, plays offline on the
files in `data/` in place of the copy beside the client, which lets an editor such as VS Code beside
the game change the content while it runs. `ContentWatch` (`client/platform/files.h`) compares the
modification times of the folder's `.txtpb` files twice a second, and once one has changed, the
client reads and checks the whole folder again with `ReadContent`. A land's name after the folder,
as in `--watch data "Campus Martius"`, starts the offline world in that land, where the battle land
has the standards and towers of the field and the player starts at the first base, in the faction of that base.

| After a save | The client |
|---|---|
| The folder reads and checks | Makes the offline world again from it (`LocalConnection::Reload`), with the player where they stood and with what they had, spawns the monsters and NPCs again, and names the saved files in the events window |
| A file fails to parse or to check | Keeps the content it had, and shows the error with the file and line in the events window and on standard error |
| `world.txtpb` or `resources.txtpb` is among the saved files | Builds the land again behind the loading screen as well |

The windows hold the content by reference, while the client makes these again from the new content,
which shows a saved file's changes without a restart.

| Made again | What it holds |
|---|---|
| The animator, the telegraphs and the hotbar | Figures from the world, monsters' skills as they wind up and land, the skills on the bar |
| `Renderer::Reload` | The players' figures, the monsters' bodies, the skills' fx, the world file the land's meshes come from, the clockwork figures, and the towers' look |
| `ItemPreviews::Reload` | The items' models in the bag |
| `Soundboard`, `Casts::Swings` | The skills' sounds, and the sounds of the monsters' swings |

| File | Shows at once | After the loading screen |
|---|---|---|
| `items.txtpb` | Names, stats and what an item adds, in the windows and in fights, the look and the model in the bag | |
| `monsters.txtpb` | Names, stats, tints, spawns, bodies, rigs and the sounds of swings | |
| `npcs.txtpb` | Names, lines and where they stand | |
| `quests.txtpb`, `recipes.txtpb` | All they hold, with the marks over quest givers | |
| `skills.txtpb` | Numbers in the hotbar, the trainer window and fights, effects as drawn and their sounds | |
| `emotes.txtpb` | The commands, the sentences and the poses | |
| `factions.txtpb`, `campus.txtpb` | All they hold | |
| `world.txtpb` | The sky and the weather | The land's shape and colours, town walls, campfires and shoals |
| `resources.txtpb` | What a harvest takes and gives | Which plants and crystals can be harvested |
| `automatons.txtpb` | | The clockwork figures |
| `figures.txtpb`, `rig.txtpb` | The figures | |
| `guilds.txtpb`, `combat.txtpb` | All they hold | |

Taking away an item, skill, quest or NPC kind that the player holds or has open can crash the
client, which looks them up by id, while changing and adding entries is safe.

The client also watches the shaders in the `client/shaders` beside the folder, and loads them again
once one is saved ([Shaders](shaders.md#shaders)).

## The content viewer

`./build/bin/nanommo_client --view data "Woolly Mammoth"` plays offline as `--watch data` does, with
one creature alone on open ground in the Meadows and a panel for the animations in place of the HUD.
The name is that of a creature, a skill, an item to wear, a land or a cinematic, in upper or lower case, and the
first creature of `monsters.txtpb` shows without one.

![A Spider stands on bare turf beside the panel, whose last row has the switch for the grass](screens/viewer.webp)

The lists at the top of the panel choose what to look at, and the search leaves the names with those
letters in them.

| List | A click |
|---|---|
| Creatures | Shows the creature |
| Items | Shows the character alone with the item on, or takes it off. A weapon that fits both hands is listed for each |
| Skills | Lets the character use the skill on the creature picked last, which stands within reach, takes the damage and is thrown and burnt as in the game, and doesn't strike back |
| Emotes | Plays the emote |
| Land | Sets the hour, the weather or the land |
| Cinematics | Plays the [cinematic](cinematics.md), or one of the shots in it from the start |

![The character stands alone in a cloak, beside the list of items](screens/viewer-items.webp)

![The character cuts the moon of the Severing Moon above a Grave Spider, beside the panel with the list of skills](screens/viewer-skills.webp)

| Under the lists | Does |
|---|---|
| Idle, Walk, Run, Attack, Death | Plays the motion. Walk and Run follow a circle with a radius of 8 m, a creature at the speeds under `fight`. The attack of the character goes on with the combo |
| Swing 1, Swing 2 | Attacks with one move of the swing of a creature, the `move` or one of the `variants`, where Attack draws a move by lot for each swing as in the game |
| The name of a creature's skill | Winds the skill up for the `telegraph_ms` and lets it land |
| 100%, 50%, 25%, 10% | Slows the scene down |
| Repeat | Plays a skill or an emote again 1.5 s after the end, without the cooldown, and raises the dead after 4 s. Without it, each plays once |
| Pause, Step | Stops the scene, and moves it on by a twelfth of a second, which is one pose ([Held poses](figures.md#held-poses)). Another creature or land starts it again |
| Grass | Draws the plants on the ground, which hide the feet of a creature and are left out at first. The Land list has them on |

The movement keys walk the creature or the character through the land, and the character also jumps,
dashes and rides as in the game. The camera turns and zooms as in the game, also while the scene is
paused, Z hides the panel and N opens [Stats for nerds](frame.md#stats-for-nerds). A save keeps the
pick, the clothes and the camera, and plays the motion again from the start. The panel shows the
error of a file that fails to parse or to check.

`Viewer` (`client/net/viewer.h`) is a `Link`, as a connection to a server is, and makes 20 snapshots
a second of a world with the creature in it. For the character it runs a `World` of the servers'
library (`Rehearsal`, `client/net/rehearsal.h`), a new one for each take, with the creature in it when
the character fights. The
animator, the effects and the renderer draw them with the code that draws the game.

## The content pack

A release, web or phone client reads the content from `content.pack`, one sealed file beside the
program, in place of the folder of text files, which keeps the content from being read or changed in
a text editor. `common/content/pack.h` (`nanommo_content_pack`) holds `PackContent`, which seals
loaded content, and `ReadPack`, which opens a pack into the same `Content` and puts the world in
`Lands()` as `ReadContent` does.

| Part | What it is |
|---|---|
| `pack.proto` | `nanommo.pack.Pack`, the messages of all files in `data/` in one, with the designed skills, in protobuf's binary format |
| The seal | AES-256-GCM (`common/content/seal.h`), a random 12-byte nonce, then the ciphertext, then the 16-byte tag, with OpenSSL on computers and phones and Web Crypto in a browser (`seal_web.cc`), which a page has on `https://` or `localhost` |
| The build key | `NANOMMO_CONTENT_KEY`, 64 lower-case hex digits, which a configure without one fills in at random and keeps in the CMake cache. CMake writes it to `build/content.key` and compiles it into the client (`KeyFromHex`) |
| `nanommo_pack <content folder> <key file> <pack>` | Reads and checks the folder as `ReadContent` does, seals it, opens the pack again and checks that the client hash is the same as for the folder |
| `NANOMMO_PACK_CONTENT` | A CMake option, on by default with `NANOMMO_PACKAGE` and in Emscripten and Android builds, which seals `data/` into `bin/content.pack` as the client builds and ships the pack in place of the `content` folder, in the release archive, the page's preloaded files and the APK's assets |
| `--pack <file>` | The client reads that pack, given first on the command line, before the other words |

The Android build can't run the `nanommo_pack` it cross-compiles, and seals with
`NANOMMO_HOST_PACKER`, which the `android` preset sets to `build/bin/nanommo_pack` from the
`release` preset, so that preset builds first. The web build makes `nanommo_pack` for Node
(`-sENVIRONMENT=node -sNODERAWFS=1`), which seals with Node's Web Crypto. A pack sealed with another
build's key, or with a byte changed, fails the tag, and the client stops at start with the pack's
path and the reason. The key sits in the client, where a determined reader can find it, so the
servers' content and checks stay what decides the game.

## Checked as a graph

`CheckContent` can't tell whether a player can reach each thing, such as a quest whose giver stands
in no land, a monster without spawns or camps, an item that no drop, gift, sale or recipe
produces, or a recipe that takes one, nor whether recipes loop. The content tests (`common/content/graph_test.cc`)
check this as a graph in [smollerGraph](https://github.com/smollerGraph/smollerGraph), the graph
database from the series of that name, which the build fetches at a pinned version
([decision 40](decisions/0040-check-the-content-as-a-graph-with-smollergraph.md)).

`AddContentGraph` (`common/content/graph.h`) adds nodes for a new player and for each land, monster
kind, NPC kind, quest, item, skill, recipe, resource and faction, and a relationship for each way a player
gets from one to the next.

| Group | Names |
|---|---|
| Labels | `Player`, `Land`, `Monster`, `Npc`, `Quest`, `Item`, `Skill`, `Recipe`, `Faction`, `Resource` |
| Ways | `STARTS_IN`, `STARTS_WITH`, `KNOWS`, `GATE`, `SPAWNS`, `STANDS`, `DROPS`, `SUMMONS`, `SWINGS` (monster to the skill it swings with, which a player sees), `GIVES`, `REWARDS`, `TEACHES`, `SELLS`, `NEXT`, `CRAFTS`, `MAKES`, `ENLISTS` (herald to faction), `DRESSES` (faction to the items of the uniform), `FIGHTS_IN` (faction with a base to Campus Martius, which has no gate), `FISHES` (new player to a catch), `HARVESTS` (new player to a resource), `YIELDS` (resource to an item), `POSES` (an item with a `rod` to the skills of `fishing`, and a resource to a pose), `WEARS` (NPC to a costume, which a player sees) |
| Not ways | `ASKS_FOR` (quest to the monster, to the people to meet or to the lands to visit), `INTO` (item to a recipe that takes it), `CATCHES` (land to an item the water of the biome gives), `GROWS` (land to a resource) |

- A costume is an item for the head or the body without a stat, such as the Healer's Robe, and needs an NPC that
  wears it. Clothes with a stat need a way to a player as well. Heralds have no `WEARS`, because their faction
  `DRESSES` players in the same uniform.
- Campus Martius `SPAWNS` the standards' wardens and guardians and the towers' kind, which no spawn
  in the monsters file has.
- A path reaches a node through one way in, while a recipe needs all of the inputs, so
  `AddContentGraph` ends in rounds. A round asks for the items a new player reaches, by the shortest
  paths `Unreachable` uses, and adds a `CRAFTS` from the new player to each recipe whose inputs are
  all reached, which reaches what it `MAKES`, and a `FISHES` to each catch of a land reached, once a
  rod is reached too. A resource gets a `HARVESTS` in the same way, once a land where it grows and an item with
  the tool are reached. Rounds repeat until one adds none of these, since an output or a catch
  can feed another recipe, as the Bone Sword feeds the Ash Blade and Minnows a Health Potion.
- `Unreachable` lists nodes that no path from a new player reaches, and quests whose monster, person
  to meet or land to visit is out of reach, so a faction whose herald stands in no land shows as "Victoria, a faction". The test on
  the game's content expects none. smollerGraph looks for a shortest path by
  [breadth-first search](https://algs4.cs.princeton.edu/42digraph/), from both ends at once.
- `Cycles` lists items that lead back into themselves through recipes, with the loop, such as
  `Bone leads back to Bone: (Bone)-[:INTO]->(Bind a Bone Sword)-[:MAKES]->(Bone Sword)-[:INTO]->...`.
  smollerGraph's Cypher can't bind one variable to both ends of a path, and the shortest path from a
  node back to the same node is the bare node, which leaves two queries joined in C++, a shortest path from each
  recipe to each item it leads to along `MAKES` and `INTO`, and each item `INTO` each recipe. An item
  whose recipe leads back to it is a cycle, closed by a relationship and a shortest path back as in
  [ShortestDirectedCycle](https://algs4.cs.princeton.edu/42digraph/ShortestDirectedCycle.java.html)
  from Sedgewick and Wayne's *Algorithms*. The test on the game's content expects none.
- `nanommo_graph content content.sg` writes the graph and prints what is out of reach or loops,
  exiting with 1 when it finds some. smollerGraph's `sg`, built with
  `cmake --build build --target sg`, serves it with the explorer as `build/bin/sg serve content.sg 8474`.

A new kind of link in the content needs a relationship in `common/content/graph.cc` too.
