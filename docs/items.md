# Items

An item is an entry in `data/items.txtpb`, in protobuf text format, whose schema is
`common/content/items.proto`. It has parts and no type. The server reads the parts that change the
game (`weapon`, `use`, `equip`, `rolls`, `stack`, `rod`), and the client reads its `look`, which makes an
item that combines existing parts a new entry without new code. The pictures of all items, drawn by
the client from this file, are on the website's [About page](https://nanommo.github.io/about/).

## The schema

??? note "common/content/items.proto"

    ```protobuf
    --8<-- "common/content/items.proto"
    ```

| Part | Read by | Holds |
|---|---|---|
| `id`, `name` | both | An id from 1, kept for good, and the English name, which `scripts/po.py` puts up for translation as `item <id>` ([Translations](translations.md)) |
| `stack` | both | How many fit in a bag slot, one when unset |
| `weapon` | server | Reach in metres, swing and hit times in milliseconds, damage |
| `equip` | both | The slot it is worn in, and `modifiers` of `STAT_DAMAGE`, `STAT_HEALTH` or `STAT_ARMOUR` |
| `use` | server | What using one does (`heal`, and `modifiers` that last `lasts_ms`) and its `cooldown_ms` |
| `rolls` | server | Modifiers rolled from `min` to `max` as each one is made |
| `rod` | both | How far a fishing rod casts, its `reach` in metres, which the client reads to know a click on the water casts ([Fishing](gameplay.md#fishing)) |
| `mount` | both | The body of a monster from the monsters file, its `height` in meters, how fast it walks and runs in m/s ([Mounts](gameplay.md#mounts)), and with `wings` how fast it flies `ahead`, `climb`s and `sink`s ([Flying](gameplay.md#flying)) |
| `look` | client | How it is drawn, below |

The file also lists `starting`, the kit a new player gets, and `retired`, ids of removed items that
no item can take again, which keeps an old save from waking up as a new item.

## How an item looks

The model of an item comes from the first of these that its look has.

| Look | Drawn as | Code |
|---|---|---|
| `sword` | A sword forged in code, with the blade, guard, grip, `curve` and colours the message sets, and the first sword's shape for what it leaves out | `ForgeSword`, `client/figures/swords.cc` |
| `sword` with a `crystal` | A slender sword with a faceted crystal blade, smaller crystals round its foot and a hilt of roots, where `crystal {}` alone takes the Crystal Sword's shape and colors ([Crystal swords](figures.md#crystal-swords)) | `GrowSword`, `client/figures/crystals.cc` |
| `polearm` | A shaft with a head of one of five shapes, a socket, bands, a butt and a tassel, sized in metres | `ForgePolearm`, `client/figures/weapons.cc` |
| `axe` | A haft with one blade or two, bearded and curved as the message says, and a spike or a poll behind one | `ForgeAxe` |
| `mace` | A haft with a block, a flanged head or a spiked ball, its faces, rims or points in the `edge` colour | `ForgeMace` |
| `staff` | A shaft of twisted strands with knots, and an orb or a crystal in prongs at its top, glowing in its colour | `ForgeStaff`, `ForgeGem` |
| `flask` | A potion's flask turned round its middle, two thirds full of `liquid`, with a neck of `glass` and a `cork` | `ForgeFlask` |
| `bone` | A shaft with a knuckle of two knobs at each end, in `color` | `ForgeBone` |
| `pole` | A fishing rod a metre long, tapering from a `cork` grip to its tip in `wood`, with a reel above the grip, as `0xRRGGBBAA` with brown and cork when unset | `ForgePole` |
| `pet` | The body of a monster from the monsters file, on its rig, `height` metres tall, which follows the player who wears it ([Pets](gameplay.md#pets)) | `Heel`, `client/figures/animator.cc` |
| `cloak` | Cloth from the shoulders, `length` and `width` in meters, a `stiffness` from 0 to 1 and the colors of its `lining` and `trim`, with `parts` for its clasp ([Cloaks](gameplay.md#cloaks)) | `client/figures/cloaks.cc` |
| `fish` | A body with fins and a tail in `color` and `fins`, `depth` tall as a share of its `length`, which bends from side to side by `winds` | `ForgeFish`, `client/figures/swords.cc` |
| `parts` | Limbs and balls over the bones of a figure's rig, worn by a figure without a body | `client/figures/figures.cc` |

- `length` and `grip` size a held model and say where the hand holds it, as a share of the length
  from the bottom.
- The weapons fill in what they leave out from `Filled` in
  `common/content/weapons.cc`, so that `polearm {}` is a plain spear, and the sizes of all but the sword are in
  metres, which keeps a head its size on a longer shaft ([Weapons](figures.md#weapons)).
- A sword, a polearm, an axe or a mace with a `glow` above 0 draws the faces in its `edge` colour
  past white into the bloom, as a staff draws its gem, which gives the Halberd its cold blue edge
  and the Morning Star its ember points.
- `tint` multiplies a weapon's colours, which made the Ash Blade from the first sword.
- `dyed` draws worn parts in the colour of the player who wears them, which the starting Linen
  Shirt takes.
- `covers_hair` draws an item for the head in place of the hair, as a closed helm is worn, while
  `tucks_hair` presses the hair to the head under it.
- `hood` holds parts of a garment that lie on the back, over a cloak. They are left out while the
  player wears an item with `covers_hood`, which lets the Black Hood stand for the one of the Black
  Hooded Jacket.

### Its picture

The interface shows an item as a print of its model, in the bag, on the Character page, in the shop, a
trade, crafting, a quest's rewards, the loot lines and the tooltips. `ItemPreviews`
(`client/figures/item_previews.cc`) makes the print once from the look above, so a new item gets one
without needing a drawing, and keeps it as a texture of 512 pixels until the content is read again.

| Step | What it does |
|---|---|
| View | `ViewOf` picks the side by the item's slot, such as boots from the side, a cloak spread open from behind and a cap from the front |
| Fit | Draws the model small, reads the box it covers, and moves the camera until the longer side fills 85 % of the tile |
| Print | `client/shaders/print.frag` gives it a bold outer line, a thinner one where its parts meet, a flat color lifted for paper, and hatching on the side away from the light |

A fishing rod's print has a line and a hook, which the rod in a hand leaves out.

### On the ground

An item that lies on the ground as a drop is the same model, turned by `LayDown`
(`client/figures/drop_models.cc`). A new item works without a change here.

| Kind | How it lies |
|---|---|
| Weapon | Stuck in the earth by its head, at 62°, and a mace resting on its head. On paving and floors it lies flat, tipped until it rests on its points of contact |
| Bone, rod, fish, flask | Flat, tipped until it rests on its points of contact |
| Shield | On its back |
| Tunic, shirt, trousers | On their back, flattened to 40 % |
| Cloak | Rolled up, with the lining in the turns of the roll and two straps in its trim |
| Cap, boots, shoes, pet | Upright |
| Horse, griffin | Upright, 0.6 m long |

- An item shorter than 0.8 m is drawn larger than it is, 0.32 m plus 0.6 of its length, which makes a
  potion of 0.2 m one of 0.44 m. A weapon keeps its length and is half as thick again.
- A stack shows up to three copies side by side.
- Gold is a heap of 5, 13 or 26 coins, for less than 10, less than 60 or more gold (`CoinHeap`).

## Examples

The Health Potion stacks ten to a slot, heals 40 with a 10 s cooldown, and is drawn as a red flask.

```protobuf
--8<-- "data/items.txtpb:potion"
```

The Bone Sword is a weapon in the main hand, with its own blade and bone-white colours.

```protobuf
--8<-- "data/items.txtpb:bone-sword"
```

The Crystal Sword sets the glow of its core line and takes the rest of its look from the defaults of a
`crystal`.

```protobuf
--8<-- "data/items.txtpb:crystal-sword"
```

The Spear is a plain polearm with a tassel, longer than a sword and held a third of the way up,
which gives it 2.6 m of reach.

```protobuf
--8<-- "data/items.txtpb:spear"
```

## Adding an item

1. Add an `items` entry with the next free id, one that `retired` doesn't list, and the parts it
   needs.
2. Give it a look, a `sword`, `polearm`, `axe`, `mace`, `staff`, `flask`, `bone` or `fish`
   with its colours, `parts` for something worn, or a `pet`. Its picture is made from that.
3. Put it where players get it, as `loot` of a kind of monster (`monsters.txtpb`), a quest reward
   (`quests.txtpb`), a recipe output (`recipes.txtpb`), something an NPC `sells` (`npcs.txtpb`) or the
   `starting` kit.
4. Run `scripts/po.py` to add its name and plural to the translations, and translate them in
   `client/assets/po/ro.po`.

The servers and the client refuse a file whose items break these rules, with the item's name in
the error (`common/content/items.cc`).

| Rule | Error |
|---|---|
| A weapon is held in `SLOT_MAIN_HAND` | the `<name>` is a weapon, so it's held in the main hand |
| A worn item has a slot | the `<name>` is worn, but has no slot to be worn in |
| An item that stacks isn't worn and rolls nothing | the `<name>` stacks, so it can't be worn, or roll its own |
| A modifier names a stat, and a roll's `min` is at most its `max` | the `<name>` adds to no stat, or rolls from `<min>` to `<max>` on `<stat>` |
| Ids are unique and not retired | the `<name>` has the id `<id>`, which is retired |
| The `starting` kit names items that exist, a slot's worth each | a new player starts with `<count>` of the `<name>`, which don't fit in a slot |
| A forged weapon is longer than 0 and held from 0 to 1 of the way up | the `<name>`'s look: a weapon `<length>` m long, held `<grip>` of the way up, ... |
| A weapon's sizes are above 0, or at least 0 for a part it can go without | the `<name>`'s look: a polearm's shaft is -0.03, where it needs more than 0 |
| Counts stay under a ceiling (64 turns of wrapping, 32 bands, 48 flanges or spikes, 6 strands, 16 knots, 12 prongs, 24 shards, 12 roots) | the `<name>`'s look: a mace has 4000 flanges or spikes, past the most, 48 |
| A head leaves 10 cm of shaft under it | the `<name>`'s look: a polearm's head takes 1.47 m of its 1.5 m, which leaves less than 0.1 m of shaft |
| A sword's blade and point are shares of it, its curve is from -0.5 to 0.5 and a crystal's `uneven` from 0 to 1, an axe has 1 or 2 blades with its edge past the haft, and a staff's twist and a glow stay in range, a glow from 0 to 10 | the `<name>`'s look: an axe has 3 blades, where it has 1 or 2 |

Across files, an item goes in `SLOT_PET` when its look has a `pet` and in another slot when it has
none, and the pet has a height and a body from the monsters file (`common/content/content.cc`).

Items without their `weapon` go into the content hash that the login server lists with each world,
and a client marks a world whose hash differs from its own and doesn't log in to it
([Content](content.md#client-hash)). A new look or name therefore takes a client rebuild, while a
weapon's numbers change with a restart of the world servers.
