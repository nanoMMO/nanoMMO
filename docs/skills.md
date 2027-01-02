# Skills

A skill is a move with a cooldown. All players know Strike, the swings it chains into, and
Thrust from the start, and learn the others from a trainer (see [Learning skills](#learning-skills)).
For now, while they're tried out, all twenty-two in `data/skills.txtpb` are from level one.

| Skill | From level | Cooldown | What it does |
|---|---|---|---|
| Strike | 1 | none | 0.55 of the weapon's damage to the target, within its reach |
| Return Cut | 1 | none | The same, back the other way, after Strike |
| Overhead Cut | 1 | none | 0.9 of the weapon's damage, and knocks it 0.3 m back, after Return Cut |
| Thrust | 1 | 8 s | 35 damage to the target, within 2.4 m, with a 0.7 m lunge |
| Woodpecker | 1 | 14 s | Takes [a weapon in each hand](#weapons-that-a-skill-takes). 72 damage over six blows to the target, within 2.4 m. Five quick stabs land from 0.34 s to 0.78 s, by the right and the left blade in turn, and a last one with a lunge knocks it 0.45 m back |
| Kick | 1 | 6 s | 10 damage to the target, within 1.4 m, and knocks it 1.5 m back |
| Second Wind | 1 | 30 s | Heals 40, up to your most |
| Earthsplitter | 1 | 15 s | Takes [a weapon held in both hands](#weapons-that-a-skill-takes). 48 damage to each monster within 3.5 m, and knocks them 0.8 m back |
| Frost Nova | 1 | 18 s | 60 damage over two blows to each monster within 4 m. The player draws a snowflake under each of them with the sword and drives it into the ground after 1.9 s, which raises the crystals, and pulls it out 0.6 s later, which breaks them |
| Phoenix Arc | 1 | 14 s | 35 damage to each monster within 7 m, in a 100° slice in front of you |
| Stormcaller | 1 | 20 s | 60 damage to the target, within 10 m, 1.8 s in, after three turns that gather the charge |
| Phantom Rush | 1 | 14 s | Dashes 7.5 m through the target, and 55 damage a moment later |
| Skyrend | 1 | 18 s | Takes a weapon held in both hands. 84 damage over three blows to each monster in a 140° slice, 3 m out. It throws them up, cuts across, and dashes them down |
| Tempest Flurry | 1 | 16 s | Takes a weapon in each hand. 86 damage over nine blows to the target, within 2.4 m. The two blades take turns for eight cuts, and thrust together for the last one, which throws it up |
| Severing Moon | 1 | 22 s | 95 damage over two blows to each monster in a 160° slice, 4.5 m out. The first cuts the moon in two, and knocks them 0.8 m back and 0.6 m up, and the second is the halves landing 0.64 s later |
| Omega Cut | 1 | 15 s | 56 damage over four blows to each monster in a 180° slice, 3 m out, the last knocking them 0.5 m back, while it cuts a violet Ω in the air |
| Psi Cut | 1 | 16 s | 70 damage over three blows to the target, within 2.6 m, the last a cut straight down with a 0.6 m step in, while it cuts a cyan Ψ |
| Scorched Earth | 1 | 35 s | 90 damage to each monster within 4.2 m, which throws them 1.8 m up and 0.95 m back and leaves them burning for 5 a second over 4 s |
| Heart of Stone | 1 | 40 s | 100 damage over two blows to each monster within 4 m of the target, which can be 12 m away. The first shuts a shell of stone round the target and holds it in the air, and the second bursts the shell 0.38 s later, throwing them 2.6 m up and 1.05 m out |
| Constellation | 1 | 20 s | 84 damage over seven blows to the target, within 5 m. The player flashes to six [spots](#spots) around it, in the air and on the ground, and leaves a star at each. Back in place, they raise the blade and the stars fall into the target |
| Skipping Stone | 1 | 16 s | 72 damage over six blows, which skip from the target to the other monsters within 7 m and back. The player lands on the head of each one |
| Bamboo Grove | 1 | 18 s | 65 damage over five blows to each monster within 2.6 m of the target, which can be 5 m away. The player strikes from the tops of four stalks, and a last cut from above fells the grove |

Each level after the first adds five to the damage of a skill, as it does to a weapon. There is no
skill tree, and a trainer teaches its skills to players who have reached their level.

The [catalogue](https://nanommo.github.io/catalogue/) has the skills in motion, drawn by the client.

## Strike

Strike is the attack that all players have. It is a skill of the hotbar, on 1 until its player moves it,
and a click on a monster in reach uses it too. A key or a button held down goes on attacking. It turns the player to the target, and out of reach first
runs them to 0.8 of the reach (`World::kCloseIn`), which keeps a monster that steps back within it. The
reach of all skills is counted from the edge of a large monster ([Girth](monsters.md#girth)).
The run goes straight while the line to the target is clear, and otherwise along the shortest way
over the walkable squares round a tree, a rock or a wall, as a walk to a place does, found again
each half second as the target moves (`World::kChaseAgain`). Movement keys cancel the run. Without a
target it doesn't swing, and the hotbar shows Strike in red, as it does other skills at one foe.
The effect of Strike is `weapon: true`, which takes reach, damage and timing from the weapon in the
main hand, as the items file gives them.

| Sword | |
|---|---|
| Reach | 1.6 m |
| Full swing | 2 s, hitting at 0.9 s as the blade comes across the front |
| Damage | 15, plus 5 per level after the first, plus the damage of worn items |

A skill's `pace` scales the weapon swing. Strike has 0.55, which makes it 1.1 s long, lands it that
much sooner and deals that share of the damage, if the monster is still alive and in reach. The
player stands still until a swing ends.

| Chain of Strike | `pace` | Effect |
|---|---|---|
| Strike | 0.55 | A quick swing |
| Return Cut | 0.55 | The same cut back the other way |
| Overhead Cut | 0.9 | Pushes harder |

A press within 0.6 s of one ending (`next` and `window_ms`) uses the next in the chain, and later, or
after another skill, it uses Strike again. Holding the key cycles the three, which deal as much per
second as the full swing. Strike needs a weapon in the main hand, and putting the weapon away ends a
swing. The client sends that the key is down as `attack` in `Input`, and the server uses the skill the skills file
names as its `attack`, or the next in its chain, as if its key had gone down.

## The hotbar

The hotbar has 20 slots on 1 to 9 and 0 and on the same keys with Shift, whose Shift row shows while it holds a skill or one is being dragged. Learnt skills go to
the Skills tab of the menu (P), which marks one as new, as an announcement says too, and shows the key
of the skill picked. A skill goes onto the bar by a drag from there, by a press of the number it
should have, or by a double click or a tap, which takes the first empty slot. Slots are clicked to use, dragged onto another to swap, and
dragged off the bar to empty them. The client keeps the slots in its settings, with the empty ones,
and a slot kept for a skill the character has not learnt shows empty. Strike starts in the first slot
(the chain swings share it) and moves like the others. A settings file from before that has its slots
in `hotbar`, for 1 to 9 beside a fixed Strike on Space, and the client puts Strike first and moves the
skills on 1 to 9 one key along (`Hotbar::FromNine`), while the Shift row keeps its keys. Without saved slots, or after
the Interface page puts the bar back in order, the bar fills with the learnt skills by level. A
cooldown is a clockwise shade with the seconds left, computed from the milliseconds the server sends
and the cooldown in the skills file.

## Using a skill

<!-- diagram: skill -->

- The client sends the id of a skill in `Input` once, as its key goes down. The world keeps it until
  the player is free, which starts a skill asked for during another as that one ends.
- A skill starts if the player knows it and its cooldown is over, and is dropped otherwise.
- A single-target skill, Strike and the swings after it too, needs a living foe picked and is
  dropped without one, keeping its cooldown and leaving a walk or a craft going, while the hotbar
  shows it red and the client doesn't send it.
- Out of reach, a skill runs the player up to the monster, round what's in the way, and starts once
  they're there.
- A skill holds the player for its cast time and lands partway through, or at each of its `blows`,
  which share its damage, as Frost Nova does with the slam and with the sword coming out. It lands on the
  picked monster if that is still in reach, or for an area skill on all in reach. Its cooldown starts
  as it starts.
- Each blow of a player rolls for a miss and for a critical hit ([Combat rolls](combat.md)).
- A skill keeps the target that it started on (`World::Pick`). A monster picked during the cast is the
  target of the next skill.
- Cooldowns run down whatever the player does, dead or alive, and aren't saved, which brings a
  returning player back with their skills ready.

## Weapons that a skill takes

A skill with a `grip` in the skills file works with weapons held that way alone, and the narrower choice is worth about
a fifth more damage. The other skills work with all weapons, and with bare hands.

| `grip` | Weapons | Skills |
|---|---|---|
| `TWO_HANDED` | One weapon in both hands, such as the Greatsword, the Halberd, the Crystal Staff or the Wooden Maul ([Two-handed weapons](items.md#two-handed-weapons)) | Earthsplitter, Skyrend |
| `PAIR` | A one-handed weapon in the main hand and another one in the off hand | Tempest Flurry, Woodpecker |

- `GripOf` in `common/content/grip.h` works the grip out from the worn items. The server, the hotbar and the bots
  share it.
- `World::UseSkill` refuses the skill with other weapons and tells the player what it takes. `World::Usable` checks
  the grip again as the skill starts, because a player can change weapons while a skill waits for a landing.
- The hotbar dims such a skill, as it does one without a target. A press is still sent, which brings the
  sentence of the server. The tooltip, the Skills page and the trainer say what the skill takes as well.
- A bot leaves out the skills that don't fit what it holds (`ChooseSkill` in `tools/bot/bout.h`).

![Tempest Flurry ends in a thrust with the swords of both hands, and Earthsplitter comes down with the Greatsword held over the head](screens/skill-grips.webp)

## Pushes and throws

A blow knocks its target away from the player by its push, from 0.1 m for a swing to 1.5 m for Kick,
over 0.2 s (`kPushTime`), fast at first and slowing, as far as the sea or trees let it. A pushed
monster stops acting, though a swing it started goes on, and a push during another starts again from
where the monster is. In a flurry of blows, the last one alone has a push.

A push of 0.5 m or more (`kKnockback`) is a knockback and a matter of chance. The server rolls it once for
each hit and monster, and 20% of them (`push_chance` in `data/skills.txtpb`) move the monster, unless the
skill has a chance of its own. The others deal the same damage and leave the monster where it stands, which
lets an area skill knock one back and leave the one beside it. Shorter pushes and throws are certain.

Pushes move a monster by 1.5 m in all (`kMostPushed`), however many players push it, and the push that
goes past that is cut short. The monster then stands firm, and blows deal their damage while it goes on
acting. The full 1.5 m come back 2 s after the last push ends (`kSteady`). Without the limit, fifteen
players with the same skill could carry a monster across the land and keep it from fighting back. A
boss takes no pushes and no throws.

A blow with a `lift` throws a monster up to that height in metres, and the server flies it under a
gravity of 14 m/s² (`kGravity`), a bit above Earth's, which keeps it from floating. Thrown, a monster
drops its swing and stops acting until it lands. A blow without a lift sends a monster
already in the air up at 2.5 m/s (`kPop`), and a negative lift dashes it down. A monster stays in the
air for 2 s at most (`kMostInAir`), however many players take turns at it, and can't be thrown again
for 2 s after it lands (`kSteady`), which gives it the chance to fight back. Its height goes to the
clients in `Monster.height` while it is in the air.

## Strides and arcs

The `strides` of a skill carry the player along the way they faced at its start, which aiming at the
monster set. Each stride is a distance reached by a time into the skill, eased from the stride
before as the movement keys are. The server walks the player there tick by tick, which shows the dash to
everyone, and like a walk it slides along the sea or a tree, or stops. An effect with an `arc`, in
degrees, hits the monsters within that slice in front of the player, half to either side, as Phoenix
Arc does.

## Spots

A skill with `spots` draws its player at several places around the target, one after the other, and
ends with them back where they started. The figure alone moves. The server keeps the player in place,
which is where monsters hit them and where the camera, the name and the pet stay. A client places the
spots by the drawn body of the target (`FitSpot` in `client/figures/flits.h`), which makes one skill
fit a rat and a colossus.

![Nimue over the head of the Bone Colossus with Constellation, at the last of six places that lines of stars join](screens/constellation.webp)

```
      up 1.0  - - - - - o        feet at up x (height + 0.6 m)
                  ____
 player   o --+  |    |  +-- o   around: 180
              off|____|off
```

| Field of a spot | Meaning |
|---|---|
| `at_ms` | Arrival, 35 ms after leaving the spot before. The player stays until the next one |
| `around` | Degrees around the target from the side of the player, counterclockwise from above |
| `off` | Meters from the edge of the body, an ellipse as wide and as long as the model. Over the head they count from the middle |
| `up` | Height of the feet, as a share of the height of the target. 1 clears the head by 0.6 m, or lands on it with `upright` |
| `upright` | Keeps the body straight and lands on the head at `up: 1`, for a kick from above. Without it the body tips toward the target, which is a dive at a small monster and a level cut at a tall one |
| `home` | The way back, for the last spot alone |

| Target | Size | `around: 90 off: 1 up: 0.8` puts the feet at |
|---|---|---|
| Plague Rat | 0.55 m tall | 0.9 m |
| Skeleton | 2.05 m tall | 2.1 m |
| Woolly Mammoth | 3.3 m tall | 3.1 m |
| Bone Colossus | 4.5 m tall | 4.1 m |

A spot behind a wall or in deep water moves to the other side of the target, and to the side of the
player if that is blocked as well. The current spot follows a target that is pushed or thrown. An
effect with `hops` lands each blow on another monster in reach, the target first and then the next
higher id (`HopAt`), which the server and the client work out alike. With one monster in reach, all
the blows go to it. In a duel they go to the other player.

## What clients see

A player using a skill has the motion `MOTION_SKILL`, the skill id, the picked monster
(`Player.target`) and a count of skills started (`Player.casts`), which lets all clients show the
skill, land its fx on the same monster and restart the move for a swing straight after a swing. The
look of a skill in the skills file has its move and its fx, which the client draws (see
[Moves and fx](figures.md#moves-and-fx)). Cooldowns are private and go with the experience, after
the world, as the milliseconds left for each skill that isn't ready, by id.

## Learning skills

A trainer is an NPC whose kind has `teaches` in the content. `Townsfolk::Learn` teaches one of its skills
to a player who has reached the skill's level, stands within four metres (talking reach) and doesn't
know it yet, or returns the reason as a sentence the server can send the player. The world gives all
players the starting skills as they join, whatever was saved, which keeps that list out of the
database.

A click on a trainer opens its skills. The client sends `Input`'s `learn` with the trainer id and the skill id, and a
refusal comes back as a chat line from nobody. The skills a player knows go to them with their
cooldowns, after the world, by id.

## Designed skills

Players design skills from the file's `parts`. A designed skill is one shape, one
element and at most one modifier, and it starts from its shape's effect and look. The parts'
`cooldown_ms`, `damage`, `reach`, `burn`, `burn_ms` and `chill_ms` add up, and the parts' `times`
multiply the sums, with the damage's factor on the burn as well.

| Part | Kind | What it gives the skill |
|---|---|---|
| Bolt | Shape | 30 damage on the monster picked, from up to 10 m away, ready again after 6 s |
| Nova | Shape | 25 damage on all within 4 m, ready again after 12 s |
| Cone | Shape | 28 damage on all in a 90° slice 6 m long, ready again after 9 s |
| Fire | Element | A burn of 5 a second for 4 s, with the damage times 0.8 |
| Frost | Element | Half speed for 3 s, with the damage times 0.9 |
| Lightning | Element | The damage times 1.3 and the cooldown times 1.25 |
| Might | Modifier | The damage and the cooldown times 1.5 |
| Haste | Modifier | The damage times 0.75 and the cooldown times 0.5 |
| Reach | Modifier | The reach times 1.5 and the cooldown times 1.2 |

A Fire Bolt with Reach does 30 × 0.8 = 24 damage, burns for 5 × 0.8 = 4 a second over 4 s, and
reaches 10 × 1.5 = 15 m, ready again after 6 × 1.2 = 7.2 s. Its level is the highest of its parts'.
The shape's fx and art take the element's color, those at the player's feet grow with the reach, and
the element adds its art from the moment the shape lands. The element's art is written for one target,
as the small snowflake under a Frost Bolt. For a shape that hits all in its reach, `Designed()` places
that art at `EACH`, which draws it at each monster that the shape hits ([Skill art](figures.md#skill-art)).

```protobuf
--8<-- "data/skills.txtpb:fire"
```

A designed skill's id holds its parts' ids, a byte each, above `kDesigned`, which is 1 << 24, as
`DesignedId` in `common/content/skills.h` makes it. `ParseSkills` makes all designed skills as it
reads the file, 36 from nine parts, and the servers and the client find one by its id with
`FindSkill` as they find a skill of the file's.

A player sends a design as `Input.design`, the parts' ids and a name. `World::Design` refuses an
unknown part or two of a kind, a player below the skill's level, a skill they've designed already, a
fifth design, and a name that isn't 3 to 20 letters and spaces. It works the numbers out from its
copy of the file, which keeps a client from forging them, and from then on the player knows the skill
as one learnt from a trainer. The names come to their client once a second, in `World.designs`, in
one part of the world alone. A designed skill is saved as a learnt one is, with its name in
`player_skills.name` ([Saving](saving.md)), and stays with the player for good, as a learnt one
does.

The button "Design a skill" on the Skills page of the menu opens the creator (`client/ui/skill_creator.h`), which
makes both kinds of skills. Under Spell it shows the parts, with those past the player's level greyed out, and what the
picked ones make, worked out from the client's copy of the file. It suggests a name from the parts, such as Fire Bolt of
Reach, which the skill gets unless the player types another, and says how many more skills they can design.

On the left, `SkillPreview` (`client/render/skill_preview.h`) plays the picked skill over and over, by the player on a
skeleton. The two are in a `Rehearsal` like the one of `--view` ([Content](content.md)), which casts the skill by the
rules of the game. The figures and the effects are drawn as in the land, into a texture for the page.

Once the server agrees, the skill takes the next free slot on the hotbar under its name, and its
tooltip says it's the player's design.

![The creator under Spell with a Fire Bolt of Reach, which has set the skeleton on fire](screens/skill-spell.webp)

A burn hurts the monster once a second as a blow of the player's, with its threat, kill and
experience theirs, until the fire's out, the monster dies or heads home, or the player leaves. A
chill halves the speed of the monster's steps and swings, and the rest of what it does but a push or
a fall, and leaves a boss alone, as a push does. Neither touches another player in a duel or at war.

## Skills made of moves

Under Moves, the creator joins two to five of the file's `beats` and at most one element into a skill. `Compose` in
`common/content/made.h` builds its effect and its look on the servers and on the clients.

![The creator with a Rising Cut, a Slash and a Slam of fire, which the player on the left tries on a skeleton](screens/skill-creator.webp)

| Move | Damage | Reach | Does |
|---|---|---|---|
| Slash | 13 | 2.3 m | Cuts from right to left, and back again when another one follows |
| Rising Cut | 11 | 2.3 m | Throws the target 1.7 m up |
| Thrust | 17 | 2.7 m | Steps 0.9 m forward |
| Spin | 12 | 2.6 m | Hits all around the player |
| Leap | none | | Carries the player 1.3 m ahead in the air, and as far again until the next move lands |
| Slam | 20 | 2.8 m | Hits all around the player and pulls down what is in the air |

A move starts from the last key of the one before, and what the one before did changes its damage.

| The move | Damage times |
|---|---|
| is one of the two after a Rising Cut | 1.2, and 1.5 for a Slam |
| follows a Leap | 1.3, and 1.5 for a Slam |
| repeats the one before, except for a Slash | 0.7 |
| is the last one that hits | 1.25, and its push times 1.8 |

- The cooldown is 225 ms for each point of damage, with a quarter more for blows that hit all around, rounded to
  half a second and 4 s at the least. An element changes the damage and the cooldown as it does for a designed skill.
- A cast ends 380 ms after the last move. With `closes`, its strides stop 1.2 m short of the edge of the target.
- The skill has the highest level of its moves, and the icon of the last one that hits, with the icon of its
  element in the corner.

The id is the whole recipe (`MadeId`), which lets a client draw the skills of the players around it without
another message.

| Bits | Hold |
|---|---|
| 29 | 1 for a skill made of moves |
| 25 to 27 | The part id of the element, or 0 |
| 0 to 24 | The ids of the moves in order, five bits each, and 0 after the last |

The client sends the ids of the moves in `Input.design.beats`. `World::Design` refuses fewer than two moves or more
than five, an unknown one, a recipe that doesn't hit, and what it refuses for a designed skill, whose limit of four
counts both kinds. A design can't be deleted yet.

## The skills file

A skill is an entry in `data/skills.txtpb`, in protobuf text format, whose schema is
`common/content/skills.proto`. Its `effect` is the server's (what it does to whom, and when), and its
`look` is the client's (the icon, the move and the effects drawn with it), while `level` and
`cooldown_ms` are read by both.

??? note "common/content/skills.proto"

    ```protobuf
    --8<-- "common/content/skills.proto"
    ```

| Field | Read by | Holds |
|---|---|---|
| `id`, `name` | both | An id from 1, and the English name, translated as `skill <id>` ([Translations](translations.md)) |
| `level` | both | The level a trainer teaches it from. It can't be left out, since protobuf reads a missing level as 0 |
| `cooldown_ms` | both | Counted from the start of the skill |
| `grip` | both | The [weapons that the skill takes](#weapons-that-a-skill-takes). All, when left out |
| `effect` | server | Timing, reach, damage, healing, pushes, blows and strides, below |
| `look` | client | `icon` (a Font Awesome code point), `move`, `fx`, `art`, `stop_ms` and the `element`, by the id of its part, whose colour the trail of the weapon's tip glows in |
| `next`, `window_ms` | both | The skill that a second press within the window chains into, as Strike goes into Return Cut |
| `replaces` | both | Ids of skills that were removed. A player who knew one has this skill from their next login, in the same slot of the hotbar, as Severing Moon has replaced Whirlwind (4) and Cyclone (13), and Omega Cut has replaced Sigma Cut (21). The ids are not used again |

The file also lists `starting`, the skills all players know from their first login, `attack`,
the swing that starts in the first slot of the hotbar, and `fishing`, whose `cast`, `wait`, `bite` and `reel` name the skills a player
fishing takes the poses of ([Fishing](crafting.md#fishing)). Those four are poses alone, which the
world starts as fishing goes on, and the hotbar leaves them out. `new_level` and `quest_done` have the
arts of the [celebrations](figures.md#celebrations), and `push_chance` is the chance of a
[knockback](#pushes-and-throws) for all skills without their own. A kind of NPC teaches the ids its
`teaches` lists ([Learning skills](#learning-skills)).

### The effect

| Field | Meaning |
|---|---|
| `cast_ms`, `hit_ms` | How long the skill holds the player, and when within that it lands |
| `reach`, `damage`, `heal` | How far it reaches in metres, its damage, and what it heals the player |
| `all`, `arc` | Whether it lands on each monster in reach or the nearest, and the width of the slice in front of the player, in degrees, which is a full circle when unset |
| `blast` | Lands on each monster within this many metres of the target, in place of the target alone. The middle is where the target stands at the first blow, and the later blows land there too, also once the target has died. It pushes them away from the middle, and the target away from the player |
| `hops` | Each blow lands on one monster in reach, the target first and then the others in turn ([Spots](#spots)) |
| `weapon`, `pace` | A swing of the weapon held, with its reach, damage and timing in place of the skill's, and `pace`, the share of the weapon's swing it takes in time and damage, which makes a chain of quick swings hurt as much a second as one slow one |
| `push` | How far each target is knocked away from the player, in metres |
| `push_chance` | The chance that a push of 0.5 m or more moves the target, from 0 to 1, in place of that of the file |
| `blows` | Several landings, each with its `at_ms`, `push` and `lift` (a throw up, in metres), which share the damage |
| `strides` | Where the skill takes the player, `ahead` metres by `at_ms` with an `ease`, and they stay where the last one leaves them |
| `burn`, `burn_ms`, `chill_ms` | Fire, which hurts the monsters hit by `burn` a second for `burn_ms`, and frost, which slows them to half speed for `chill_ms`, bosses aside |

### The look

| Field | Meaning |
|---|---|
| `move` | Keys of the rig, each at `at_ms` with an `ease` (`SMOOTH`, `SNAP`, `GATHER`, `SETTLE` or `LINEAR`), turns of joints in degrees, and the body's `lift`, `ahead` and `aside`. In the swing of a monster, `tracks` for its feet as well ([Swings](monsters.md#swings)), and in a skill of the players, `tracks` for a hand, such as the left one on the grip of a sword held in both |
| `spots` | Places around the target that the player strikes from ([Spots](#spots)) |
| `variants` | Other moves of a monster's swing |
| `casts` | Moves for the skills of the monsters that swing with this one, by the `name` of the skill ([The blade of a skeleton](monsters.md#the-blade-of-a-skeleton)) |
| `fx` | What the skill sounds like and how it moves the camera. Each has a `kind` (`TRAIL`, `GLOW`, `RING`, `SPARKS`, `SHAKE`, `ZOOM`, `GLYPH` and others), at the player or the target, from `from_ms` for `for_ms`, with a color that sets the pitch and tints the hotbar |
| `art` | What the skill looks like, in the same message as `fx` with other kinds (`BRUSH`, `SNOWFLAKE`, `RIFT`, `LETTER` and others). An art also has `stay_ms`, the time it takes to settle and dissolve after `for_ms`, `drawn_ms`, the time in which its outline is drawn first, a list of `shades`, the `piece` it throws how far `ahead` it is, and how `high` as a share of the height of the target. An art without a color takes that of the player. The client hash leaves it out |
| `stop_ms` | How long the move holds still at the moment of the hit, which gives a blow its weight |
| `element` | The element of the skill, by the id of its part, such as Fire (4), whose colour the ribbon behind the weapon's tip glows in. A skill without one leaves a faint white ribbon, and a designed skill takes its element's. The client hash leaves it out |

[Graphics](figures.md#skill-art) describes how the art is drawn, and [the sounds](sound.md#sound-effects) come from the fx.

### An example

Thrust is a starting skill that lunges into a stab 2.4 m long, landing 490 ms into a 1.38 s cast for
35 damage and a 0.25 m push. Its move has five keys, and its five fx are what it sounds like. Its art is
a needle of light through three rings of air, with a star of spikes, splinters, a shock and a short light
where it lands.

```protobuf
--8<-- "data/skills.txtpb:thrust"
```

### Adding a skill

1. Add a `skills` entry with the next free id, its `level`, `cooldown_ms`, `effect` and `look`.
2. Have a trainer teach it, by adding its id to the `teaches` of a kind of NPC in `npcs.txtpb`, or
   list it in `starting`.
3. Run `scripts/po.py` for its name, and translate it in `client/assets/po/ro.po`.

The servers and the client refuse a file whose skills break these rules (`common/content/skills.cc`).

| Rule | Why |
|---|---|
| A skill has a `level` | Without one it would be everyone's from the start |
| `hit_ms` is at most `cast_ms` | A skill lands before it's over |
| `blows`, `strides` and the move's keys go forward in time and end within `cast_ms` | A swing's are checked against the weapon's time instead |
| A variant is as long as the `move`, and a `repeat` plays entries there are | The blow of a variant lands with that of the move |
| A `push_chance` is from 0 to 1 | It is a share of the hits |
| A `blast` goes with neither `all` nor `weapon` | It has a target to be around, and a reach apart from the weapon's |
| The `spots` go forward in time within `cast_ms`, and the last alone is `home` | The player ends in their place |
| `hops` goes with a target and damage alone, and has a spot for each blow and one for the way home | Each blow lands from a separate spot |
| A skill `replaces` ids that are gone, each named once | A saved player gets one skill for it |
| `starting`, `attack`, each `next` and the `fishing` poses name skills that exist | |
| A `GLYPH` fx cuts a letter of `common/content/glyphs.cc` | The client couldn't draw another, and would leave it out of the skill |
| An `art` lasts longer than 0 ms, and a `LETTER` is one of the same glyphs | It would be over before a frame showed it |
| A part's `id` is from 1 to 255 | A designed skill's id holds its parts' ids, a byte each |
| A beat's `id` is from 1 to 31, and its keys, blows and strides go forward in time and end within its `ms` | The id of a skill made of moves has five bits for each |
| A beat's blow has `damage` and `reach` | The effect of the made skill adds them up |

A skill without its `effect`, its `move`, its `variants`, its `casts`, its `spots` and its `art` goes into the content hash, which
makes a new name or icon a client rebuild, while damage, reach and timing change with a restart of
the world servers ([Content](content.md#client-hash)). A server takes a client whose moves or art
differ from those on the server, since they change the picture alone. The parts go into it the same way. The
`fishing` poses go in whole, which makes a pose moved to another skill a client rebuild too.
