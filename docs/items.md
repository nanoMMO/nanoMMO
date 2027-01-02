# Items

Players carry items in a bag, wear them in nine slots and use them up as potions.

| Inventory | |
|---|---|
| Bag | 36 slots |
| Worn | Main hand, off hand, head, back, body, legs, feet, pet, mount |
| Starting kit (`starting` in the items file) | Sword in hand, Plain Jacket, Cloth Trousers and Plain Shoes worn, 3 Health Potions in the bag |
| Aurei | Up to a billion (`Inventory::kMostGold`) |
| Health Potion | Heals 40, one per 10 s |
| Minor Health Potion | Heals 20, one per 5 s, twenty to a slot |
| Greater Health Potion | Heals 100, one per 20 s |
| Strength Potion | Adds 10 damage for 60 s, one per 120 s |

The coin of all lands is the aureus, and several are aurei. The code, the messages and the tables of the database
call the coins `gold`.

The kit is given once, which means a gate or an emptied bag gives no second one, and players from
before the clothes have none.

Worn items add their damage to the blows the player lands, with a weapon or a skill, their health to the
maximum, and their armour off monster blows, down to one. The Sabre adds 5% to the chance of a [critical
hit](combat.md). The weapon in the main hand is the one swung. A second weapon can be worn in the off
hand, where it adds half the damage it has, rounded down, to the blows as worn items add theirs, which takes a
quick Strike with two Swords from 8 to 12 at the first level. A [two-handed weapon](#two-handed-weapons)
leaves the off hand empty and has more damage for it. A potion with `modifiers` adds them the same way
for the time in `lasts_ms`. The server sums it all when worn items change and when a potion starts or runs out.
Some items roll modifiers as they're made, such as the damage of an Ash Blade, which stay with that
item.

## Two-handed weapons

An item with `two_handed` in `equip` is worn in the main hand and takes the off hand as well.

| Weapon | Damage | Reach | Swing |
|---|---|---|---|
| Greatsword | 38 | 2.6 m | 2.6 s |
| Halberd | 36 | 2.8 m | 2.6 s |
| Crystal Staff | 25 | 2 m | 2 s |
| Wooden Maul | 24 | 2 m | 2.4 s |

- Putting one on sends what is in the off hand to the bag, and putting something in the off hand sends the
  two-handed weapon there (`Inventory::Move`). The move is refused when the bag has no slot for it.
- The empty slot of the off hand shows the weapon faded, and the tooltip says that it takes both hands.
- The Wooden Maul costs 45 aurei at the [Merchant](npcs.md#the-merchant), which makes it the cheapest way to the
  skills for two hands.
- The other weapons are one-handed and go with a shield or a second weapon, the Spear among them.
- Two skills work with a two-handed weapon alone, and two with a weapon in each hand
  ([Weapons that a skill takes](skills.md#weapons-that-a-skill-takes)).
- A character saved with a shield or a second weapon beside one of the four has it moved to the bag on joining
  (`Inventory::FreeOffHand`). It stays worn until the bag has a slot for it.
- The left hand holds the weapon at the `second_grip` of the look ([Weapons](figures.md#weapons)).

## Armor

Armor is worn on the head, the body, the legs and the feet. The pieces of a set can be mixed with
those of another. The [Merchant](npcs.md#the-merchant) sells all of them, and the table names the other ways to
get one.

| Piece | Slot | Armour | Health | Comes from |
|---|---|---|---|---|
| Leather Cap | Head | 1 | | Spiders, Skeletons and others |
| Leather Tunic | Body | 1 | 10 | Spiders, Skeletons and others |
| Leather Boots | Feet | 1 | | Spiders, Skeletons and others, or [crafting](crafting.md) |
| Black Leather Coat | Body | 2 | 20 | The website shop, for the same 350 aurei |
| Black Leather Trousers | Legs | 1 | 5 | The website shop, for the same 180 aurei |
| Black Leather Boots | Feet | 1 | 5 | The website shop, for the same 150 aurei |
| Quilted Gambeson, in the color of the player | Body | 1 | 15 | [Crafting](crafting.md) |
| Riveted Jerkin | Body | 2 | 10 | Crypt Skeletons, or [crafting](crafting.md) |
| Mail Leggings | Legs | 1 | 5 | Crypt Skeletons, or [crafting](crafting.md) |
| Steel Breastplate | Body | 3 | 10 | The Living Armor of Candlemere and the Bone Colossus |
| Steel Leg Plates | Legs | 1 | 5 | The Living Armor |
| Steel Boots | Feet | 1 | 5 | The Living Armor |
| Steel Helm | Head | 1 | 5 | The Living Armor and the Bone Colossus |
| Black Hooded Jacket | Body | 1 | 25 | The website shop, for the same 350 aurei |
| Black Hood | Head | 1 | 5 | The website shop, for the same 120 aurei |
| Black Trousers | Legs | 1 | 5 | The website shop, for the same 180 aurei |
| Black Boots | Feet | 1 | 5 | The website shop, for the same 150 aurei |

- The Leather Boots add 2% and the Black Hooded Jacket 3% to the [dodge](combat.md#stats) of the player.
- The coat includes the bracers, the gloves, the belt and the pouch, and leaves the head free for a
  cap. The jerkin includes the mail of the sleeves and the skirt.
- A helm is worn in place of the hair (`covers_hair` in the items file), while a cap is worn over it.
- The hood of the jacket lies on the back as an open pouch, over a cloak, until a Black Hood is worn, which draws it
  up over the head with the hair pressed under it.
- The plates, sleeves and skirts are shells between rings on the joints of the wearer (see
  [Figures](figures.md#figures)), which widen with the build of the player.
- The client joins all pieces a player wears into one mesh, which is drawn at once.

![The Black Hood on the head and the hood of the jacket on the back, from five sides](screens/hoods.webp)

## Cloaks

A cloak is an item worn on the back, which hangs from the shoulders as cloth and adds nothing to a
fight. The Merchant and the website shop sell these four, and the Merchant the cloaks of the
uniforms too.

| Cloak | Length | Width | Stiffness | Lining | Trim | Price |
|---|---|---|---|---|---|---|
| Traveler's Cloak | 1.2 m | 0.6 m | 0.2 | brown | none | 80 aurei |
| Banner Cloak, in the color of the player | 1.28 m | 0.72 m | 0.4 | cream | gold | 200 aurei |
| Night Cloak | 1.36 m | 0.87 m | 0.8 | blue | silver | 400 aurei |
| Black Cloak | 1.32 m | 0.82 m | 0.5 | dark wine | charcoal | 300 aurei |

- The cloth is a grid of 9 by 11 points joined by links, moved by each client
  (`client/figures/cloaks.cc`). The top three rows are the mantle, which the body carries from the
  collar over the shoulders. The other points fall, blow with the wind of the weather and the speed of
  the player, and are pushed out of the body, out of the mount under it and off the ground.
- What is drawn is a finer grid of 37 by 23 points through those, 8 mm thick, with folds that deepen
  toward the hem. The inside has the color of the lining, and a band of 3.5 cm along the sides and the
  hem has the color of the trim.
- An emblem on the back is cut into pieces of 2.6 cm that lie 7 mm off the cloth and follow the folds
  (`SewnOn`). The cloaks of the [uniforms](factions.md#campus-martius) have one.
- The cloth is fitted to the build of the player and to the shoulders of what is worn under it, and
  stays behind the back, the arms and the legs in each pose.
- The 14 cloaks nearest to the camera move in each frame, in three steps when they are within 18 m.
  The next 20 move in each second frame and the rest in each third, in one step, and go along with
  their players in between. Past 60 m, or behind the camera, a cloak keeps one shape until it's near
  or in view again.

## The bag

I opens the bag, with what you wear at the left. The Character tab of the menu, on C, has both as
well, for as much of the bag as can be worn. The figure between them stands at rest and turns with a drag
(`FitFigure` in `client/ui/character_screen.h`). Dragging moves, stacks, swaps, wears or removes an item (Shift
for half a stack), with target slots lit green or red by the server rules (`server/world/inventory.h`, a
library both sides link) run on a copy of the bag. Dropping outside a window destroys after a
question, double-click uses, wears or removes, and right-click opens a menu. A weapon worn by a
double-click or the menu goes in the off hand while the main hand holds a one-handed one and the off hand is
free. The bag shows a move at once (`client/net/predicted_bag.h`) by applying it to a copy with
those rules, until the server bag comes back at a new revision, or for a second if it doesn't, as
after a refusal.

### On the server

- The client sends an item action in `Input`'s `item` once, and the world applies it with
  `server/world/inventory.h`, or refuses in a chat line from nobody.
- A player has ten item actions at once, then ten a second.
- Each change moves the bag to the next revision, which turns a check for a change into a comparison
  of numbers.
- The bag goes to the owner alone, over TCP, as `World`'s `inventory`, on joining and when the
  revision moves. Others see the item in the main hand once a second, as the weapon.
- An item taken out of the items file stays in bags, movable but not wearable or usable, which keeps
  a mistaken removal from destroying it.

## Potions

An item with `use` is used up by a double click in the bag, and waits for the `cooldown_ms` before the next one of that
kind. The server keeps the cooldowns (`Player::item_cooldowns`), and refuses a potion that is still cooling down, one
offered in a trade and a healing one at full health.

B drinks a healing potion without the bag, as do the slot beside the hotbar, LT with down on a gamepad and the disc
beyond the skills on a phone. The client asks for a drink (`ItemAction.drink`) and the server picks the potion in
`Bags::Drink`, since it knows which ones have cooled down.

![The slot of the potion beside the hotbar, with the key on a corner and the count of the potions left](screens/potion-slot.webp)

`PotionFor` (`server/world/inventory.h`) picks as in this table, where a player has one potion of each strength.

| Health missing | Potion | |
|---|---|---|
| 15 | Minor Health Potion, 20 | The smallest that gives all of it back |
| 35 | Health Potion, 40 | |
| 35, while the Health Potion cools down | Greater Health Potion, 100 | The Minor one would give back 20 of them |
| 250 | Greater Health Potion, 100 | The strongest, since none gives all of it back |

The slot shows the potion that suits the missing health, and a potion that is cooling down shows there too.

## Loot and aurei

A dead monster leaves items and aurei on the ground around it, by the `loot` (item, chance, count)
and `gold` of their kind in the monsters file, and the player who earned them picks them up. F takes
all of the player's drops within 2.5 m, and a click takes one, after a walk to it when it lies farther
off.

| Kind | Loot (chance, count) |
|---|---|
| Skeleton | Bone 0.6 (1–3), Health Potion 0.2, Minor Health Potion 0.2, Leather Cap 0.1, Leather Tunic 0.1, Leather Boots 0.1, Spear 0.05 |
| Ash Skeleton | Bone 0.6 (1–3), Health Potion 0.3, Strength Potion 0.1, Ash Blade 0.1, Ash Shield 0.1, Battle Axe 0.05, Sabre 0.05 |
| Crypt Skeleton | Bone 0.8 (2–4), Health Potion 0.5 (1–2), Greater Health Potion 0.1, Ash Blade 0.25, Ash Shield 0.25, War Hammer 0.05, Riveted Jerkin 0.05, Mail Leggings 0.05 |
| Bone Colossus | Bone 1 (3–6), Health Potion 0.8 (1–3), Greater Health Potion 0.5 (1–2), Strength Potion 0.3, Ash Blade 0.5, Ash Shield 0.5, Leather Tunic 0.3, Leather Boots 0.3, Greatsword 0.05, Halberd 0.05, Steel Breastplate 0.05, Steel Helm 0.05 |
| Spider | Bone 0.6 (1–3), Minor Health Potion 0.3, Leather Cap 0.1, Leather Tunic 0.1, Leather Boots 0.1, Spear 0.05 |
| Living Armor | Bone 0.5 (1–3), Greater Health Potion 0.25, Ash Shield 0.15, Steel Breastplate 0.04, Steel Leg Plates 0.06, Steel Boots 0.06, Steel Helm 0.06 |
| Brood Mother | Bone 1 (2–5), Health Potion 0.8 (1–3), Greater Health Potion 0.5 (1–2), Strength Potion 0.3, Ash Blade 0.4, Ash Shield 0.4, Leather Cap 0.3, Crystal Staff 0.05, Crystal Sword 0.05, Morning Star 0.1 |

- Bones, crystals and herbs are what recipes are made from (see [Crafting](crafting.md)).
- Items that stack drop as a stack, the others one at a time, each with separate rolls, which makes
  two Ash Blades seldom alike, and a serial unique to it.
- A chat line names the drops at the kill. The world collects those lines as it steps and the server
  sends them after the tick.
- Aurei drop with all kills, take no slot and can be picked up with a full bag. They are `Inventory.gold`
  in the bag message, which makes a change to it a change to the bag, sent to the client and saved with
  it (see [Saving players](saving.md)).

| Rule of a drop | Value | Where |
|---|---|---|
| Whose it is | The player the roll was for, by their id | `Dropped::owner`, `server/world/drops.h` |
| Others may take it | 60 s after the kill | `kOwnersTime`, `common/protocol/drops.h` |
| It is gone | 3 minutes after the kill, or 5 minutes after a player dropped it from their bag | `kLootTime`, `kGroundTime` |
| Drops in a land | 500, where one more removes the oldest | `Drops::kMost` |
| Reach of a click | 4 m, on the same floor | `kTalkReach` |
| In water | It floats at the surface, up from a diver who drops it | `Bags::Drop` in `server/world/bags.cc`, `client/figures/lying_drops.cc` |
| Reach of the key | 3 m on the server, and 2.5 m in the client, which leaves room for a player who still runs | `kGatherReach`, `kPromptReach` |

- The client names a drop (`ItemAction.pick_up`) or asks for all in reach (`pick_up_all`), and
  `Bags::PickUp` and `Bags::PickUpAll` check that the drop still lies there, that the player is
  alive, near and on the same floor, that they earned it or the minute is over, and that the bag has room.
- An item without room stays where it lies, and the chat says that the bag is full and what was left
  behind. Of a stack, what fits is taken.
- The drops lie on a sunflower spiral around the monster, 0.55 m apart, at places that a player can
  walk to from it (`Bags::PlaceNear`), which keeps them out of walls and water and on the floor of a
  castle that the monster died on.
- What a player drops from their bag belongs to nobody, and others can take it once the bag without it
  is saved ([Saving players](saving.md#items-on-the-ground)).
- The rest of a kill, with the experience, the count for quests and the line for a boss, comes at the kill.
- [Networking](networking.md#drops) describes what clients hear about drops, and
  [Graphics](figures.md#drops-on-the-ground) how they are drawn.

## The items file

An item is an entry in `data/items.txtpb`, in protobuf text format, whose schema is
`common/content/items.proto`. It has parts and no type. The server reads the parts that change the
game (`weapon`, `use`, `equip`, `rolls`, `stack`, `rod`, `tool`), and the client reads the `look`, which makes an
item that combines existing parts a new entry without new code. The pictures of all items, drawn by
the client from this file, are in the [catalogue](https://nanommo.github.io/catalogue/).

??? note "common/content/items.proto"

    ```protobuf
    --8<-- "common/content/items.proto"
    ```

| Part | Read by | Holds |
|---|---|---|
| `id`, `name` | both | An id from 1, kept for good, and the English name, which `scripts/po.py` puts up for translation as `item <id>` ([Translations](translations.md)) |
| `stack` | both | How many fit in a bag slot, one when unset |
| `weapon` | server | Reach in metres, swing and hit times in milliseconds, damage |
| `equip` | both | The slot it is worn in, and `modifiers` of `STAT_DAMAGE`, `STAT_HEALTH`, `STAT_ARMOUR`, `STAT_CRITICAL`, `STAT_ACCURACY` or `STAT_DODGE` ([Combat rolls](combat.md#stats)) |
| `use` | server | What using one does (`heal`, and `modifiers` that last `lasts_ms`) and the `cooldown_ms` |
| `rolls` | server | Modifiers rolled from `min` to `max` as each one is made |
| `rod` | both | How far a fishing rod casts, the `reach` in metres, which the client reads to know a click on the water casts ([Fishing](crafting.md#fishing)) |
| `tool` | both | The `kind` of tool that it is, which a resource asks for by name, and the `speed`, by which the time of a harvest is divided ([Harvesting](crafting.md#harvesting)). A tool works from the bag too |
| `mount` | both | The body of a monster from the monsters file, the `height` in meters, how fast it walks and runs in m/s ([Mounts](pets-and-mounts.md#mounts)), and with `wings` how fast it flies `ahead`, `climb`s and `sink`s, and for how many seconds it `lasts` in the air ([Flying](pets-and-mounts.md#flying)) |
| `look` | client | How it is drawn, below |

The file also lists `starting`, the kit a new player gets, and `retired`, ids of removed items that
no item can take again, which keeps an old save from waking up as a new item.

## How an item looks

The model of an item comes from the first of these that the look has.

| Look | Drawn as | Code |
|---|---|---|
| `sword` | A sword forged in code, with the blade, guard, grip, `curve` and colours the message sets, and the first sword's shape for what it leaves out | `ForgeSword`, `client/figures/swords.cc` |
| `sword` with a `crystal` | A slender sword with a faceted crystal blade, smaller crystals round the foot and a hilt of roots, where `crystal {}` alone takes the Crystal Sword's shape and colors ([Crystal swords](figures.md#crystal-swords)) | `GrowSword`, `client/figures/crystals.cc` |
| `polearm` | A shaft with a head of one of five shapes, a socket, bands, a butt and a tassel, sized in metres | `ForgePolearm`, `client/figures/weapons.cc` |
| `axe` | A haft with one blade or two, bearded and curved as the message says, and a spike or a poll behind one | `ForgeAxe` |
| `mace` | A haft with a block, a flanged head or a spiked ball, with the faces, rims or points in the `edge` colour | `ForgeMace` |
| `staff` | A shaft of twisted strands with knots, and an orb or a crystal in prongs at the top, with a glow in the same colour | `ForgeStaff`, `ForgeGem` |
| `flask` | A potion's flask turned round the middle, two thirds full of `liquid`, with a neck of `glass` and a `cork` | `ForgeFlask` |
| `bone` | A shaft with a knuckle of two knobs at each end, in `color` | `ForgeBone` |
| `pole` | A fishing rod a metre long, tapering from a `cork` grip to the tip in `wood`, with a reel above the grip, as `0xRRGGBBAA` with brown and cork when unset | `ForgePole` |
| `pickaxe` | A haft with a curved head of two points, `head` meters wide, with a `band` that holds it | `ForgePickaxe`, `client/figures/weapons.cc` |
| `plant` | A plant or a cluster of crystals, with the fields that a biome's plants have ([World](world.md#biomes)) and `length` meters tall | `ForgePlant`, `client/figures/swords.cc` |
| `pet` | The body of a monster from the monsters file, on the same rig, `height` metres tall, which follows the player who wears it ([Pets](pets-and-mounts.md#pets)) | `Heel`, `client/figures/animator.cc` |
| `cloak` | Cloth from the shoulders, `length` and `width` in meters, a `stiffness` from 0 to 1, the colors of the `lining` and `trim`, and an `emblem` of a faction sewn on the back in the color of the `thread`, with `parts` for the clasp ([Cloaks](#cloaks)) | `client/figures/cloaks.cc` |
| `fish` | A body with fins and a tail in `color` and `fins`, `depth` tall as a share of the `length`, which bends from side to side by `winds` | `ForgeFish`, `client/figures/swords.cc` |
| `parts` | Limbs and balls over the bones of a figure's rig, worn by a figure without a body | `client/figures/figures.cc` |

- `length` and `grip` size a held model and say where the hand holds it, as a share of the length
  from the bottom. `second_grip` is the place of the left hand in the same way, for a two-handed weapon or for a
  tool such as a pickaxe, which the left hand takes when it's free.
- The weapons fill in what they leave out from `Filled` in
  `common/content/weapons.cc`, so that `polearm {}` is a plain spear, and the sizes of all but the sword are in
  metres, which keeps a head the same size on a longer shaft ([Weapons](figures.md#weapons)).
- A sword, a polearm, an axe or a mace with a `glow` above 0 draws the faces in the `edge` colour
  past white into the bloom, as a staff draws the gem, which gives the Halberd a cold blue edge
  and the Morning Star ember points.
- `tint` multiplies a weapon's colours, which made the Ash Blade from the first sword.
- Worn parts have to cover the body on all four builds. `KeepsTheBodyInsideAllClothesOnEachBuild` in
  `client/figures/characters_test.cc` looks for skin on the chest and the legs, from the front and the back.
- `surface` is what the parts are made of, `CLOTH`, `LEATHER` or `STEEL`, by which they show
  [wear](figures.md#wear). A part can have another one than the rest.
- `dyed` draws worn parts in the color of who wears them, which the Linen Shirt of the townspeople
  takes from the `color` of their kind.
- `covers_hair` draws an item for the head in place of the hair, as a closed helm is worn, while
  `tucks_hair` presses the hair to the head under it.
- `hood` holds parts of a garment that lie on the back, over a cloak. They are left out while the
  player wears an item with `covers_hood`, which lets the Black Hood stand for the one of the Black
  Hooded Jacket.
- `cut` takes the parts and the hood of another item, and `dyes` swaps their colors, `from` one `to` another. The
  [uniforms](factions.md#campus-martius) are cut like the armor in this way. A dye for a color that the other item
  doesn't have is refused. The parts of the item come on top, as the Shopkeeper's Apron lies on the Linen Shirt,
  and the other item can be cut like a third one if it has a lower id.

### The picture of an item { #its-picture }

The interface shows an item as a print of the model, in the bag, on the Character page, in the shop, a
trade, crafting, a quest's rewards, the loot lines and the tooltips. `ItemPreviews`
(`client/ui/item_previews.cc`) makes the print once from the look above, so a new item gets one
without needing a drawing, and keeps it as a texture of 512 pixels until the content is read again. The prints
take up to about 4 ms of a frame, and a page with many new items fills up over the next few frames.

| Step | What it does |
|---|---|
| View | `ViewOf` picks the side by the item's slot, such as boots from the side, a cloak spread open from behind and a cap from the front |
| Fit | Draws the model small, reads the box it covers, and moves the camera until the longer side fills 85 % of the tile |
| Print | `client/shaders/print.frag` gives it a light outer line, a thinner one where the parts meet, a flat color darkened for the hollow it lies in, and hatching on the side away from the light |

A fishing rod's print has a line and a hook, which the rod in a hand leaves out.

### On the ground

An item that lies on the ground as a drop is the same model, turned by `LayDown`
(`client/figures/drop_models.cc`). A new item works without a change here.

| Kind | How it lies |
|---|---|
| Weapon | Stuck in the earth by the head, at 62°, and a mace resting on the head. On paving and floors it lies flat, tipped until it rests on the points of contact |
| Bone, rod, fish, flask | Flat, tipped until it rests on the points of contact |
| Shield | Flat on the back |
| Tunic, jacket, trousers | On their back, flattened to 40 % |
| Cloak | Rolled up, with the lining in the turns of the roll and two straps in the trim color |
| Cap, boots, shoes, pet | Upright |
| Horse, griffin | Upright, 0.6 m long |

- An item shorter than 0.8 m is drawn larger than it is, 0.32 m plus 0.6 of the length, which makes a
  potion of 0.2 m one of 0.44 m. A weapon keeps the same length and is half as thick again.
- A stack shows up to three copies side by side.
- Aurei are a heap of 5, 13 or 26 coins, for less than 10, less than 60 or more of them (`CoinHeap`).

## Examples

The Health Potion stacks ten to a slot, heals 40 with a 10 s cooldown, and is drawn as a red flask.

```protobuf
--8<-- "data/items.txtpb:potion"
```

The Bone Sword is a weapon in the main hand, with a blade in bone-white colours.

```protobuf
--8<-- "data/items.txtpb:bone-sword"
```

The Crystal Sword sets the glow of the core line and takes the rest of the look from the defaults of a
`crystal`.

```protobuf
--8<-- "data/items.txtpb:crystal-sword"
```

The Bone Shield goes in the off hand. It's a tower of hide, 1.24 m high with the horns, whose ribs, rim
and horns take the color of the `steel`.

```protobuf
--8<-- "data/items.txtpb:bone-shield"
```

The Spear is a plain polearm with a tassel, longer than a sword and held a third of the way up,
which gives it 2.6 m of reach.

```protobuf
--8<-- "data/items.txtpb:spear"
```

## Adding an item

1. Add an `items` entry with the next free id, one that `retired` doesn't list, and the parts it
   needs.
2. Give it a look, a `sword`, `polearm`, `axe`, `mace`, `staff`, `shield`, `flask`, `bone` or `fish`
   with the colours, `parts` for something worn, or a `pet`. The picture is made from that.
3. Put it where players get it, as `loot` of a kind of monster (`monsters.txtpb`), a quest reward
   (`quests.txtpb`), a recipe output (`recipes.txtpb`), something an NPC `sells` (`npcs.txtpb`) or the
   `starting` kit.
4. Run `scripts/po.py` to add the name and plural to the translations, and translate them in
   `client/assets/po/ro.po`.

The servers and the client refuse a file whose items break these rules, with the item's name in
the error (`common/content/items.cc`).

| Rule | Error |
|---|---|
| A weapon is held in `SLOT_MAIN_HAND` | the `<name>` is a weapon, so it's held in the main hand |
| A two-handed item goes in `SLOT_MAIN_HAND` and has a `second_grip` | the `<name>` is two-handed, which needs the main hand and a second_grip |
| The `second_grip` is from 0 to 1 of the way up and at least 0.1 m from the `grip` | the `<name>`'s look: the hands hold it 0.3 and 0.32 of the way up the 2 m, where they need 0.1 m between them |
| A worn item has a slot | the `<name>` is worn, but has no slot to be worn in |
| An item that stacks isn't worn and rolls nothing | the `<name>` stacks, so it can't be worn, or have rolls |
| A modifier names a stat, and a roll's `min` is at most the `max` | the `<name>` adds to no stat, or rolls from `<min>` to `<max>` on `<stat>` |
| Ids are unique and not retired | the `<name>` has the id `<id>`, which is retired |
| The `starting` kit names items that exist, a slot's worth each | a new player starts with `<count>` of the `<name>`, which don't fit in a slot |
| A forged weapon is longer than 0 and held from 0 to 1 of the way up | the `<name>`'s look: a weapon `<length>` m long, held `<grip>` of the way up, ... |
| A weapon's sizes are above 0, or at least 0 for a part it can go without | the `<name>`'s look: a polearm's shaft is -0.03, where it needs more than 0 |
| Counts stay under a ceiling (64 turns of wrapping, 32 bands, 48 flanges or spikes, 6 strands, 16 knots, 12 prongs, 24 shards, 12 roots, 12 pairs of ribs, 24 cracks) | the `<name>`'s look: a mace has 4000 flanges or spikes, past the most, 48 |
| The rim of a shield is under half of the width, and the horns under half of the height | the `<name>`'s look: a shield's horns are 0.8, where they're under half of the height, 1.24 |
| A head leaves 10 cm of shaft under it | the `<name>`'s look: a polearm's head takes 1.47 m of 1.5 m, which leaves less than 0.1 m of shaft |
| A sword's blade and point are shares of it, the curve is from -0.5 to 0.5 and a crystal's `uneven` from 0 to 1, an axe has 1 or 2 blades with the edge past the haft, and a staff's twist and a glow stay in range, a glow from 0 to 10 | the `<name>`'s look: an axe has 3 blades, where it has 1 or 2 |

Across files, an item goes in `SLOT_PET` when the look has a `pet` and in another slot when it has
none, and the pet has a height and a body from the monsters file (`common/content/content.cc`).

Items without the `weapon` go into the content hash that the login server lists with each world,
and a client marks a world whose hash differs from the client's and doesn't log in to it
([Content](content.md#client-hash)). A new look or name therefore takes a client rebuild, while a
weapon's numbers change with a restart of the world servers.
