# Gameplay

A player makes a character, explores the lands of a world and fights the monsters in them, alone, in a
party or against other players. This page covers making a character, fighting and dying, and corrupted
ground, while the other rules of the game have a page per topic.

| Page | What it covers |
|---|---|
| [Movement](movement.md) | Swimming, jumping and dashing, with the current at sea and lava |
| [Monsters](monsters.md) | The kinds, where they live, how they attack, their skills and the bosses |
| [NPCs](npcs.md) | The people of the towns, where they stand and what they do |
| [Skills](skills.md) | Strike and the other skills, the hotbar, trainers and skills that players design |
| [Items](items.md) | Weapons, potions, armor and cloaks, the bag, and the loot that monsters drop |
| [Pets and mounts](pets-and-mounts.md) | Pets, the horse, and flying on the Griffin |
| [Quests](quests.md) | Who gives them, what they ask for and what they give |
| [Crafting, harvesting and fishing](crafting.md) | The recipes, the professions, the crystals and plants to harvest, and the fish |
| [Chat](chat.md) | The channels, whispers, speech bubbles, emotes, links and dice |
| [Friends](friends.md) | The list of friends, and who of them plays |
| [Parties](parties.md) | Playing together, in up to 40 players |
| [Guilds](guilds.md) | Founding and running a guild, and wars between guilds |
| [Trading](trading.md) | Trades of items and aurei between two players |
| [Duels](duels.md) | Fights that two players agree to |
| [Factions and Campus Martius](factions.md) | The three factions and the battlefield where they fight |
| [Game masters](game-masters.md) | The commands of game masters, and the reports of players |

## Making a character

A character's looks are indices into lists in the content, chosen once at creation and sent by worlds
with the name (see [Content](content.md) and
[decision 44](decisions/0044-looks-are-chosen-once-and-names-show-over-whoever-is-pointed-at-or-picked.md)).

![Choosing a build, skin tone, eyes, mouth and hairstyle for Rowan, who wears the starting clothes](screens/new-character.webp)

| Look | List |
|---|---|
| Build | `builds` in `data/rig.txtpb` |
| Skin | `skins` in `data/figures.txtpb` |
| Eyes | `eyes` and `eye_lines` in `data/figures.txtpb`, three shapes that are plain or have a brow and a line under them |
| Mouth | `mouths` in `data/figures.txtpb`, a full one, a straight one, a smile and none |
| Hair | `hairs` in `data/figures.txtpb` |
| Hair color | `hair_colors` in `data/figures.txtpb` |

New looks start from one of the `presets` in `data/figures.txtpb`, which the creation screen shows in a
row, and Random mixes them. Clothes are items and not a choice here. The figures on the screen wear the
[starting kit](items.md), which all characters begin with. Characters made before 0.94.0, and the bots,
take their looks from their id, which also picks the eyes and the mouth of characters from before the
choice of a face.

## Fighting

Clicking a monster picks it, which draws a target frame with the name, level and health, and hangs a red
crystal over the monster's head (`Crystal`, `client/ui/looks/crystal.h`). The crystal turns in 3.7 s, floats up and down
by a few pixels, and breaks into eight facets as the target dies, which fly apart and fall for 0.7 s. It is
the mark of the target alone, and other monsters show their name or health as before. A click on the ground, Escape, the target's death or a change of land clears the
pick. Each input carries the pick (`Input.target`), which the world keeps as the target of the
player. The nameplate of a monster shows the level and health over the name, while the nameplate of
a player shows the name alone, since the target frame and the party's rows show theirs.

R picks a target from the keyboard. The first press takes the nearest monster on the screen within 40 m, or the
nearest player that you may attack, and further presses go through the others from near to far, then start again.
`NextTarget` (`client/render/next_target.h`) goes by who was picked before, since an order by distance alone would
swap two monsters that run about and return to the same one. After 4 s without a press the nearest comes first again.

![A skeleton picked with R, with the crystal over the head and the health at the top of the screen](screens/next-target.webp)

