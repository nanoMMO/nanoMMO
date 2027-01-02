# NPCs

Kinds of NPC, and where each NPC stands, are in `data/npcs.txtpb` (see [Content](content.md)).
NPCs stand near the middle of their land, where players start. The server leaves out an NPC whose
ground isn't walkable, which another world seed can cause.

| Id | Kind | Stands in | Does |
|---|---|---|---|
| 1 | Guard | Meadows, beside the road to the gate | gives quests ([Quests](quests.md)), and is met in the first one |
| 2 | Merchant | Meadows, behind the market stall, and Ashlands | sells each item of the game ([The Merchant](#the-merchant)) |
| 3 | Healer | Meadows and Ashlands | gives quests |
| 4 | Ash Warden | Ashlands | gives quests |
| 5 | Storyteller | Meadows, by the bookshop, and Ashlands | tells stories ([The storyteller](ai/storyteller.md)), and in the Meadows gives the quest that characters start with |
| 6 | Trainer | Meadows and Ashlands, a few steps from the start | teaches skills ([Learning skills](skills.md#learning-skills)) |
| 7–9 | Herald of Concordia, Fortuna, Victoria | Meadows, round the open watchtower at the north-west of the town | swears players to a faction and sends the members of that faction to Campus Martius while it's open ([Factions](factions.md#factions)) |
| 10 | Gate Guard | Meadows, two just outside each of the town's four ways in | keeps the gate, with a line to say |
| 11 | Librarian | Candlemere, in the library | gives a quest of the main story |
| 13 | Marmalade | Meadows, round the square and the small one to the south-west | strolls, sits, washes and naps, as an orange cat, and takes [petting](#petting-an-animal) |
| 14 | Farmer | Meadows, on the way to the east gate | is Osric Penn of [the story](story.md), gives the first quests of [the main story](quests.md#the-main-story), and speaks in the first [cinematic](cinematics.md) |
| 15 | Villager | Meadows, in the grass past the crossroads | is Maud Tilling of the story, and gives a quest of the main story |
| 16 | Bread Carrier | Meadows, from the north gate to the grass past the crossroads | is a clockwork figure that stops forty times where the houses of Wenfold were, and holds out a loaf |

Campus Martius has no NPCs. The client draws an NPC name in green under the pointer, or always with
NPCs on in the settings, and the mark of a quest for you either way. What an NPC says when a quest asks
players to meet it is in the quest's `meet` ([People to meet](quests.md#people-to-meet)).

## The schema

??? note "common/content/npcs.proto"

    ```protobuf
    --8<-- "common/content/npcs.proto"
    ```

| Part | Read by | Holds |
|---|---|---|
| `id`, `name` | both | An id from 1, kept for good, and the English name, translated as `npc <id>` ([Translations](translations.md)) |
| `talks` | both | Whether it is a storyteller, which players can ask for a story on a server that [has them on](ai/storyteller.md#turning-it-on) |
| `teaches` | both | The skills it teaches, by id, which makes it a trainer |
| `sells` | both | The items it sells, by id, with the `price` of one in aurei, which makes it a merchant |
| `lines` | client | What it says over the quests, a `text` per line, translated as `npc <id>`, which shows to a player with the flags in `needs` and none of those in `unless` |
| `look` | client | Skin, hair colour, hair by the place in the figures file, the item in the main hand (`weapon`), the items it is `wearing`, and the `color` of what is dyed. An animal or a clockwork figure has a `body` of the monsters file and a `height` in meters instead, with an optional `girth`. `build`, `eyes`, `eye_lines` and `mouth` pick a face and a build by their place in the rig and figures files, which otherwise follow from the NPC's id |

The file also holds `spawns`, each NPC by kind and land, `x` metres east and `z` metres south of
the middle of the land, facing `yaw` radians, on a `storey` of the land's
[castle](castles.md) if it isn't on the ground. A spawn's `where` names the landmark beside it for the
quest tracker, such as "by the bookshop", and changes with the position when the NPC moves to
another one.

## Clothes by trade

A player should know who an NPC is from across the square, before the name shows. Each trade therefore has a
silhouette and two or three colors, in place of one shirt in different dyes.

| Kind | Wears | Told by |
|---|---|---|
| Merchant | Feathered Hat, Shopkeeper's Apron | A wide brim, and a brown apron to the knees |
| Healer | Healer's Robe | A cream robe to the ankles, with a green cape and sash |
| Storyteller | Storyteller's Gown | An open purple gown with wide sleeves |
| Librarian | Scholar's Gown and Cap | The same gown in blue, with a flat cap |
| Steward | Steward's Doublet | A quilted wine-red doublet |
| Heralds | The [uniform](factions.md#campus-martius) of their faction, with the cloak | The colors of the faction |
| Trainer, Ash Warden | Riveted Jerkin over mail or leather | A fighter in leather, without a cloak or with one |
| Farmer | Straw Hat, Linen Shirt | A yellow brim |
| Villager | Wool Smock | A blue skirt with a pinafore |

- The clothes are items 79 to 87 in `data/items.txtpb`. Players get them from the [Merchant](#the-merchant) alone, since
  monsters don't drop them.
- The long ones are shells whose rings follow the thighs and the shins (`with` and `split` of a `Ring`), which
  opens a robe with each step.
- The centers of a shell's rings set the direction it stands in, and rings lie across it. A slant between two
  that are close together tips the whole ring, which is why the crown of the cap has a slope from `tilt`.

## The Merchant

The Merchant sells all items of `data/items.txtpb`, in the Meadows and in the Ashlands. What monsters drop, what
players craft and what they fish or harvest can therefore be bought too, at a price that makes the shop the slow way to
a good weapon. A Spider leaves 1 to 4 aurei, while a Greatsword costs 600.

A ware is a line in the kind of the NPC, such as `sells { item: 31 price: 150 }` for the Kitten. A new item needs one, and the
test `Content.SellsEachItem` fails without it.

![The Merchant behind the stall with a customer, and the window with the tabs, on the weapons](screens/merchant.webp)

| Tab | Items | Prices in aurei |
|---|---|---|
| Weapons | with a `weapon`, or worn in the off hand | 40 for a Sword to 600 for the Greatsword |
| Armor | worn, with `modifiers` | 40 for a Leather Cap to 500 for the Steel Breastplate |
| Clothes | worn, without `modifiers`, cloaks and uniforms among them | 15 for Plain Shoes to 400 for the Night Cloak |
| Pets and mounts | of the pet slot or the mount slot | 150 for the Kitten to 2,400 for the Griffin |
| Supplies | with a `use`, a `rod` or a `tool` | 4 for a Minor Health Potion to 150 for the Quartz Pickaxe |
| Materials | the rest, which are bones, crystals, plants and fish | 2 for a Bone to 60 for the Golden Eel |

- `CounterOf` (`client/ui/merchant_window.cc`) sorts an item by the entry in the items file, which puts a new one in
  the right tab without a change to the code. A merchant with one kind of ware has no tabs.
- What stacks can be bought 1, 5 or 10 at a time. `Input.buy` has the NPC, the item and the `count`, and
  `Townsfolk::Buy` takes at most a stack of it for one.
- The server looks up the price, and checks that the player is within talking reach, has the aurei and has room for all
  of it. It then changes a copy of the bag that replaces the old one, which gives a player all of a purchase or leaves
  the bag as it was. A refusal comes as a chat line.
- The Buy button is gray when the aurei or the room are short, and the tooltip says which.
- `scripts/shop.py` holds the prices of the website shop to those of the Merchant.
- The clothes of a faction dress a player in all lands. In Campus Martius the client shows each player in the uniform
  of the faction they swore to ([Factions](factions.md#campus-martius)).

## An example

The Trainer teaches skills, by their ids in the skills file, and wears the Riveted Jerkin, the Mail Leggings
and the Black Leather Boots (items 43, 44 and 42) with the Sword in hand.

```protobuf
--8<-- "data/npcs.txtpb:trainer"
```

In the Meadows, the NPCs stand round the square, up to 22 meters from the point south of the
fountain where players start. The merchant stands behind the market stall, facing over the counter,
the guard where the eastern street leaves the square, which is the way to the gates, the healer by
the apothecary, the trainer by the armory, the storyteller by the bookshop and the heralds by their
hall. The gate guards stand 1.5 m outside the wall, beside the posts 4 m either side of each way in,
facing out along the road. A spawn with a `way` stands by where the wall crosses that way, which a
world's seed moves, with `x` across the way to the right looking out, `z` out from the wall and a
`yaw` of 0 facing out (`PlaceOf` in `server/world/npcs.cc`). The content check leaves those out of
the check for buildings, and the server leaves one out where the ground there isn't walkable, as it does
other NPCs.

```protobuf
--8<-- "data/npcs.txtpb:meadows"
```

## Rounds

A spawn with a `route` walks from the starting place through the `stops` and back, again and again. Stops are in
meters from the place of the NPC, along the same axes as the `x` and `z`, which keeps a route in shape
when the NPC moves to another place and turns it with the gate for a spawn with a `way`.

| Field | Unit | Default | Sets |
|---|---|---|---|
| `route.rest_ms` | ms | 0 | How long the NPC stands at the starting place between two rounds |
| `route.pace` | m/s | 1.4 | The speed |
| `stops.rest_ms` | ms | 0 | How long it stands at the stop, where 0 makes the stop a turn on the way |
| `stops.yaw` | rad | the way it came | Which way it looks while it stands there |

A rest lasts up to half as long again, by chance, which keeps the guards of two gates out of step.
`RoundOf` (`server/world/strolls.h`) finds the way between the stops once, as the server spawns the NPC,
with the same path finding as the monsters' ([Paths](algorithms.md)), and a tick then moves the NPC
along straight legs. The world's seed places the trees and stones, which means that one can stand on a stop. The
NPC then stops at the nearest free place that a path reaches, up to 2 m away. When there is none, as for a stop in deep
water, the NPC stays in place, and the server logs a warning.

```
         rest is over               corner with a rest
stands ---------------> walks ----------------------> stands
   \                        /
    +- Townsfolk::Attend() -+
    v
faces the player, until 4 s after the last input or the player is 6 m away
```

`Input.talks_to` names the NPC whose window a player has open. The NPC stops, turns to the player and
goes on 4 s after the last such input (`Townsfolk::kStays`), or once the player is more than 2 m past
talking reach. The first of several players keeps it.

| NPC | Round |
|---|---|
| Guard, Meadows | the road from the square to the eastern gate and back, 50 m |
| Storyteller, Meadows | from the bookshop to the fountain and the fir |
| Marmalade, Meadows | the square, the lane and the small square, at 0.5 m/s with long rests |
| One of the two guards at each gate, Meadows and Candlemere | 8 m along the wall and back |
| Ash Warden, Ashlands | the camp, 60 m |
| Steward, Candlemere | the hall, beside the tables |
| Librarian, Candlemere | the library, along the reading desks |
| Bread Carrier, Meadows | from the north gate past the crossroads, with 40 stops of 2.6 s or longer on both sides of two lanes |

The Bread Carrier has the body `bread carrier` in `data/monsters.txtpb`, which is on the players' rig and has separate
`idles`. The one that is `first` plays at each stop and holds out the loaf in the right hand.

![The bread carrier, a clockwork figure in a smock with a basket of bread on the back, holds out a loaf in a meadow by a wooden bridge](screens/story/bread-carrier.webp)

## Petting an animal

An NPC with a `body` on another rig than the players' is an animal, which players pet (`IsAnimal`,
`common/content/content.h`).

- A click on it from within 4 m (`kTalkReach`) walks the player to 0.8 m from it (`App::WalkToAnimal`) and
  sends the `/pet` emote there. The inputs on the way name the animal in `talks_to`, which stops it and
  turns it to the player.
- `World::Emote` gives the emote to the nearest animal within 1.3 m (`kStrokeReach`,
  `Townsfolk::AnimalBeside`) before the player's worn pet, and takes it from a player without a pet too. It
  turns the player to the animal, and players nearby read "alice pets Marmalade."
- Clients find the animal with the same reach (`PettedBy`, `client/figures/animator.cc`). It plays the
  `PETTED` idle of the rig under the hand, with the hearts that [a pet](pets-and-mounts.md#pets) sends up, and
  the player's pet stays in place.

![A player kneels beside Marmalade, a round orange cat, with hearts rising over it](screens/town-cat-petted.webp)

`girth` widens the trunk of an animal, as a multiple of the body's from 1 to 2.5. `Fattened`
(`client/figures/figures.cc`) scales the parts on the hips and the spine by it, the neck and the thighs by
a share, and hangs half of the added radius under the belly. Marmalade has a girth of 1.55.

## Checks

A route has stops, each within 60 m of the place and outside the buildings (`CheckRoutes` in
`common/content/content.cc`). The way between them depends on the seed of the world. The server finds
it on spawn, and an NPC with a stop that no path reaches stays in place, with a line in the log.
The test `RoundOf.ReachesTheStopsOfTheGamesRoutes` walks the routes of the content folder in worlds of
three seeds.

A kind has a skin (`the <name> has no skin`, `common/content/npcs.cc`), or a body with a height and
a girth from 1 to 2.5, and each spawn names a kind and a land that exist. Across files, a kind's body is in the monsters file, the hair in the figures file, what it wears and holds in
the items file, what it teaches in the skills file, and what it sells in the items file at a price
above 0 ([Content](content.md#reading-and-checking)).
Kinds go into the content hash with their names, `talks`, looks, `teaches`, `sells` and `lines`, which makes
a change to them a client rebuild. The `girth` stays out of it.

## On the server and the client

An NPC is a small `Npc` in each land's `World`, with ids apart from the monsters', and has no health,
level, experience or AI. NPCs aren't saved, since the content restores them each time a server
starts.

- Players get the NPCs near them as they get players and monsters
  ([What each player gets](networking.md#what-each-player-gets)). The server sorts the NPCs into their
  interest cells as it spawns them, and again in a tick in which one walks into another cell.
- They go out by kind once a second, in one world message out of 20, and one alone at once when it sets
  off, turns or stops (`Npc::news`).
- The entry of an NPC that walks has the corner it goes to, as an offset, and the milliseconds until it
  is there. `Strolls` (`client/net/strolls.h`) moves it along that line and eases out the gap to the
  next entry, and `Animator` gives it the walk at the speed of the leg.
- An NPC stands with the idles of the kind ([Idles](characters.md#idles)), which fade out while it
  listens to a player. The head turns ahead of the body.
- The client keeps an NPC for 3 s after the world it last came in (`kNpcTimeout`,
  `common/protocol/parts.h`), which covers one or two lost UDP datagrams. It drops NPCs gone for
  longer, such as when you walk away, and a new land starts empty.
- The client draws NPCs as people, on the players' characters, in what their kind wears and with
  a separate skin and hair ([Characters](figures.md#characters)), and picks one by a box around
  where a person stands. An NPC with a `body` gets it from the monsters file, with the walk and the
  idles of the rig (`Renderer::LooksFor`).

Sent by kind, the Meadows' four NPCs took 74 bytes per world message, half of what their names and
looks took. An NPC that walks takes up to 10 bytes more, for the corner and the time.
