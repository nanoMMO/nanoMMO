# Quests

Quest givers are NPCs who ask for kills of one monster kind, for a talk with a few people, or for a walk to a few
places. Quests are entries in `data/quests.txtpb`, with a name, the NPC kind of the giver, what they say, the
goal, and the experience, aurei and prizes (see [The quests file](#the-quests-file)). A new quest of these sorts
needs no code.

| Quest | Giver | Asks for | Gives |
|---|---|---|---|
| New in Kindlewick | The storyteller, Meadows, from the start | The storyteller, then the guard, the healer and the merchant | 100 experience, 50 aurei |
| Webs by the Road | The guard, Meadows | 3 Spiders past the gate | 150 experience, 2 Health Potions |
| Ash and Bone | The ash warden, Ashlands | 5 Ash Skeletons | 400 experience, the Ash Shield |
| Rest for the Crypt | The healers, Meadows and Ashlands | 4 Crypt Skeletons | 600 experience, 3 Health Potions |

## The main story

Thirteen quests tell the story of the corruption ([Story](story.md)), from a furrow in the Meadows to a pane of black
glass in the Ashlands and back to the grass where Wenfold was. Each `sets` a flag that the next one `needs`, and the
giver of the next quest gets the `!` as the one before is turned in. The first ten take a new character to about
level 7.

| Quest | Giver | Asks for | Gives |
|---|---|---|---|
| The Field beyond the Lake | The farmer, Meadows | A look at the furrow | 150 experience, 20 aurei |
| Two Squares | The farmer, Meadows | The guard and the healer | 200 experience, 20 aurei |
| What Walks in Circles | The guard, Meadows | 4 Grove Stags | 300 experience, 2 Health Potions |
| Cold Burns | The healer, Meadows | The pasture and the road into the southern wood | 300 experience, 3 Health Potions |
| The Road to Wenfold | The storyteller, Meadows | The mill bridge and the crossroads, where the [cinematic](cinematics.md) Wenfold plays | 350 experience, 40 aurei |
| Names for the Houses | The storyteller, Meadows | The merchant, the trainer and the farmer | 300 experience, 50 aurei |
| Two Copies | The librarian, Candlemere | 3 Sleepless Scholars | 500 experience, 80 aurei |
| Beetles on the Trail | The ash warden, Ashlands | 5 Magma Beetles | 500 experience, 80 aurei |
| Marks in the Ash | The ash warden, Ashlands | Both marks on the trail | 500 experience, 2 Greater Health Potions |
| The Standing Glass | The ash warden, Ashlands | The glass, where the cinematic The Standing Glass plays | 1,200 experience, 250 aurei, the Night Cloak |
| Forty Stops | The storyteller, Meadows | The first and the eleventh stop of the [bread carrier](npcs.md#rounds), where the cinematic The Green Door plays | 700 experience, 100 aurei |
| Two Dozen Candles | The villager, Meadows | The merchant, the trainer and the farmer | 900 experience, 120 aurei |
| The Baker of Wenfold | The storyteller, Meadows | The villager | 1,000 experience, 150 aurei, 3 Greater Health Potions |

The `lines` of the storyteller and the librarian say which land to go to next, while the player has the flag of
one quest and lacks that of the next.

![The hills of the Ashlands drawn in thin lines around a character in front of a leaning pane of black glass](screens/story-glass.webp)

## The heralds' quests

After Two Squares, each of the three heralds has a quest about the Fault, and a character does one of them. It sets a
flag that the other two have in their `unless`, whichever faction the character is sworn to.

| Quest | Giver | Asks for | Sets |
|---|---|---|---|
| The Night Watch | The Herald of Concordia | The four gates of the town | `stood_with_concordia` |
| Still There in the Morning | The Herald of Fortuna | 5 Tusked Boars | `stood_with_fortuna` |
| Torches in the Pasture | The Herald of Victoria | 5 Wildcats | `stood_with_victoria` |

All three give 700 experience and 150 aurei.

## Taking and turning in

An NPC with a quest for the player has a scroll over the head, of parchment on gilt rods, which glows.

| Quest | Scroll | On the maps and the compass |
|---|---|---|
| To take | Rolled up, with two gilt bands around it and a red ribbon under a wax seal | `!` |
| To turn in | Unrolled between two rods, with a red `?` on both sides | `?` |

- The scrolls are two meshes in the world (`QuestScrolls`, `client/figures/quest_scrolls.h`), which houses hide and
  which cast a shadow. They are drawn up to 80 m away (`kScrollsFar`), with light of 0.27 (`kOwnLight`) that keeps
  them readable at night. One that is less than 2.6 m from the camera shrinks with the glow, and is gone at 1.1 m
  (`ScrollsInView`), which keeps it from filling the picture.
- Their shapes come from code (`client/figures/scroll_models.cc`). A rolled up scroll is a sheet that winds 2.6 times
  around the rod, drawn in by 30% under the ribbon. The gold, the parchment and the wax have their light in their
  colors, by how far a surface faces up.
- The glow is a `Halo` (`client/scenery/flames.h`), two soft sheets behind the scroll that follow the length to 0.5 m
  past it, with seven motes that rise out of it. The strength changes by 12% over 3.7 s.
- A scroll keeps the direction the NPC stands in. The NPC turns to a player it talks to, and the scroll stays
  (`Figure::bearing`).
- It hangs 0.78 m over the head (`kOverHead`), which leaves room for the name, and moves up and down by 2 cm. A star
  runs along it once in 4.2 s.

A click on the NPC opens the quests. An NPC left to meet has a speech bubble in place of the scroll, over the head, on
the minimap, on the map with the name, and on the compass. Quests in progress are tracked under the minimap, with kill
counts, with the people left to meet and where they stand, or with the places left to visit, and T opens the Quests tab
of the menu (`QuestLog`, `client/ui/quest_window.h`).

![Two townspeople in Kindlewick with a scroll over each of them, one rolled up under a wax seal and one open with a question mark, both in a golden glow](screens/quest-scrolls.webp)

![The guard offers a quest, with the goal, the experience and the prize](screens/quest-offer.webp)

- The window of an NPC lists the quests to turn in first, then the ones to take and those in progress
  (`QuestsInOrder`, `client/ui/quest_window.h`). Quests that the player can't take yet are left out, and the finished
  ones are on the Quests page of the menu. Once all quests of an NPC without `lines` are done, they repeat the
  `thanks` of the last one.
- With a quest to turn in, the window starts with the `thanks`, and the `lines` of the NPC wait until it is turned in
  (`SaidFirst`).
- The window closes after the player has taken a quest or turned one in, unless another quest waits for an answer or the
  NPC has new `lines` to say.
- The client sends `Input`'s `take` or `turn_in` once, with the NPC id and the quest id. The world
  checks that the NPC is of the kind of the giver, in the same land and within talking reach, and
  that the quest can be taken or turned in, or says why not in a chat line from nobody.
- A click on an NPC left to meet opens `TalkWindow` (`client/ui/talk_window.h`) on what it says, a
  page at a time, turned with the button or F. The client sends `Input`'s `hear` once, with the NPC id
  and the quest id, as the last page shows. `Quests::Hear` checks reach, that the player is on the quest and that the person is
  in the current stage, counts each person once, and sends a chat line of progress. The last page
  also leads to the quests, wares or stories of the NPC.
- A character has the quests with `starts` from the first login, or from the next one if it is older
  than the quest ([Starting quests](#starting-quests)).
- Giving up sends `Input`'s `give_up` with the quest id, once, and needs no NPC near. The world
  removes the quest and the progress in it (`Quests::GiveUp`), and the giver shows a `!` again. Taking it again
  starts from zero. A quest the player isn't on is refused, and one turned in stays done.
- A kill counts for each quest in progress that asks for that kind, up to the count, with a chat line
  of progress, the last naming who to go back to. The killing blow counts, as for experience and
  loot.
- Turning in gives the experience, which heals at a new level as a kill does, and the aurei and prizes
  into the bag, rolled as loot is. They go into a copy of the bag first, which means a bag without room for
  all of them gets none and the quest waits. A quest turned in is done and can't be taken again, and a wave of gold
  goes out [around the NPC](figures.md#celebrations).
- A flag is a short name set on a player. Turning a quest in sets the flags in `sets`, and a
  giver gives a quest to a player with the flags in `needs` and none of those in `unless`,
  which `Quests::Take` checks, while the client follows the same rule for the `!` and the quest
  window. An NPC's `lines` show over the quests by that rule too (`Meets`,
  `common/content/quests.h`).
- Turning a quest in also closes the quests in progress that have one of those flags in their `unless`
  (`Quests::Close`). The world removes them with their progress, and a chat line names each of them.
- Quests go to their player alone, over TCP, as `World`'s `quests`, those in progress with their
  progress, those done and the player's flags, on joining and when they change, which moves them to
  their next revision.
- They are saved with the rest of the player (see [Saving players](saving.md)).
- A quest can start a scene in place of the game as it is taken, as the goal is reached or as it is turned
  in ([Cinematics](cinematics.md)).

## People to meet

| Field of `meet` | Holds |
|---|---|
| `npc` | The NPC kind to meet, once per quest |
| `text` | What they say, a page per entry of up to 300 bytes (`kMostPage`), which fits the talk window of a phone |
| `stage` | From 0. The people of a stage can be met in either order, once all those of the lower stages have been met |

The tracker shows a person with the place they stand at, as in "Guard, by the road to the gate". The
place is the `where` of the NPC's spawn ([NPCs](npcs.md#the-schema)), beside the position, which
keeps the two together when an NPC moves. The marks in the world, on the maps and on the compass
follow the NPCs that the server sends.

The progress of a player is a mask with a bit per person, by the index in `meet`, saved in the
number that counts the kills of other quests. Entries are therefore appended and stay in order once
players have the quest. `Waiting` (`common/content/quests.h`) gives the people left in the current
stage, for the server, the client and the bots.

## Places to visit

| Field of `visit` | Holds |
|---|---|
| `land` | The name of the land that the place is in |
| `x`, `z` | Meters from the center of the land |
| `radius` | Meters from there at which it counts as visited, 6 if unset |
| `where` | What the tracker and the quest page call it, as in "The mill bridge" |

`Quests::Arrive` compares the living players with the places of their quests once per tick, on the position
that the world has for them. A visit needs no request from the client. Places count in the order that a
player reaches them, on foot, on a mount or in the air, and the progress is a mask with a bit per
place, as for people.

Camps of monsters keep 19 m from these places (`HomesIn`, `server/world/monsters.h`), past the sight and the wander of
the monsters in them. A fixed home near one fails the test `Monsters.LeavePlayersAloneWhereQuestsSendThem`.

A folded map marks the places left in the player's land on the minimap, on the map and on the compass
(`PlacesToVisit`, `client/ui/quest_window.h`). The tracker names a place in another land with that land.

![The page of a quest with one of the two places ticked, beside the map with a folded map at the other one](screens/visit-quest.webp)

## Monsters to kill

The Map shows where the monsters of a quest live as rings in ochre with claws in them, until the quest has all the kills.
The compass and the rim of the minimap point at the closest ring, and leave it out while the player is in one. In a land
where the monster doesn't live, the tracker names the one where it does.

![The Map of the Meadows with the haunts of the spiders around Kindlewick](screens/map-haunts.webp)

With the kills done, the tracker says who to go back to, and in which land from another one.

- `HomesIn` (`server/world/monsters.h`) gives the homes of all monsters in a land. They follow from the content and the
  seed of the terrain, which the client has as well, and need no message from the server. It takes about a millisecond
  on an Apple M4 Pro.
- `Haunts` (`client/ui/haunts.h`) keeps the homes of the land that the player is in, and puts those of a kind within 12 m
  of one another into one ring. The radius reaches the farthest home and the `wander` of the kind past it.
- `ClosestHaunt` (`client/ui/looks/chart.h`) goes by the distance to the edge of a ring.

## Starting quests

A character gets a quest with `starts` as it enters the world (`Quests::GiveStarting`), whether it is
new or was made before the quest existed. The world then sets the flag `offered_<id>` on the player.
A player who gives the quest up keeps the flag, and gets the quest again from the giver when they
ask. Flags are saved with the quests, and a server from before this feature saves flags it doesn't
know as they came, along with the progress, which spares the database a migration.

## The quests file

The quests are in `data/quests.txtpb`.

??? note "common/content/quests.proto"

    ```protobuf
    --8<-- "common/content/quests.proto"
    ```

| Field | Holds |
|---|---|
| `id` | From 1, kept for good, as the progress of players is saved by it |
| `name`, `text` | The English name and what the giver says, translated as `quest <id>` ([Translations](translations.md)) |
| `giver` | The NPC kind that gives it and takes it back once it is done |
| `land` | The land of the giver and of the people to meet, for kinds that stand in several lands. Without it, the quest is given in all of them |
| `starts` | Whether characters have it from the start, once each ([Starting quests](#starting-quests)) |
| `kill` | The `monster` kind it asks for, and how many (`count`) |
| `meet` | The people it asks for in place of `kill`, up to 32 ([People to meet](#people-to-meet)) |
| `visit` | The places it asks for in place of `kill`, up to 32 ([Places to visit](#places-to-visit)) |
| `thanks` | What the giver says once the goal is reached, where `text` shows without it |
| `experience`, `gold`, `prizes` | What a player gets for it, with each prize an `item` and a `count` |
| `sets` | Flags, short names, which turning it in sets on the player |
| `needs`, `unless` | The flags a player has to have for the giver to give it, and those they mustn't have |

??? note "data/quests.txtpb"

    ```protobuf
    --8<-- "data/quests.txtpb"
    ```

### Checks

A quest has a giver, asks for one of kills, people and places, and gives a positive count of each prize
(`common/content/quests.cc`). It asks for each person once, with at least one page of text, and the places have a land and
a `where`. Across files, the giver and the people are in the NPCs file and stand in the quest's land, the spawns of the
people have a `where`, the places are in lands of the world file, the monster is in the monsters file and the prizes are in the items file. The
content graph also reports a quest with a person or a land out of reach of a new player
([Content](content.md)).

The file goes into the content hash in full, which makes a change to it a client rebuild
([Content](content.md#client-hash)).