[Strike](skills.md#strike) and the other skills are what a player fights with, and
[Monsters](monsters.md#attacks) has how the monsters fight back.

### Death, levels and health

A monster at zero health dies, and the killer gets the experience and the drops into their bag (see
[Loot and aurei](items.md#loot-and-aurei)). The death of a boss is shared (see [Bosses](monsters.md#bosses)). The dead play their
death animation and lie for 10 s (`World::kRespawnTime`), or a monster for the `respawn_ms` of the
kind, after which a monster returns to the spawn at full health. A player comes back when they ask,
once the wait is over, and the world refuses earlier requests. Respawn puts them in the middle of
their land at full health. Each world sent to a dead player carries the wait left (`respawn`, in ms),
which drives the countdown on the Respawn button of the client, and the bots respawn as soon as they
can.

A player who dies sees the world slow down for three seconds while their body crumbles and the screen
darkens. The slow motion is on their screen alone, since the server and everyone else carry on at full speed
([Slow motion on a death](networking.md#slow-motion-on-a-death)). Under "carpe diem" the client says what
killed them, such as "You were slain by the Skeleton." The server makes that sentence (`World::CauseOf`,
`World::Hurt`) and sends it to that player as an event. It has the monster, the player of a guild at war,
the faction of a rival in Campus Martius, where names stay hidden, the corruption, or burning for fire and
lava.

Levels and health are public. The experience of a player goes to them alone, as the progress into the level
and the cost of the next, in the message with their id after the world, or with all parts over UDP.
Going up a level fills health to the new maximum, and [gold goes up around the player](figures.md#celebrations).

| Per level (`server/world/levels.cc`) | Formula |
|---|---|
| Experience from level n to n + 1 | 100 n |
| Maximum health | 100 + 20 (level − 1), plus the health of worn items |
| Extra weapon and skill damage | 5 (level − 1) |

A character who reaches level $n$ has earned the cost of the levels before it.

$$
E(n) = \sum_{i=1}^{n-1} 100\, i = 50\, n\, (n - 1)
$$

Level 10 takes 4,500 experience in all, and level 20 takes 19,000.

Experience and health are saved with the position (see [Saving players](saving.md)). A player who
left dead comes back as a respawn would bring them, in the middle at full health, and one saved
before health was kept joins at full health.

## Corrupted ground

Patches of corrupted ground come up in the open country, stay a few minutes and go away again. A
player who stands on one loses a share of their health per second, which stops with the next step off
it. The server decides where they are (`Blights`, `server/world/blights.h`), per copy of a land and
with the random generator of the world.

```
  rests_s ----> rises_s ------> stays_s ------> rises_s ----> gone
  no patch      grown 0 to 1    grown 1         grown 1 to 0
```

The `grounds` of `data/corruption.txtpb` hold these numbers per group of lands. The Crypt has none.

| Field | Meadows, Ashlands, Candlemere | Meaning |
|---|---|---|
| `most` | 2 | patches at once in a copy of the land |
| `radius` | 5.5 to 7 m | from the middle to the furthest that the edge can be |
| `rests_s` | 60 to 240 s | the wait before the next one, while fewer than `most` are up |
| `rises_s` | 9 s | to the full size, and back |
| `stays_s` | 120 to 300 s | at the full size |
| `clear` | town 14 m, roads 3 m, gates 14 m, buildings 6 m, spawns 11 m | the distance that the edge keeps, where `gates` counts for the middle of the land and NPCs as well, and `town` for the crossing |
| `near_roads` | 45 m | the furthest that the edge is from a road, or 0 for anywhere |
| `hurts`, `hurts_ms` | 0.07, 1000 ms | the share of a player's maximum health that it takes, and how often |
| `fog` | 0.35 | the chance of loose cubes over a patch, on one patch of a land at a time |

- `Blights::Fits` tries one random place per tick until one fits. It has to be walkable and
  fairly level, to lie at least 0.6 m above the water over the whole width, which keeps patches away
  from swimmers, and to keep the distances above from what stands in the land and from other patches.
- `StrengthAt` (`common/terrain/blight.h`) gives the outline of a patch from the id. A patch creeps in
  from one side, wide and full where it is oldest and narrower with deep bays where it is youngest. The
  server hurts by it and the client draws by it, which makes the ground that hurts the ground that
  shows.
- `World::Sicken` takes the health. The first loss comes `hurts_ms` after the player steps on it,
  which leaves a second for walking across an edge, and a player on the floor of a building is out of
  reach.
- Paths go round a patch where they can, and round a town's campfires, which burn who walks into them
  (`World::WayTo`). `Paths::Route` takes circles to shun, in which a step costs eight times as much (`kShunned`), as
  the paths of a land are shared by the copies while the patches are not. A player who walks with the keys goes where
  they like.
- `World.blights` lists the patches of the land once a second, with the place and the radius in
  centimeters and `grown` in percent. A client drops a patch that it hasn't heard of for three seconds.
- The bots step out of a patch before they do anything else (`StepOut`, `tools/bot/wander.h`).
