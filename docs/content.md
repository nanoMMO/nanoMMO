# Content

The game content is data in `data/`, which the world servers, the client and the bots read. Each
file is in protobuf text format, with its schema in `common/content` beside the code that reads it,
and its first two lines, `# proto-file:` and `# proto-message:`, name that schema for editors and
tools that check text protos and complete their fields.

| File | Schema | Holds | See |
|---|---|---|---|
| `items.txtpb` | `items.proto` | 13 items, the kit (`starting`), `retired` ids | [Items](gameplay.md#items) |
| `monsters.txtpb` | `monsters.proto` | 9 kinds of monster, fixed homes, camps | [The world boss](gameplay.md#the-world-boss), [Campus Martius](gameplay.md#campus-martius) |
| `npcs.txtpb` | `npcs.proto` | 9 kinds of NPC, where each NPC stands | |
| `quests.txtpb` | `quests.proto` | 3 quests | [Quests](gameplay.md#quests) |
| `skills.txtpb` | `skills.proto` | 16 skills, `starting`, `attack` | [Skills](gameplay.md#skills) |
| `recipes.txtpb` | `recipes.proto` | 3 recipes | [Crafting](gameplay.md#crafting) |
| `factions.txtpb` | `factions.proto` | 3 factions | [Factions](gameplay.md#factions) |
| `campus.txtpb` | `campus.proto` | Campus Martius hours, bases, standards, towers | [Campus Martius](gameplay.md#campus-martius) |
| `figures.txtpb` | `figures.proto` | the players' bodies and hair | [Characters](graphics.md#characters) |
| `rig.txtpb` | `rig.proto` | the skeleton, how it stands, idles, walks, runs and dies, `builds` | [Characters](graphics.md#characters) |
| `world.txtpb` | `world.proto` | the lands' islands, lakes, old woods, towns, trees, rocks and stone colours | [The world file](world.md) |

| Content | Entries |
|---|---|
| Items | Sword, Health Potion, Bone, Leather Cap, Leather Tunic, the Ashlands' Ash Blade and Ash Buckler, the starting Linen Shirt, Cloth Trousers and Plain Shoes, Leather Boots, and the crafted Bone Buckler and Bone Sword |
| Monsters | Skeleton, Ash Skeleton and Crypt Skeleton (the last two with a skill each), the boss Bone Colossus (four skills), the Spider and the boss Brood Mother (two skills) on its legs, and Campus Martius's Warden of Mars, Guardian and Tower |

#### Fields

Items, kinds of monster and kinds of NPC have an `id`, a `name` and parts, from which the server and
the client each read what they need.

| Part | Read by | Holds |
|---|---|---|
| item `weapon` | server | reach, swing and hit times, damage |
| monster `fight` | server | reach, swing and hit times, damage, sight, leash, wander distance |
| monster level, health, experience, loot, gold | server | |
| item `look` | client | sword, flask or bone, the parts it is worn as, length, grip, icon, tint ([Items](items.md)) |
| monster `look` | client | body, what it holds, the skill it swings with, tint, `tower` (drawn in stones, without a body), `spider` (walked on its eight legs by the client's own controller, see [The spider](spider.md#in-the-game)) |
| NPC `look` | client | skin, hair colour, hair, weapon, clothes, the colour of what is dyed |

A monster's `skills` are telegraphed blows ([Monsters' skills](gameplay.md#monsters-skills)).

| Field | Read by | Meaning |
|---|---|---|
| `id` | both | unique among its kind's skills |
| `name` | client | |
| `shape` | client | `CIRCLE` round the monster, or `CONE` in front of it, `arc` degrees wide |
| `size` | client | how far out the shape goes, in metres |
| `telegraph_ms` | client | how long the shape shows before the skill lands |
| `color` | client | |
| `damage` | server | |
| `cooldown_ms` | server | counted from the start of the skill |
| `range` | server | how near its target has to be for the skill to start |

A kind with `phases` is a boss. A phase has the `health` it starts at, in percent of the boss
maximum (the first at 100), its `skills`, as ids among the kind's, which the boss uses in that phase
and in the kind's order, and its `adds`, a count of a `kind` that appears round the boss as the
phase starts. The client marks phase starts on the boss bar, while skills, adds and `respawn_ms`
(10 s when unset) are the server's.

An item has parts and no type, which makes a new item that combines existing parts a new entry
without code.

| Field | Meaning |
|---|---|
| `stack` | how many fit in a bag slot |
| `equip` | the slot it is worn in, and `modifiers` of `STAT_DAMAGE`, `STAT_HEALTH` or `STAT_ARMOUR` |
| `use` | what using one does, and how often |
| `rolls` | modifiers rolled as each one is made, from `min` to `max` |
| `starting` | the kit a new player gets |
| `retired` | ids of removed items, which no item can take again |

A skill has its `effect` for the server, and its `look` (icon, move, fx) for the client, while
level and cooldown are read by both. `starting` lists the skills new players know, `attack` is the
Space swing that all players know, and a kind of NPC's `teaches` lists skill ids.

A recipe is made from the bag anywhere. It has `inputs` (an `item` and a `count` each), which it
consumes, an `output` of the same shape, the `seconds` it takes and the `level` it needs. Players
know all recipes at or below their level, which leaves no per-player list to store. Each item count
is at most one slot, which guarantees the output a slot that the inputs emptied.

A faction is sworn to permanently. It has an `id`, a `name`, a `color` as 0xRRGGBBAA that marks its
players' names, and a `herald`, the id of the NPC kind who swears players in. Heralds are ordinary
NPC kinds, dressed in the faction colour in the NPCs file, and a faction whose herald stands in no
land can't be joined. A player's faction is saved by id.

The campus file holds Campus Martius.

| Field | Holds |
|---|---|
| `openings` | `hour` and `minute`, UTC |
| `minutes` | how long each opening lasts (now daily at 19:00 for 30) |
| `bases` | a `faction` id and `x`, `z` in metres from the centre, where its players enter and respawn |
| `points` | standards, with `id`, `name`, `x`, `z`, the `warden` boss kind that holds it at the opening and the `guardian` boss kind that holds it for a faction that takes it |
| `towers` | a `faction`, `x`, `z` and its `kind`, the Tower, which has no `fight` |

`ClosesAt`, `NextOpening`, `BaseOf` and `PointOf` in `common/content/campus.h` read it for the
servers, for the herald window, which shows the next opening, and for the clients, which name the
standards.

The skins, hair colours and `hairs` of the figures file, and the `builds` of the rig, are the choices
in [Making a character](gameplay.md#making-a-character). A `Hair` or `Build` `name` labels it there
("Short" to "Bald", "Slight" to "Heavy"), and a choice without one shows its number. A character's
looks are indices into these lists, which means new entries go at the end, since inserting or
removing one changes the looks of all characters who chose a later entry. Characters from before
looks could be chosen, and the NPCs' builds, are picked by id from the first `skins_by_id` skins
and `builds_by_id` builds, which keeps them as they were when entries are added.

#### Text and references

Names and quest text are English, hashed by `ClientHash` and used by the servers. The client
translates them by kind and id, such as `item 8`, as it shows them, which keeps languages out of the
content ([Translations](translations.md#how-it-works)), and server sentences name content by id for
the client to say in its player's language. Items also have a plural, "a Bone" and "$0 Bones", for
server sentences.

Fixed-home monsters, camps and NPCs name their kind by id and their land by name. A quest names its
giver's NPC kind, its monster kind and its prizes by id, a recipe names its items, and a faction its
herald's NPC kind.

#### Validation

`common/content/content.h` (`nanommo_content`) reads the folder with protobuf's `TextFormat`, which
reports a field missing from the schema, or a value of the wrong type, with its file and line. The
server, the client and the bots refuse to start on content that fails. Each file is then checked for
what types can't express.

- Items and kinds have ids, all unique.
- An item's parts agree. A weapon is held in the main hand, worn items have a slot, and stackable
  items are neither worn nor rolled. Rolls go from less to more.
- The kit's items exist and fit in a slot, and no item has a retired id.
- Spawns and camps name a kind and a land that exist, and a fixed-home monster's leash stays short
  of the middle of its land, where players respawn.
- Skills have a level and hit before their cast ends. Starting skills exist.
- A monster skill has an id unique among its kind's, a size, an arc when it's a cone, a range above
  zero and at most its size (which puts its target inside it), a telegraph of at least 500 ms
  (`kShortestTelegraph`), and a cooldown at least as long.
- A boss's first phase starts at 100%, and later ones below the one before and above zero, using
  the kind's skills and calling up a positive count of a kind in the file.
- Drop chances are between 0 and 1, drop counts and gold go from less to more.
- NPC kinds have a skin. Quests have a giver, a kill count and a positive count of each prize.
- Recipes have a level, a duration, inputs, and a positive count of each item.
- Factions have a colour and a herald, which no other faction shares.
- Campus Martius opens at least once a day, at valid times of day, for between 1 minute and a day,
  with each base for a faction and at most one per faction. Standards have an id and a name, and
  ids are unique.

Once all files are read, `CheckContent` checks references across them.

- Monster drops are in the items file, trainers' skills in the skills file, NPC hair in the figures
  file and NPC clothes in the items file.
- Quest givers, monsters and prizes exist, and recipe items exist in counts of at most a slot.
- Parts of figures, hairs and items sit on joints of the rig.
- Faction heralds are in the NPCs file, and each faction has a Campus Martius base.
- Bases are for a faction in the factions file, inside the clearing of the field.
- Standards are on the field, with a warden and a guardian that are boss kinds in the monsters file
  without adds, since adds are the world's monsters and the standards' bosses aren't.
- Towers are for a faction in the factions file, on the field, of a monster kind whose look is a
  tower.

#### Ids, bags and the wire

- Ids start at 1, and an item or kind keeps its id for good, as both are saved and sent by id.
  Protobuf omits a zero, and the client reads a missing weapon or kind as one it knows.
- A bag holds items by id ([Items](gameplay.md#items)), saved with the player
  ([Saving players](saving.md)). A player without a bag gets the kit, which keeps the kit out of the
  database. The main-hand item is still saved in the `weapon` column of `players`, from V5, for
  servers from before bags.
- Player weapons, monsters and NPCs go to clients by id, once a second with names and levels, and
  the client looks up name and look in its own content. The old fields for a monster's name and an
  NPC's name, colour, radius and talking are reserved in `nanommo.proto`. A monster of an unknown
  kind is drawn as a cube.

| Reader | Content folder |
|---|---|
| world servers and bots, from a checkout | `data` in the repository they were built from |
| world servers, from the servers' download | `content` beside them |
| world servers and bots, with `NANOMMO_CONTENT` set | that folder, which their images set to their own copy in `/usr/local/share/nanommo/content` |
| client | the copy the build puts next to it |

#### Client hash

Each side reads its own copy, which a client and a world have to agree on. A world computes
`ClientHash`, a 64-bit FNV-1a over the deterministic serialization of what the client reads, which
covers the following.

- The figures and the rig, which draw characters the same on both.
- Items without their `weapon`.
- Monster kinds' ids, names, looks, skills without `damage`, `cooldown_ms` and `range`, and phase
  start health.
- NPC kinds' ids, names, `talks`, looks and `teaches`.
- Quests, recipes, factions and the campus file in full.
- Skills without their `effect`.
- The world file in full, from which the clients build the islands as the servers do.

The world registers the hash with Consul, and the login server lists it with the world. A client
marks a world whose hash differs from its own and doesn't log in to it. Servers and client print
their hash at start. Fights and skill effects stay out, which lets a sword's damage or a skeleton's
leash change without a new client.

A content change, such as the sword's reach, is a file edit and a restart of the world servers, plus
a client rebuild when it touches what the client reads. A new item or kind is a new entry with the
next id, as the Ash Skeleton was, and a monster drops an item once its kind's loot names it.

## Checked as a graph

`CheckContent` can't tell whether a player can reach each thing, such as a quest whose giver stands
in no land, a monster without spawns or camps, an item that no drop, gift or recipe
produces, or a recipe that takes one, nor whether recipes loop. The content tests (`common/content/graph_test.cc`)
check this as a graph in [smollerGraph](https://github.com/nenuadrian/smollerGraph), the graph
database from its own series, which the build fetches at a pinned version
([decision 40](decisions/0040-check-the-content-as-a-graph-with-smollergraph.md)).

`AddContentGraph` (`common/content/graph.h`) adds nodes for a new player and for each land, monster
kind, NPC kind, quest, item, skill, recipe and faction, and a relationship for each way a player
gets from one to the next.

| Group | Names |
|---|---|
| Labels | `Player`, `Land`, `Monster`, `Npc`, `Quest`, `Item`, `Skill`, `Recipe`, `Faction` |
| Ways | `STARTS_IN`, `STARTS_WITH`, `KNOWS`, `GATE`, `SPAWNS`, `STANDS`, `DROPS`, `SUMMONS`, `GIVES`, `REWARDS`, `TEACHES`, `NEXT`, `CRAFTS`, `MAKES`, `ENLISTS` (herald to faction), `FIGHTS_IN` (faction with a base to Campus Martius, which has no gate) |
| Not ways | `ASKS_FOR` (quest to its monster), `INTO` (item to a recipe that takes it) |

- Campus Martius `SPAWNS` the standards' wardens and guardians and the towers' kind, which no spawn
  in the monsters file has.
- A path reaches a node through one way in, while a recipe needs all of its inputs, so
  `AddContentGraph` ends in rounds. A round asks for the items a new player reaches, by the shortest
  paths `Unreachable` uses, and adds a `CRAFTS` from the new player to each recipe whose inputs are
  all reached, which reaches what it `MAKES`. Rounds repeat until one adds no new recipe, since an
  output can feed another recipe, as the Bone Sword feeds the Ash Blade. The game's recipes take two
  rounds, plus a third that adds no recipe.
- `Unreachable` lists nodes that no path from a new player reaches, and quests whose monster is out
  of reach, so a faction whose herald stands in no land shows as "Victoria, a faction". The test on
  the game's content expects none.
- `Cycles` lists items that lead back into themselves through recipes, with the loop, such as
  `Bone goes back into itself: (Bone)-[:INTO]->(Bind a Bone Sword)-[:MAKES]->(Bone Sword)-[:INTO]->...`.
  smollerGraph's Cypher can't bind one variable to both ends of a path, and its shortest path from a
  node back to the same node is the bare node, which leaves two queries joined in C++, a shortest path from each
  recipe to each item it leads to along `MAKES` and `INTO`, and each item `INTO` each recipe. An item
  whose recipe leads back to it is a cycle. The test on the game's content expects none.
- `nanommo_graph content content.sg` writes the graph and prints what is out of reach or loops,
  exiting with 1 when it finds some. smollerGraph's `sg`, built with
  `cmake --build build --target sg`, serves it with its explorer as `build/bin/sg serve content.sg 8474`.

A new kind of link in the content needs its relationship in `common/content/graph.cc` too.
