# Figures and moves

People and monsters are meshes that the client builds on a rig, and their moves are poses in data. This page has
how they are built, dressed, moved and lit up by their skills. [Figures and the rig](characters.md) has the
content files behind them.

## Characters

Players are drawn on a custom skeleton, with an idle, walk, run, death and the skill moves (see
[Moves and fx](#moves-and-fx)), stored as numbers in
[data/rig.txtpb](../data/rig.txtpb), which keeps all that's needed to draw them
in the repo.

#### The rig

- Joints have a parent and a position in metres on the figure's axes, arms out to the sides. The
  hips carry three spine joints, the neck and the head, and per side the collarbone, shoulder,
  elbow, wrist, hip, knee, ankle, ball of the foot and toe tip. Lengths are an adult's, as shares of
  the height, and left joints can be mirrored onto the right.
- A build (Slight, Broad, Strong or Heavy) moves some joints and their children, such as wider
  shoulders, and scales the body's radii by the `girth` (chest and neck), `belly` (belly and hips,
  rounder front to back) and `limbs`. The belly narrows to the `girth` at the chest, which keeps the
  body inside a coat. A player has the build chosen at character creation, and a
  character from before the choice gets one picked by id from the first `builds_by_id`. The four
  stand 17 cm over the rig, with 14 of them in the legs, while a skeleton keeps the lengths of the rig.
  `client/figures/rig.cc` makes a raylib model per build, a bone per joint, resting unturned.
- The stance is a key that turns the arms down, with the sword hand turned to point the blade
  ahead. The idle (breathing, looped) and the death (jerk back, double over, sit
  down hard, roll onto the back) are moves over it. A key that puts a body part under the ground is
  lifted out of it. The right hand is turned back in line with the forearm while the figure stands, and
  on a walk or a run while it is empty (`RestHand` in `client/figures/characters.cc`). A weapon that
  stays drawn, as an NPC and the character page have it, points up to 50 degrees lower at rest
  (`LowerWeapon`), less with a long blade, whose tip stays over the ground. A polearm or a staff stays
  upright.
- A standing figure plays the stances and fidgets of the kind and, after a fight, a ready stance over the
  idle, picked by the id and the time it has stood ([Idles](characters.md#idles)). They are posed per frame
  (`Rigging::Pose` in `client/figures/rigged.cc`), in the order of the diagram in
  `client/figures/rigged.h`, with the feet and the hands placed by inverse kinematics.
- The walk and the run are parameters, which set the speed, the step time and the share of it a
  foot is down, foot lift, stance width, hip drop, bob and sway, lean, hip and chest turn, arm swing,
  and heel and toe roll.
- The walk backwards (`back`) has parameters as well. It is posed as a walk ahead and the frames are baked in
  reverse, which lands the toes first and rolls onto the heel, as people do when they step backwards.
- A planted foot moves back at the server's speed, staying fixed on the ground, then lifts and swings
  forward, and the middle of the time down is where the forward and backward reach are equal. Legs
  reach the feet as two fixed-length bones bending at the knee, in the plane of the hip, the ankle
  and the foot direction. Past most of the leg's length the foot falls short, more the further out,
  which straightens the knee smoothly. The sword hand bends back with the elbow, keeping the
  blade pointing ahead.
- The `armed` move of the walk and the run comes on top while the right hand holds a drawn weapon other than a
  polearm or a staff. It turns the arm, the forearm and the hand inwards as the arm comes up, 48 degrees in all
  on the walk, which carries the blade across the front of the body, and lets go as the arm falls back. A
  weapon in the left hand moves as the mirror image, half a cycle later.
- The rig's `legs` name the joints that walk, the players' rig a left leg and a twin. Another
  rig, such as the Wildcat's, has more legs, which land when the `lands` of the gait say, as shares of
  the cycle, such as the hind legs at 0 and 0.5 and the front legs at 0.25 and 0.75, a cat's walk.
  Without them, a leg lands half a cycle after the one before. A `backward` leg bends the other way,
  as the elbow of a cat's front leg does, and a leg's `bend` points the knee where it says, such as
  up and out on the scorpion's eight legs and the salamander's four, the twin's out to the right. A
  gait's `move` loops over the cycle, on top of the numbers, which sways a tail as the cat walks and
  swings the salamander's body from side to side.
- On load the client bakes the motions at 60 frames a second into raylib clips, played and blended
  like a model's. A monster stands at the `height` of the look, scaled from the rig's, and plays the walk
  and run faster or slower to keep the feet still on the ground at the speeds of the kind.

![A walk with the sword drawn, without the armed move in the upper row and with it in the lower one](screens/sword-walk.webp)

![The Slight, Broad, Strong and Heavy builds side by side](screens/builds.webp)

#### Figures

A figure is made of parts in [data/figures.txtpb](../data/figures.txtpb), which
are round-ended limbs between rig joints, low-poly balls at a joint, shells through rings, sheets and rows of feathers,
mirrorable left to right. The client builds them at the rest pose with all corners of a limb or a ball
bound to one bone, which poses them rigidly, like a jointed doll. The content checks refuse a part on
a joint the rig lacks.

- A shell is a surface through elliptical rings, which draws what limbs and balls are too round for,
  such as the plates, sleeves, collars, skirts and boots of armor (`client/figures/shells.cc`). It
  covers a sweep of degrees around the way it faces, or closes into a tube, and can be split into
  overlapping lames with a rim, a ridge, pleats and straps with buckles and studs, all from fields of
  the part.
- The legs and the arms of the body and of most clothes are shells that narrow from the hip to the ankle and
  from the shoulder to the wrist. A knee is a separate patch in a darker shade, on rings that share the motion
  of the thigh, and a limb from the shoulder joint to the upper arm closes the gap between the arm and the
  chest.
- A hand is a shell with flat sides for the palm and four fingers, and two limbs for the thumb. Gloves have
  the same shape 4 mm larger. The four fingers bend as one at two joints, `Fingers` and `Fingertips`, with
  the `Thumb` as a third (`client/figures/fingers.h`). The rings of the shell go to the joint that is nearest
  along the hand when the model is built (`OntoFingers`), which covers the gloves of `items.txtpb` and the
  bones of a skeleton as well. `Curl` closes the fingers from 16 and 24 degrees at ease to 88 and 92 round
  the hilt of a weapon, the grip of a shield or the reins of a mount, and folds the thumb over them. They
  open as the weapon goes to the back.
- A ring of an open shell can have a `sweep` with a separate angle in place of that of the shell, which narrows the
  opening on the way there. The raised hood is one shell of ten upright rings, from a ridge 14 mm wide over the
  crown to the shoulders. The opening comes to a point over the brow and closes to 20 degrees at the throat.
- A ring of a shell can share the motion of a second joint, which bends a sleeve at the elbow without
  a gap. A ring that is `split` gives the left half to the left joint and the right half to the right
  one, which has the skirt of a coat follow both thighs.
- A sheet is folded paper (`client/figures/sheets.cc`), made of flat facets on one bone with a color
  for each side and thin lines on the front, along `along` or the first edge of each facet. Two sheets that share an
  edge with a joint on it have a crease there, which opens and closes as the joint turns. A side in the shade keeps
  the share `sheer` of the lit color, as paper lets light through. The alpha of the mesh holds it, from 192 to 247.
- Plumes are a row of feathers (`client/figures/plumes.cc`) along a curve through two or more roots, which each have a
  joint, the tip of a feather there and the width. A feather takes the place, the length and the turn from the two
  roots beside it, and follows both of their joints, which slides the feathers over one another as a wing closes.
  The color fades to a `shade` at the root, and a `line` in the color `edge` is on the edge that shows. A row with
  `cover` has shorter feathers with an upper side alone, and lies on the row below it. The outline of a sheet or a
  feather takes the ink of the look, and the inside of it keeps to the lines it has.
- A skull (`client/figures/skull.cc`) has a cranium that narrows at the temples, sockets and a nose cut into the bone,
  cheekbones, two rows of teeth and a jaw. The bone is a distance field that surface nets mesh once
  (`client/figures/contour.cc`, which the bodies use too), and the `size` of the part scales it. All skeletons have
  one.
- Body parts are white, tinted by the skin. The file lists skins, eyes, mouths, hair colours and hairstyles (Short
  to Bald), one of each chosen when [making a character](gameplay.md#making-a-character).
- Eyes are flat polygons on the face (`DrawFace` in `client/figures/figures.cc`), an olive, a rectangle or a
  polygon of nine corners. A mouth is one polygon, or none, cut in two at the middle of the face. The brow and
  the line under an eye taper and bend round the head in three pieces, and they start at the upper and the
  lower edge of the shape, which lets one pair of lines fit all shapes. Eyes and
  mouths lie 2.2 % and lines 2.8 % of the head's radius off the skin, which is more than the flat faces are inside of the
  round head. The pieces join the mesh of the clothes and the hair (`Outfits`), which keeps a figure at one draw
  call.

  ![Four faces without a mouth, with a full one, a straight one and a smile, under olive, rectangular and round eyes](screens/faces.webp)
- The `ridge` of the head brings the middle of the face forward to an edge from the forehead to the chin, by a
  tenth of the head's radius at the nose and less on the forehead, where the hair lies. The ball of the head is cut
  there and at the ears, and the `half_color` of the face is multiplied into the left half, which shows the middle
  of the face from the front, where the print style has no shading for it. Corners on the edge take the normal of
  their side, for light that differs between the halves.
- `head` in the file gives the outline of the head, with half widths at the temples and the jaw, the
  distance from the middle to the top, chin, face, back and nape in radii of the ball on the head
  bone, and exponents that flatten the top, the face and the chin. The `size` scales the head about the joint, with
  the ears, hair and hats, and `raise` lengthens the neck. With the longer legs of the builds in `rig.txtpb`, a
  person stands a little over six heads tall. `HeadShape` in `client/figures/head.cc` is a
  map of the space around that ball, scaled along each ray from the middle and faded out at 1.9 radii,
  and the corners of the body, hair and worn items go through it as their meshes are built. Hair and
  hats are therefore made for a ball and fit all outlines.
- A hairstyle with `locks` is laid by `Grow` in `client/figures/hair.cc`, in units of the head's radius. It has one to four
  layers of locks, from 7 to 30 each, and a style takes 1,600 to 2,500 triangles, with 1,200 more for a beard.

  ```
        crown                 a root lies between the parting (0) and the
    front ._._. parting       hairline (1), at the `at` of the layer
      .-'  | | '-.
     /  \  | |  / \           a lock goes on in that direction along the
    |    v v v v   |  hairline  scalp, over the layers below, until the head
     \   . . . .  /            faces down more than `hug`, and then falls
        tips at `ends`, `uneven` by lock
  ```

  A lock is a ribbon with a raised back that tapers to a tip. The path stays outside of the head, the layers under
  it and the shoulders of the body. A cap under the locks closes the gaps between them. A style can tie the hair to a
  `tail` of loose locks or a plait, and have a `beard`. All corners are bound to the head bone. Each style is laid
  once for all builds, within a few milliseconds.
- `ToneOf` gives locks a brightness from 86% to 108% of the color of the hair. The id of a character picks one of four
  ways to do it, for two people with the same hairstyle and color to differ.
- `FlatHair` in `client/shaders/flat.glsl` draws the hair and the beard matte, with strands in a darker and a lighter
  tone that run along the lock, and a dark line at the edges, which tells it from the next. The alpha of a corner has
  the place across the lock for that. Strands and lines fade out from 10 to 24 m from the camera.

  ![The twelve hairstyles in two rows of six, each from the front and from the back](screens/hair.webp)
- Looks are indices that clients wrap to the list lengths, which draws an out-of-range index the same
  on all clients (`FeaturesOf` in `client/figures/animator.h`, `Characters::For` for the build). A character
  from before the choice has them picked by id (`FeaturesOf` in `common/content/figures.h`).
- An item's look can have parts, worn over the figure in their colors, or in the color of an NPC's kind for a dyed
  item such as the Linen Shirt (see [Items](items.md)). `Characters::GarmentOf` builds the mesh when somebody first
  wears the item, for that build of the body alone, in 1 to 6 ms on an M4 Pro.
- The world sends what each player wears. The client alone draws clothes where a body or legs are bare, which keeps a
  new character, a bot or a viewer in the stream's town out of bare skin. They are the Plain Jacket for a player, the
  Linen Shirt for an NPC and the Cloth Trousers for both.
- The color of a player, which their petals, strokes and light take, is the `tint` of what they wear on
  the body, or of the Plain Jacket when it is bare (`ClothColor`, `client/figures/animator.h`).
- NPCs take skin, hair and clothes from their kind in the NPCs file, and their build from the kind's
  id (see [NPCs](npcs.md)).
- A figure casts a shadow in the sun's shadow map (see [Post-processing](shaders.md#post-processing)), posed
  as it's drawn, and has a soft dark patch at the feet, which is darker when shadows are off.

#### Swords

Players hold their weapon in the main hand (see [Items](items.md)). `client/figures/swords.cc`
builds swords in code, in the proportions of a sword by Quaternius. A sword has a pommel, a wrapped
grip, a guard with a central wedge, and a bevelled blade narrowing to a point.

- An item's look can set the blade's length, width, swell and point, the guard's width and end
  bend, the grip's turns and the colours, which shapes the Ash Blade and the Bone Sword. The item's
  tint goes over the colours.
- A `curve` bows the blade back toward the spine by that share of the length at the point, as a
  sabre's, with a thick back in the steel's colour and the edge's colour on the outer bevel alone,
  which shapes the Sabre.
- A `crystal` replaces the forged blade and hilt (`GrowSword`, `client/figures/crystals.cc`), which
  shapes the Crystal Sword. The [next section](#crystal-swords) describes it.
- The same file turns a potion's flask (`ForgeFlask`) and makes a bone (`ForgeBone`) for the bag's
  pictures, from an item's `flask` or `bone` ([Items](items.md#how-an-item-looks)).
- The sword is scaled to the length in the file (a metre for the first) and held at the grip point
  (a sixth of the way up), placed each frame along the knuckles of the right hand bone, blade out
  past the thumb and leaning a little towards the fingers.
- A second sword, worn in the off hand, sits in the left hand bone as the mirror image of the first,
  which leans it towards the fingers of that hand, and the copies a fast move leaves behind hold it
  as well.

- A shield in the off hand stays upright in front of the forearm (`OnArm` in
  `client/figures/slings.cc`). It faces away from the arm that hangs, and turns by up to 37 degrees
  toward the front as the forearm is held out ahead, which has it face an enemy on guard.

#### Shields

`ForgeShield` in `client/figures/shields.cc` builds the `shield` of a look from a board that curves
around the arm, 8 planks wide, with a rim around it. Each plank has a tone of the color of the face.

![The Ash Shield and the Bone Shield on a back, over a sword](screens/shields.webp)

| Part | Made from | Fields |
|---|---|---|
| Board | The outline of a kite, pointed at the foot with ears at the upper corners, or of a tower, broad down to the foot | `shape`, `width`, `bulge`, `face`, `back` |
| Rim | A bar around the outline whose thickness varies by up to a third | `rim`, `steel` |
| Spine and ribs | A knobbly bar down the middle, with pairs of ribs that hang from it to the rim | `ribs`, `steel` |
| Horns | One at each upper corner, which rises out of the rim and darkens toward the tip | `horns`, `steel` |
| Boss | A disc of seven sides with a spike | `boss`, `steel` |
| Cracks | A jagged line from an upper corner to the foot with smaller ones that fork from it, which glow as an edge does | `cracks`, `edge`, `glow` |

#### Crystal swords

`GrowSword` builds a sword whose look has a `crystal` from two primitives. A shard is a flattened
crystal with six sides and an oblique tip, and a root is a bar that thins to a point.

| Part | Made from | Fields |
|---|---|---|
| Blade | A shard with five growth steps, where the outline steps in on one side and then on the other | `blade`, `width`, `point`, `crystal.depth`, `crystal.uneven` |
| Core line | A narrow facet along the front and the back ridge of the blade, in the color of `edge` | `edge`, `glow` |
| Cluster | Smaller shards at the foot of the blade, the longest nearly parallel to it and the shortest leaning out by about 50 degrees | `crystal.shards` |
| Hilt | Three twisted strands round a crystal pommel, two branches for the guard, and roots that climb the foot of the blade | `guard`, `droop`, `wraps`, `hilt`, `wrap`, `crystal.roots` |

- The color runs from `steel` at the guard to `crystal.tip` at the tip. Each facet has a tone of the
  color, dark on the broad facets and light on the narrow ones, with a random offset per triangle.
- `crystal.seed` seeds the random numbers, which come from `Hash` in `common/terrain/noise.h`, so that
  all clients build the same mesh. Another seed gives another sword with the same proportions.
- The core line glows as an edge does (see [Weapons](#weapons)). The other facets take the light of the
  scene, which leaves the blade dark at night around the line.
- The item picture has a separate mesh (`GrowSwordForPicture`), 1.8 times as thick, with at most four
  shards and less contrast between the facets, since `print.frag` inks a line wherever the color changes
  by more than about a quarter.
- A crystal sword has about 1,500 triangles, where a forged one has 600 to 800.

#### Weapons

`client/figures/weapons.cc` forges the other weapons an item's look can have, a `polearm`, an `axe`,
a `mace` and a `staff`, and a sword's `curve` bows the blade into a sabre. Each runs from the foot
at y = 0 to the top at the look's `length`, in metres, so that a head keeps the same size while the
shaft under it grows, and each part the look leaves out takes a plain weapon's value from `Filled`
in `common/content/weapons.cc`, which the content checks also go by
([Items](items.md#how-an-item-looks)). The steel of the heads is built from sheets, rows of points
from a thick back to an edge of no thickness, whose last stretch takes the edge's colour, and the
shafts are bars of rings, as the sword's grip is.

| Look | Parts | Plain |
|---|---|---|
| `polearm` | A shaft with `bands` spread down it from the socket, 12 cm apart at most, a tapering `socket`, a `butt` cap that turns into a spike when longer than the shaft is thick, a `tassel` of strands round the socket's foot, and a head, a `HEAD_LEAF`, a `HEAD_BROAD` blade, a four-sided `HEAD_SPIKE`, a `HEAD_HALBERD` spike with a blade on the edge side and a hook behind, or a `HEAD_GLAIVE` blade curving back | A leaf 34 cm long and 10 cm wide, a 3.4 cm shaft, two bands, a 5 cm butt spike |
| `axe` | A haft with a knob and `wraps` at the foot, an eye of steel at the top, and one blade, or two back to back with `blades: 2`, whose edge is `bit` tall, stands `reach` out, bows out by `curve` and hangs a `beard` below, with a `spike` or a short poll behind one blade | One blade, a 24 cm bit 17 cm out, a 5 cm beard, six turns of wrapping |
| `mace` | A haft with a pommel, `wraps` and a collar, and a head, a `HEAD_BLOCK` with flaring faces, a beak behind it with one or two `points` and a spike on top past two, a `HEAD_FLANGED` core with `points` flanges, or a `HEAD_SPIKED` ball with one spike up and the rest spread by the golden angle | A 20 cm block, a 10 cm flanged core with six flanges, a 12 cm ball with fourteen spikes |
| `staff` | One to six `strands` twisted `twist` times round each other, one strand wandering a little when it doesn't twist, `knots` bulging along them, a cup, and `prongs` curling up round a `GEM_ORB` or a six-sided `GEM_CRYSTAL` | An 11 cm orb, one strand, two knots, three brass prongs, a glow of 1.5 |

- A staff's gem is a separate model, drawn with the cube shader's emission at the staff's
  `glow`, which lights it past white in the gem's colour for the bloom to spread, by day or night. A
  copy that a fast move leaves behind draws it in the copy's colour alone.
- The look's `grip` places the hand, a third of the way up a spear and near the foot of an axe or a
  hammer's haft, and `raise` turns the weapon up from pointing ahead, away from the fingers,
  which the stance turns down. A sword, an axe and a mace lean 20 degrees down, as the first sword
  did, a polearm rises 25 degrees, which puts the head by the player's shoulder and the butt behind
  the heels, and a staff rises 70 degrees to stand upright, held two fifths of the way up so that
  the foot clears the ground. The Greatsword rises 15 degrees, which keeps the 1.75 m of it off the ground as the arm
  swings.

- A look with a `second_grip` is held by the left hand as well while the weapon is drawn, on guard, walking,
  running and in the skills that swing it, which are those with a `TRAIL` or an effect `at: HARVEST`
  (`Characters::HoldWithBoth`). A skill whose `move` has `tracks` for the left hand keeps them.
- Where the second grip is out of reach, the left hand slides along the haft up to 11 cm from the right one, and
  the right arm brings the weapon nearer by up to half the length of an arm. A monster keeps a weapon where
  the swing has it.
- The left hand lets go for a shield or a second weapon, at rest, on a mount, in the air, in the water, for a
  spell and as the weapon goes on the back.

![The Greatsword, the Halberd, the Crystal Staff and the Pickaxe in both hands, on guard, on the run and in a swing](screens/two-handed.webp)

- `glow` on a sword, a polearm, an axe or a mace lights the faces in the edge's colour, which
  `ForgeGlow` splits from the rest by their colour, and the client draws them with that much
  emission on top of the light, as it draws a staff's gem, so that the bloom spreads them. A mace
  takes the `edge` colour on the points of the spikes, the rims of the flanges and the striking faces of the block.
- `tint` multiplies all of a weapon's colours, the gem's too.
- The bag's picture of a polearm or a staff shows the top 1.3 m, the head and the shaft under it,
  where the whole of a long one would be a thin line, and draws the gem lit as the rest, since the
  picture has no bloom to spread the glow.
- Saving `items.txtpb` while the client watches it builds the weapons again, as `Renderer::Reload`
  holds each item anew, and the bag's pictures are drawn again by `ItemPreviews::Reload`.

#### Movement

The server decides facing and whether a player stands, walks, runs or walks backwards, at the clip speeds,
which keeps the feet from sliding. A monster moves at the `walk_speed` and `run_speed` of the kind, when it has
them, and the clips keep up. The client smooths positions between server ticks.

| | |
|---|---|
| Walk | 2.2 m/s |
| Run | 5.2 m/s |
| Walk backwards | 1.32 m/s |
| Blend between clips | 0.25 s |

![A player runs over the dunes of the Ashlands with a foot on the ground](screens/run.webp)

#### Where people look

People turn their heads to whoever comes near (`Attention`, `client/figures/attention.h`). It runs on the client,
once a frame after the figures have their places, and adds to `Figure::glance`. A quarter of that turn is the chest's
and the rest the head's.

| Who | Looks at | While |
|---|---|---|
| Townsfolk | The nearest player | Standing or walking |
| Players | Their target, or else the nearest player or NPC | Standing, without an emote, a harvest or a rod in the water |

- A look begins within 5 m (`kNotices`) and ends past 6.5 m (`kLoses`), or once someone else is 1.5 m closer. Without
  that gap a head would flick between two people at the same distance.
- They see 110° to each side (`kSees`) and turn their heads up to 57° (`kTurns`).
- The first look takes 5 s. After it they look away for 6 s and back for 2.5 s, since being stared at is uncanny. A
  target is watched all the time.
- They look up 0.15 to 0.75 s after someone comes near, by their id, and a square full of people doesn't turn
  as one.

#### Held poses

A figure holds a pose for several frames, which drawn films do to save drawings and which gives a game the
look of stop motion. Animators call it limited animation. The figures take 12 poses a second
(`kPosesASecond`), which is a pose for five frames at 60 fps and which a film at 24 frames a second calls
animation on twos.

`HeldPoses` (`client/figures/held_poses.h`) keeps the clip times, the blend, the lean and the weapon's
way to the back of each figure, and hands the same ones to the drawing code until the next pose is due.
Position and yaw change on each frame, as do the camera, the trails of blades and the cloth of cloaks,
since a held position would read as lag. A new motion, a new cast, a new [spot](skills.md#spots) and a landed hit start a pose at once.
The controls answer in the frame of the key press, and the pose of the contact is among those shown.
The figures start at different points of a step by their id, and a crowd doesn't change pose in one
frame. Sounds follow the smooth times.

#### Swimming

`Immerse` in `client/figures/animator.cc` tells from the ground and the player's height whether a figure
wades, swims or dives, and counts the strokes in cycles. [Swimming](movement.md#swimming) has the rules of
the simulation. The rig (`data/rig.txtpb`) has a loop for each way to swim.

| Loop | When | What it shows | Cycles a second |
|---|---|---|---|
| `tread` | Standing still | Upright with the shoulders at the surface, hands that scull under it and legs that circle | 0.45 |
| `swim` | The walking speed | A breaststroke, with a glide in which the body sinks a little and the legs drift | 0.5 |
| `crawl` | The running speed at the surface | Arms over the water in turn, a body that rolls, and a face that turns to breathe | 0.8 |
| `dive` | The running speed under water, or a steep way up or down | Hands together ahead of the head, and a wave that starts in the chest and ends in the kick of both feet | 0.75 |

- The keys of a loop stand upright, and `StrokeOf` tips the body forward by the way it moves in the vertical
  plane, up to 76 degrees in the slow stroke, 83 in the crawl and 155 on the way down.
- The simulation has the soles of a swimmer at the surface 1.3 m under it, which puts the water at the ribs of somebody
  upright. Who stays in place hangs up to 0.25 m lower, with the shoulders at the surface, and less over a bed that is
  nearer than that (`Figure::hangs`).
- `StrokeOf` weighs the loops by the speed, the motion and the depth, and `Mix` in `client/figures/moves.cc`
  turns the joints between them. All loops share one count of cycles, which has a change of stroke go on
  from the same part of the cycle.
- The loops go from key to key at an even speed (`LINEAR`) where a limb passes through, and pose at the end
  of the kick, the catch and the breath, which is what 12 held poses a second show.

Swimmers ride up and down with the waves (`Renderer::Float`), and a diver less so the deeper they are. The
height that the server knows stays the same.

| What the water does | Where |
|---|---|
| A ragged sheet of water that leans outward and falls back, with a few drops, gone after half a second, as a swimmer starts to swim, dives, comes up, kicks hard or lands in the water from a jump | `Splashes`, `client/scenery/splashes.h` |
| Two rows of thin arcs in a V behind a swimmer, along the way they came, and rings around those who tread or wade | `Wake`, `client/scenery/wake.h`, drawn by `sea.frag` |
| Bubbles that rise from a diver's head to the surface | `Splashes` |
| Spray behind the claws of a mount that flies as low as it can over deep water, with the V of a swimmer behind it | `Splashes`, `Wake` |
| What is under the surface, in color, light and shade, which wobbles, takes the tint of the liquid and fades with the depth | `submerged.vert` and `submerged.frag` |

- A splash has a foot in the color of the water and pale tongues of uneven heights over it. A swimmer who
  comes up throws three separate tongues, with a gap before the face. The splashes, drops and bubbles are
  solid triangles in one mesh, drawn with the shader of the land before the sea. They take the inks and the
  lines of the print as the land does, and new shapes come at the rate of the held poses.
- The sea is as clear as it is shallow, seen from above. At less than 17 degrees to the surface `sea.frag`
  makes it opaque by degrees, since a line of sight that clears a shoal goes on to a bed far behind it.
- An arc of the V is the part of a ring where it touches the V. A ring grows at 0.7 m/s, and behind a
  swimmer of speed v it touches at an angle of acos(0.7 / v) off their course.
- `Float` leaves the surface around a swimmer as a plane in `Figure::water`, by which `submerged.frag` leaves
  out what is over the waves.
- The parts under water are drawn after the sea from the matrices that the figures were drawn with. Their
  vertices keep their places on the screen and take the depth of the surface, which has a bridge or a bank
  before the water hide them. The depth of a plane is exact between the corners of a triangle, and
  `submerged.frag` subtracts an offset from it, which is 8 cm at the surface and a third of that 3 m behind
  it. An arm hides the chest it crosses by this, and trousers the skin a centimeter under them. From 8 m on
  the offset grows by the square of the distance, as the steps of the depth buffer do.
- They are drawn twice, into the depth buffer alone and then in color, and the nearest part blends over the
  sea once. The light loses what the deep color of the liquid lacks, which a meter of water in the Meadows
  does with 57% of the red and 37% of the green, while lava takes the blue. A part shows a third as well as
  at the surface at 2.6 m in water, and at 0.4 m in lava and ooze (`Renderer::DrawSubmerged`).
- What the liquid hides sinks behind the surface, from 7 to 9 m down in water and from 0.3 to 0.8 m in lava
  and ooze. The ink line, which follows the depth, fades out with it.
- A mount levels the back as the water rises and swims from a depth of 0.8 m, which keeps the head and back
  out of the water until the rider gets off at 1.3 m.
- A cloak lies on the surface behind a swimmer, streams along the body of a diver, and hangs down in the water
  behind a character who stays in place.

#### The view from under the water

The camera goes under with a diver who is more than 0.9 m down, and comes up again at less than 0.45 m
(`FollowCamera::set_dive`). It keeps 0.55 m from the surface on both sides, which is more than the waves
move it, and passes through once each way. Under water it is at most 6.5 m from the player, and nearer where
the bed rises behind it. It stays over lava, which is opaque.

`Underwater` in `client/scenery/underwater.cc` works out the atmosphere for a camera under the surface.

| Part | Under water |
|---|---|
| Fog | From 1 m to 26 m, in the color of the land's `sea`, with the hue that the hour gives the inks, darker with the depth |
| Light and inks | Halfway to the color of the water |
| Light on the bed | A slow net of thin lines (`light_net.glsl`), which breaks up with the depth, ends 13 m from the eye and nearly goes by night |
| Lamps and fireflies | Left out, since their pools of light lie on dry ground |
| The surface | Two tones, with the sky in a round window over the eye and pale edges on the waves past it |
| Shafts | Slanted beams in three flat tones, which stay where they are in the world |
| Sky, rain and reflections | Left out |

The short fog culls most of the land, which makes a frame under water cheaper than one over it.

#### Wet and burnt

A figure keeps how wet it is, up to which height, and how charred (`wet`, `soaked` and `charred` in
`Figure`). `Instances` hands them to the shader with the look of each mesh.

| | From | To | Shows as |
|---|---|---|---|
| Wet | 1 in the water | 0 after 20 s on land | Skin, hair and clothes a third darker under the waterline, with drops falling in the first 5 s |
| Charred | 1 after 0.7 s in lava | 0 after 12 s out of it | Patches of coal that shrink, with edges that glow at first |

Figures that burn, in lava or by a skill, are drawn with two tall flames behind the body, which stays dark
before them, and three small ones in front (`AddBlaze`, `client/scenery/blaze.h`). They grow with the
height of the figure. In lava they stand on the surface, grow as the figure chars, and throw embers in place
of drops. They are the same fire as in bowls and campfires ([Fire](buildings.md#fire)).

#### Wear

Cloth, armor, weapons and bone show wear, which tells one material from another and keeps a part from being one flat
tone. `Wear` in `wear.glsl` works it out per pixel from the place on the mesh before the bones, in meters, which keeps
the marks still on a figure that moves and as large on a small creature as on a big one. They multiply the colors of
the light and the shade, and fade out between 14 and 30 m from the camera, past which the shader skips the work.

![Seven players in steel, mail, cloth, cloaks and the uniforms of the factions from the front and the back, and below them a skeleton, a stag and a bone hound, with folds, mud, grease, tarnish, stains and strokes of hide](screens/wear.webp)

| Surface | Told by | Marks |
|---|---|---|
| `CLOTH` | The `surface` of the part in `items.txtpb` | Folds that run down the body in a darker tone, with a darker stroke in the deep ones, bleached patches with frayed edges, and mud in tongues up to 30 to 55 cm over the feet. Folds are fainter on white, where they would read as stains |
| `LEATHER` | The `surface` | Dark with grease in soft patches, rubbed pale in short strokes, and creased in thin broken lines across the limb |
| `STEEL` | The `surface` | A dull mirror of the sky, the horizon and the ground, by the direction to the camera, with brushed lines, tarnish that ran down, specks of rust and a few scratches |
| Weapons and shields | Color, since a blade and the grip are one mesh | Steel where there is little hue, and leather elsewhere |
| Bone | The `material` of the body in `monsters.txtpb` | Stains in two tones, more of them on what faces down, with thin cracks |
| Hide | The other bodies of creatures | Short strokes in a darker and a lighter tone, darker underneath |

- `Look::wear` in `client/render/instances.h` is the size of a unit of the mesh in meters, or 0 for a mesh
  without marks, such as a gem, a ghost and the item pictures.
- `Part.surface` in `common/content/figures.proto` says what a part is made of, and `Look.surface` in `items.proto`
  what the parts without one are, which is cloth when it's left out. A strap is leather, or cloth where it lies on
  cloth without a buckle, such as the seams of a gambeson. Buckles and studs are steel.
- An outfit is one mesh, whose tangents carry the surface of each corner to the shader. The numbers are in
  `client/figures/corner_marks.h`.

  | Last number of the tangent | Corner |
  |---|---|
  | 2 | Skin, hair and the emblem of a cloak, which stay clean |
  | 3 | Hide, bone, and what is told by color |
  | 4, 5, 6 | Cloth, leather and steel |
  | 7, 8, 9 | A cloak, whose corners move each frame. `ClothMesh` puts their place on the cut of the cloth in the other three |

#### Weapons on the back

A player who hasn't attacked, used a skill or been hit for 6 seconds puts the weapon on their back, and
the next attack or skill draws it. Each client works this out for all the players it shows, from the
motion and the health that the server already sends (`Handle` in `client/figures/animator.cc`). A player
who comes into sight has the weapon on their back from the start. A blow keeps a weapon in the hand for
another 6 seconds, and leaves one on the back where it is. Fishing takes the rod in the right hand while
the left hand stays empty. Monsters, NPCs and the character window's picture have theirs in hand.

| | |
|---|---|
| Rest before the weapon is put away | 6 s |
| Stowing it | 0.85 s, on the back after 0.51 s |
| Drawing it | 0.22 s, in the hand after 0.09 s |

- `Stow` in `client/figures/slings.h` keeps one number per hand, from 0 with the weapon in the hand to 1
  with it on the back, and an attack that comes halfway turns it round from there. A draw is blended into
  the skill's wind-up and is over before the first blow of each skill, which a test checks against the
  skills file. The server times the hits as before.
- The weapon moves along a curve round the shoulder, which starts at the place in the hand and ends at
  the place on the back, and the arm is bent to follow it (`Reach` in `client/figures/moves.cc`). A
  test follows each weapon in the items file along the way and checks that it doesn't jump.
- `OnBack` in `client/figures/slings.cc` places a weapon by the length, the width and the thickness of
  the mesh, which gives a new weapon a place without extra work.
- A leather strap with a buckle carries the weapon, over the shoulder where the hand takes it and past the
  other hip, and two bands hold the weapon to it. The strap stays on while the weapon is in the hand. A
  second weapon has a second strap, which crosses over the first, and a shield hangs without one.
- `BaldricRound` in `client/figures/baldrics.cc` fits the strap to a build and an outfit. It cuts the
  triangles of the torso and the clothes with the plane of the strap and lays the leather on the convex
  outline of the cut, which bridges the hollows of the body as a tight strap does. The bands go around the
  blade or the haft in the same way. A cloak hangs over the strap.
- The strap follows the bones of the clothes under it, averaged along the way, and joins the mesh of the
  outfit in `Outfits`, which draws it in the same call.

| What | Place |
|---|---|
| A sword, an axe, a hammer or a morning star | The grip over the right shoulder and the head by the left hip, 34 degrees from upright |
| A greatsword | The same, 10 cm higher and leaning farther, which holds the tip 32 cm above the feet |
| A weapon in the left hand | The mirror image, with the grip over the left shoulder, on top of the first |
| A spear, a halberd, a staff or a fishing rod | The head up over the right shoulder, 42 degrees from upright |
| A shield | Upright in the middle of the back, over the weapon, whose hilt and tip show past the rim |
| A weapon on a rider | At least 55 degrees from upright, which keeps it off the horse |

- `RearOf` measures how far each build and each piece of clothing reaches behind the spine, at the chest
  and at the waist, and the weapon lies just outside the farthest of what the player wears.
- A weapon lies over a cloak, and the cloth is held under it (`Back::Pull` in
  `client/figures/cloaks.cc`). Beside the weapon the cloth still goes round an elbow that swings back.
  On a mount, the part of the cloak that hangs lower than the weapon is free to stream behind.

## Drops on the ground

What a monster dropped is drawn with the models of the items, one mesh per kind of drop, with the shader
of the land (`DropModels`, `client/figures/drop_models.h`). [Items](items.md#on-the-ground) has how each
kind lies. `LyingDrops` (`client/figures/lying_drops.h`) moves them.

| Moment | What it does |
|---|---|
| The kill | They hop out of the monster one by one, 0.07 s apart, in an arc of 0.5 s with a turn and a half, and bounce once by 9 cm (`kHop`, `kBounce`) |
| At rest | They lie along the slope of the ground or of the floor of their storey. On earth a weapon sticks in the ground by the head, and on paving and floors it lies flat |
| A glint | A star of four points runs along the item in 0.7 s, once in 3.5 to 6.5 s, at a different time for each |
| Taken | They fly to the chest of the player who took them in 0.34 s and shrink on the way (`kFlight`) |

- A drop of an older server message, or one that fell more than a second ago, lies at rest at once.
- The places come from the server, and the hop is worked out by the client from the monster's figure,
  without rigid bodies, since the end of the hop is known at the start.
- Drops are drawn up to 45 m away, and those within 9 m of the camera's target cast shadows
  (`kDropsFar`, `kDropShades`). A frame binds the shader once and sets three matrices per drop.
- [Measurements behind decisions](measurements.md#drops-on-the-ground) has what they cost.

## Cloaks

A cloak is a sheet of 9 by 11 points (`Cloth`, `client/figures/cloaks.h`), worked out in closed form
once per frame. The shoulders carry the top three rows, and the rest hangs from them along a curve
that three damped springs bend.

| Spring | Follows | What it does |
|---|---|---|
| Lift | The air from the front, which is the wind less the wearer's velocity | Raises the cloth behind a runner, up to about 65 degrees |
| Trail | The lift | Bends the hem later than the top, which makes it swing after a stop |
| Sway | The air from the side and the turning of the wearer | Swings the cloth to the side, up to 20 degrees |

- A ripple runs down the cloth, 2 degrees high in still air and up to 7 in a gale.
- A stiffer cloak lifts and ripples less, and so does one under a weapon.
- From 11 to 17 m/s of air, which a gallop stays under and a [dash](#a-dash) goes over, the lift goes to 77
  degrees and the lift and the trail follow four to five times as fast. They take several steps per frame
  there, which keeps them stable at low frame rates.
- Points that would enter a limb move back to the surface, with their neighbors. The room they gain
  shrinks slowly, which keeps the cloth still while an arm swings under it.
- On a mount the cloth follows the animal's back and hangs over the sides.
- Behind a swimmer the cloth lies level on the water, by the weight of the swimming pose (`Torso::floats`), and
  follows the body where the shoulders turn with the arms.
- Around a character who treads water the cloth hangs loose, 17 degrees out from the body with a slow ripple
  (`Torso::treads`). The wind doesn't reach it there.
- The mesh has 37 by 23 vertices on each face, with folds that deepen toward the hem.
- A cloak is shaded as a figure (`rimmed` in `world.frag`), which has the woodblock print keep the color
  of the cloth as it keeps the colors of clothes.

![A cloak in the water, before the change in the upper row and hanging loose or following the body in the lower one](screens/cape-water.webp)

## Moves and fx

A skill's move, under the look in the skills file, is a list of keys, each a pose at a time into the
skill (`Key` in `common/content/skills.proto`).

- A key turns some of 13 joints (`Joint`, mapped to bones by `kJointBones` in `client/figures/moves.h`), or
  bones by their `bone` name, such as a cat's `Tail1`, by a pitch, yaw and roll in degrees about the
  player's left, up and forward axes, by the right-hand rule. A figure without a named bone stands
  as it is. A positive pitch bows the chest forward and swings a hanging arm back. `lift`, `ahead` and
  `aside` move the whole body in meters, for a jump or a lunge.
- Before the first key the move is the clip under it (the idle), and after the last it holds that
  key, usually the clip again, unless a turn is a whole one, as in the three turns of Stormcaller.
- The `tracks` of a hand lay it on a place that moves with another joint, by inverse kinematics after the
  keys have turned the bones (`Rigging::Grip`). Earthsplitter, Frost Nova and Phoenix Arc hold the sword in
  both hands this way.
- The content checks refuse keys that go back in time or run past the end of the skill.

| Ease | From the key before |
|---|---|
| `SMOOTH` | slowly away, slowly in |
| `SNAP` | fast away, slowly in, for a strike |
| `GATHER` | slowly away, then fast, for a wind-up |
| `SETTLE` | fast away, a tenth past the key and back, for a body that comes to rest |
| `LINEAR` | at an even speed, for a loop that goes on past the keys |

`client/figures/moves.cc` poses the clips, then turns the bones parent first, each joint taking the bones
below it along, which makes a chest turn move the arms and the head. Turns are about the axes as the
parent joints left them. raylib skins on the GPU from a bind-to-current matrix per bone, which is
recomputed.

#### Fx

A skill's fx (`Fx` in `skills.proto`) have a `kind`, a place `at` (`PLAYER` feet, `BLADE` tip,
`TARGET` feet, skipped without a target, `EACH`, one at each monster that the skill is about to hit, `FLOAT`,
where a player fishing has their line in the water, skipped while they're not, or `HARVEST`, the foot of the
plant or crystal that a player harvests, whose color the art takes unless it has a `color`), `from_ms` and `for_ms` into the skill, a `color`, a `size`
in metres, a `count` and an `up` offset. They come in two lists. A look's `fx` are what a skill sounds
like and how it moves the camera, and the `art` is what a skill looks like.

| Kind in `fx` | What it does besides the [sound](sound.md#sound-effects) |
|---|---|
| `SHAKE` | the caster's camera shakes by 0.2 m per `size`, fading out over `for_ms`. Of several casts at once the strongest counts |
| `ZOOM` | the caster's camera in by `size` metres and back, stopping short of what it looks at |
| `SPLASH` | a ring spreading `size` metres over the water and `count` drops thrown up that fall back, for a line landing and a fish biting |

#### Skill art

Each skill has one idea that a person could draw with a pencil, made of a few kinds of art laid over
one another in time. Strike is a brush stroke in the color of the player, Frost Nova is a flake of snow
under each monster in reach, and Skyrend tears the sky open on the stars behind it.

Art at `EACH` is drawn once per monster that the next blow would hit, and at the feet of the player while there is
none. In a skill that hits all around the player, art at `TARGET` is drawn at each of them too (`Fx::MarkTargets`,
`client/figures/fx.cc`).

| What | Value |
|---|---|
| When the monsters are picked | As the art starts, by the positions that the client draws (`StruckBy`) |
| How many | The 6 nearest, or 3 for the skills of other players |
| Size | `size` for a body up to 0.8 m long, and up to 2.2 times that for a long one |
| Beside a neighbor | From full size at 5.5 m to half of it, for what lies on the ground |
| While the monster moves | `LETTER`, `HOLE`, `PULL`, `ARCS` and `LIGHT` go with it, and the others stay |
| Pieces | Fewer at each, with 0.89 of `count` for two monsters and 0.63 for six |

![Frost Nova lays a clear sheet of ice with broken edges and jagged spikes under each of four skeletons around the player](screens/frost-nova.webp)

![Strike cuts from right to left, and a wave of air flies on past the skeleton that it hit](screens/strike-wave.webp)

![Heart of Stone raises a rock out of the ground, which splits open on violet crystals](screens/heart-of-stone.webp)

![Severing Moon cuts a moon with seas and craters in two](screens/severing-moon.webp)

![Earthsplitter in the Meadows, in the Ashlands and on snow, with fixed browns in the upper row and dust and stones in the colors of the ground in the lower one](screens/ground-dust.webp)

| Kind in `art` | What it draws | File |
|---|---|---|
| `BRUSH` | The way of the blade as one stroke of a brush, `angle` degrees round the player, which dries into the bristles | `arts.cc` |
| `CUT` | A stroke across the place, slanted by `angle` | `arts.cc` |
| `BURST` | `count` splinters of light out of a blow, full for a frame or two and then drawn out from the middle | `arts.cc` |
| `STARBURST` | A star of `count` spikes out of the hit in all directions, `size` across, whose sides are lit or in shade. The spikes the way of the blow are the longest | `arts.cc` |
| `SWELL` | A wave that stands up behind the path of the blade, `size` meters tall, and breaks outward over `stay_ms`, with `count` pieces thrown off the crest | `arts.cc` |
| `SURGE` | The same wave all around, in three strokes that overlap without closing into a ring. It rolls out to `size` meters over `for_ms` and `stay_ms`, stands up to `up` meters tall and carries `count` pieces on the crest, which it lets go of one after another | `arts.cc` |
| `CRESCENT` | An arc of air that leaves the blade, tilted by `angle`, and flies `size` meters ahead with two fainter ones behind it. It bends the picture behind it and dissolves over `stay_ms`, from the ends inward | `arts.cc` |
| `SCATTER` | `count` of a `piece` thrown out to `size`, which float like petals and feathers or fall and settle like stones. A `STONE` without a color and `shades` has four tones of the land's rock, mixed with the ground at the place (`StoneOn`) | `arts.cc` |
| `PULL`, `WHIRL` | `count` of a `piece` drawn in from `size` away, or carried round the player by a wind and let go | `arts.cc` |
| `WIND`, `LANCE`, `DART` | Ribbons of wind, a needle of light through rings of air, and what flies from the blade to the target | `arts.cc` |
| `SHOCK` | A wave that bends the picture behind it, leans the grass outward and rings the water | `arts.cc` |
| `PUFFS`, `FLAMES` | Dust that rolls out over the ground, in the color of the ground at the place (`DustOn`) unless it has a color or `shades`, and small fires spread over the skill's arc | `arts.cc` |
| `FRACTURE` | The ground in slabs between `count` cracked spokes, tipped `up` meters, in the color of the ground at the place, or cracks filled with gold where `up` is 0 | `showpieces.cc` |
| `SNOWFLAKE` | A flake with six arms, a different one per cast, on a clear sheet of ice with a broken outline. The tips stand up in jagged spikes of clear ice, which lean outward and are up to 1.6 times their base height toward the rim. With `drawn_ms`, the lines grow out from the middle as the blade passes over them for that long, and the ice rises after. A `count` breaks each spike into that many shards after `for_ms`, and without one they dissolve | `showpieces.cc` |
| `FIREBIRD` | A bird of fire that flies `size` meters with beating wings. With `drawn_ms`, the blade draws it in the air first, one wing and then the other, swept back round the player. The feathers, the neck and the tail grow from the line in the 0.18 s after the blade has passed them, and the bird flies off once that time is over | `showpieces.cc` |
| `LIGHTNING`, `ROOTS` | A forked bolt, and the branched figure that lightning burns into the ground | `showpieces.cc` |
| `THUNDER` | A jagged bolt out of the sky, about `size` meters wide with `count` branches, that strikes three times, with threads of the first of the `shades` wound around it | `thunder.cc` |
| `ARCS` | `count` arcs that jump to the blade and crawl along it, more of them over `for_ms`, or that run all over a target | `thunder.cc` |
| `SIGIL` | A magic circle on the ground, `size` meters in radius, with two rings, twelve Greek letters and a star that gets an edge per blow. The inner part rises around the player over `stay_ms` | `sigil.cc` |
| `RIFT` | A torn seam in the air with a night sky behind it, `size` meters tall | `showpieces.cc` |
| `MOON` | A moon with seas and craters that rises over `for_ms` and is cut in two along `angle`. The halves fall to the ground and break up there | `moon.cc` |
| `LETTER`, `HOLE`, `PACKET` | A Greek capital written a part per blow, as a tear with a night sky behind it, the black hole in a disk of light that opens inside the omega, and a wave packet that is measured into one spike for the psi | `showpieces.cc` |
| `BLOOM` | Flowers placed a golden angle (137.5°) apart | `showpieces.cc` |
| `POLYGON` | The star {`count`/3}, an edge per blow | `showpieces.cc` |
| `CONSTELLATION` | A star at each [spot](skills.md#spots) that the player has struck from, joined by thin lines as on a star chart, which all fall into the target over 0.4 of `stay_ms` | `showpieces.cc` |
| `RIPPLES` | The arc of a skipped stone from spot to spot, and rings on the ground with `count` drops under each target | `arts.cc` |
| `BAMBOO` | A stalk that grows up to each spot in the air, `size` thick, and `count` more around the target. They sway as the player pushes off, and after `for_ms` they are cut, fall outward and crumble | `bamboo.cc` |
| `GHOSTS` | A translucent copy of the player at each spot they have left, which fades over `stay_ms` | `fx.cc` |
| `FIREBALL` | An explosion of `count` lobes, white-hot at first, that swells to `size`, stands still for 0.1 s, rolls over and turns into smoke that the wind takes. The small lobes thin out from 30 m away, as the pieces of `HURL` do | `blasts.cc` |
| `INRUSH` | `count` lines of light that spiral in from `size` away, and a glint that grows where they meet | `blasts.cc` |
| `HURL` | `count` of a `piece` thrown up to `size` away, which bounce and come to rest. `CLOD` has the colors of the land, as a `STONE` has without a color, and a `SCRAP` burns with a tail | `blasts.cc` |
| `SCORCH` | A star of soot on the ground, with embers along the edge for `for_ms` | `blasts.cc` |
| `SHELL`, `GEODE` | Plates of stone that rise out of the ground and close into a ball, and the ball broken open, with the bands of an agate in the edges and `count` crystals standing in it | `geode.cc` |
| `LIGHT` | A point light on the ground and the people near it, `count` times as bright as the color and dimmer by day, with the [rays](#rays) of a heavy blow | `fx.cc`, `rays.cc` |
| `FLASH` | An impact frame for the caster alone, the whole picture in `color` and the first of the `shades` for `for_ms`, as strong as the Heavy blows setting, and left out at 0% | `combine.frag` |

- What breaks out of the ground takes the color of the ground at the place of the art, which `LandScene::LookAt` gives.
  That is the turf, sand, rock or snow of the land, mixed with the neighbor's near a border, the cobbles on the squares
  and lanes of a town, and the flagstones inside a castle.
- An art goes on for `for_ms` and then has `stay_ms` to settle and dissolve. A cast is kept until the
  last art is over, also when the player has gone on to something else.
- `Fx::Gather` works out all the art of a frame once, from the time since each cast began and
  pseudo-random numbers seeded per cast. Two casts of a skill differ, while a cast looks the same at
  all frame rates and in captures.
- What is drawn goes into two batches. `Pieces` (`client/figures/pieces.h`) are solid, low-poly shapes
  with flat faces, such as petals, crystals, slabs and stones, which are lit, cast shadows, lie in those of the land, show in the
  water and burn away from their edges like paper. Those with a `clear` above 0, such as the spikes of ice, are
  blended over what's behind them, sorted from the camera, with the far walls drawn before the near ones. They
  leave no depth and lower the outline mark of what's behind them, which keeps dark outlines off the ice. Their
  ridges are bright lines about 1.5 pixels wide at all distances, beside a deeper blue that shows them on pale
  ground. `Strokes` (`client/figures/strokes.h`) are light and
  ink, drawn last without hiding what's behind them. One shader draws all the styles of a batch, which
  takes a draw call per pass however many skills go off.
- What lies on the ground has relief from `client/figures/relief.h`, which draws a cross-section out along
  a line as flat faces of `Pieces`. The lines of a `SNOWFLAKE` are ridges of ice on faceted plates with a
  thick rim, the burns of `ROOTS` are grooves with a glowing bed between raised lips, and the spokes of a
  `FRACTURE` have lips of earth. Frost of 4.1 m takes about 1,500 triangles before the crystals
  rise, and burns of 2.6 m take about 3,400.
- Dust and stones without a color or `shades` take that of the ground where they rise, from the land's
  colors for that height. Bare ground gives the color it has, and grass gives that of dry earth.
- Ink covers what's behind it with a dark rim and a narrow bright core, since additive light on green
  grass turns green.
- `client/figures/growth.h` has the patterns that grow, as plain functions of a seed. `GrowSnowflake`
  grows one arm and turns it six times, `GrowLightning` forks a bolt, `GrowRoots` lets twigs creep
  outwards, `Crack` splits a disc into slabs that share their corners, and `StarPolygon` gives the
  corners of {n/k} in the order they're drawn.
- A shock goes to two places. `Fx::DrawBends` writes it into the heat buffer, where `combine.frag` moves
  the picture along the wave, and `Fx::TakeShocks` hands it over once per art, within 0.15 s of the start, to
  the water's ripples or to the flakes of the biome. `Fx::Press` lays the grass down under a snowflake or broken ground.
- In a crowd the casts further from the camera draw fewer pieces and burn less brightly, except for
  those of the player, and at most four casts light the ground.
- Swings and skills also leave a thin ribbon of air behind the tip of the weapon while it moves faster
  than 5 m/s, in full from 12 m/s, in the color of the skill's `element` ([Skills](skills.md)) or a
  pale shade of the player's color.
- The strokes of a letter are polylines in a box a unit tall, from `common/content/glyphs.cc`, which has
  Γ, Δ, Θ, Λ, Ξ, Π, Σ, Φ, Ψ and Ω. A letter turns sharply where the pen is lifted, and a straight stroke
  bows a little, as a wrist does. `ParseSkills` refuses a letter that the table hasn't got.

#### Rays

A heavy blow throws out light that reaches past the art (`client/figures/rays.h`), which is what a group sees of
each other across a fight. It comes from the `LIGHT` art of the skill, in the same color and at the same place, as the light
peaks. How heavy the blow is follows from the `stay_ms` in which the light goes out.

| Part | With a `stay_ms` from | What it is | Lasts |
|---|---|---|---|
| Rays | 280 | 8 to 18 straight needles in all directions above the ground, 11 m long at the most, with a white core that stays wider than a pixel from afar | 0.4 s |
| Ribbons | 330 | Two strokes of a brush that swing out to 4.3 m on opposite slopes | 0.55 s |
| Pillar | 450 | A column of 7.5 to 10 m in two flat tones that narrows to a thread, with five thin ones beside it | 0.55 s |

Thrust, Strike and Overhead Cut stay below these times, since they land about once a second. In a crowd the
casts of other players throw fewer rays, as their arts have fewer pieces.

#### Hits

- A blow that lands holds the player and the target still for the skill's `stop_ms`, longer by
  1.25 times that per meter of push and by half of it per meter of lift, up to 2.5 times in all
  (`BeatsOf` in `client/figures/blows.cc`).
- The client decides a blow lands if, as far as it sees, the target is alive and within the reach plus
  0.5 m, since it sees others a moment late. Clips then run at 1/20 speed for the hold and catch up
  over 1.5 times that length, which keeps the skill ending on the server's time (`Fx::Hold`). The strokes
  that follow the blade are held with the body, while the rest carries on.
- A hit from the server lights the monster by the shader's emission, fading over 0.15 s, and tips it
  back about the feet, away from the attacker, in 0.03 s, before it slowly comes upright
  (`client/figures/reactions.h`).
- A struck player turns pale for 0.1 s and then red, which fades until 0.36 s (`Figure::struck`). The color is
  flat in `world.frag`, since a light would leave dark clothes dark. In a flurry, the blows after the first one
  start at red.
- The chest of a struck player goes with the blow while the head and the arms stay behind (`FlinchOf` in
  `client/figures/characters.cc`), at the most from 0.05 to 0.12 s and back at 0.45 s. In the middle of a skill
  it is 60% of that. The body also rocks back about the feet and is shoved 0.2 m away from the attacker, times
  the weight of the blow in `BeatsOf`, and comes back over 0.16 s. The shove is drawn alone and leaves the player
  where the server has them, and your figure stays under the camera.

  ![Six moments of a player in dark clothes who is struck by another player, turns pale, bends back, turns red and stands again](screens/struck-player.webp)

- A blow between players starts with the frame in which it lands in the client's view. The blow of a monster starts
  with the damage from the server (`EVENT_HURT`), and comes from the nearest monster that strikes within 9 m
  (`Reactions::Hurt`). Damage without one, such as that of a fire, turns the player red without a flinch.
- An area skill reaches the players of other factions in a land with a battle (`RivalsStruckBy` in
  `client/figures/blows.cc`), with the art on those that it hits, up to six for your skills and three for those
  of others.
- A player who is hit in the middle of a skill isn't held still, because the strokes of that skill
  would run ahead of the body.
- A monster thrown up is drawn at the server's height, smoothed, and tipped the way the last blow
  sent it, more the higher it is, landing upright.

#### Crumbling away

A dead player or monster crumbles as it falls, from 0.15 s into the death move
(`Animator::kCrumbleFrom`) until 0.3 s after it ends (`Animator::kLieStill`), which the animator hands
the renderer as `Figure::dissolve`, from 0 to 1. Towers stay standing. A dead player's nameplate
goes once the body has crumbled away. A player or a monster back from the dead forms again over
0.8 s (`Animator::kRise`), as the crumbling played backwards, which also hides it for the moment the
smoothing of positions still has it where it fell.

![A tortoise, a spider and a skeleton crumble away on a meadow, with their outlines](screens/crumbling.webp)

- The world shader drops the pixels of a crumbling figure where two layers of value noise over the
  world position, in cells of 1/6 m and 1/19 m, fall under a bar that rises with `dissolve`. A thin
  band along what is left glows in the `edge` colour of the biome's `flakes`
  ([Biomes](world.md#biomes)), at four times the brightness, which blooms. The shader blends the
  dropped pixels away and leaves the depth they had, which is why crumbling figures are drawn after the others,
  and with them the monsters that a loose piece crumbles beside. The dropped pixels write an alpha of 0,
  which keeps the lines of `finish.glsl` off them ([Art styles](art-styles.md)).
  In the sun's shadow map the figure sinks into the ground in step with it, while the dark patch at the
  feet fades out.
- A player who drops out of the world the server sends, on logging out or going out of range, stays
  where it was last drawn and crumbles away over a second (`Animator::kCrumble`, `Transits` in
  `client/figures/transits.h`), or goes into the magic if they stood at a gate
  ([The magic of a gate](buildings.md#the-magic-of-a-gate)). A dead player whose body has crumbled away leaves without a trace,
  as when they respawn in town out of range, and one caught partway goes on crumbling without a
  second burst. Monsters and NPCs that drop out vanish at once, and a new land clears the players
  still crumbling.
- A player who logs in, comes through a gate or comes back to life forms the other way round, and so
  does a monster that comes back at home (`Transits::Arrive`). For 0.35 s flakes fly in from
  1.6 m around in a turning path (`Weather::Gather`), the body then forms over 1.1 s with the edges
  glowing, and the last flakes glow as they reach it. Yours waits for the loading screen to lift.
  Others form when they are first seen within 40 m of you, since one further off walked into sight.
  The client turns this on with `set_arrivals`, which leaves films and previews as they were.
- As a body starts to crumble, or a living player to leave, `Weather::Scatter` (`client/scenery/weather.h`)
  throws off a burst of the biome's `count` flakes in the `shape` that the biome sets, up the height of a body as it
  starts to fall or of a player who leaves. They have the colors of who they come from, which are a player's clothes
  or the coat of a monster (`Characters::coat`, the color of most of the body) under the tint, from a third darker to a
  third lighter by the flake. A monster's skill landing throws off a burst too, in the skill's colour, over the middle
  of the reach. The flakes set off at random through the first second and live 1.4 to 2.4 s, puffing out, rising as
  they slow and sinking again while they drift on the gusts of the wind. They start hot in the `edge` colour, cool to
  their color over 0.4 s and fade out over their last 0.6 s.
- `LEAF` and `ASH` flakes are torn scraps of three triangles (`Torn` in `client/scenery/weather.cc`). Each has a
  ragged outline and size by the seed, and a fold along the middle whose far side is 24% darker. Leaves spin and
  flutter, ash turns more slowly and lies wider open, and `DUST`
  swells into a soft glow as it drifts. `Weather` draws the bursts with the Weather setting on or
  off, dropping a burst once the last flake has gone, 3.4 s after it starts.

#### A dash

The pose of a [dash](movement.md#dashing) is the `dash` of the rig, a long lunge with the arms and the weapon
behind. `Rush` in the figure has the time since the start, which is the press for the client's player and the first
fast frame for the others.

```
  s   0        0.12          0.24       0.33   0.38
  pose    lunge held to 0.19   | back to the run |
  strokes grow with the figure -|
                 | dry out from the start on ---|
  dust    spreads to 0.16, then thins out ----------| 0.42
```

- `Streaks` (`client/figures/streaks.h`) draws four strokes of ink along the path, from 7 to 30 cm wide, at
  the heights of the shoulders, the chest, the hips and the shins. They have the color of the cloak, or of the
  clothes on the body without one.
- `Style::kInk` in `strokes.frag` is one flat tone by the light of the land, with gaps of dry bristles toward
  the ends.
- A dash that starts on the ground leaves a cloud of dust, seven puffs of 13 to 38 cm that overlap into one
  outline of 1.5 m behind the start. The color is that of the ground made lighter, with earth for grass.
- The strokes and the dust blend over what is behind them and lower the outline mark of it by the same share
  (`How::hides` in `client/figures/strokes.h`), which keeps the lines of what they cover from showing through.

#### Celebrations

A new level and a finished quest are drawn in gold, from the arts of `new_level` and `quest_done` in
`data/skills.txtpb` (`Fx::Celebrate`, `client/figures/fx.cc`).

| | Around | Arts | Seen by |
|---|---|---|---|
| New level | The player | Light that runs together at the feet, a pillar with rays, a `SURGE` of 7 m, ribbons and feathers that go up around the player, and flowers that stay on the ground for 3 s | All players nearby |
| Finished quest | The NPC who takes it, the nearest one of the kind of the giver | A `SURGE` of 4.6 m, leaves that whirl up and flakes of gold leaf | The player alone |

- An art at `PLAYER` goes with the figure and one at `TARGET` stays where it began. Other places are refused as the
  content loads.
- The wave leans the grass outward and rings the water, as that of a skill does.
- A new level is an event of the server (`EVENT_LEVEL`). A finished quest is the client's comparison of the quests that
  are done with those of the last update (`Milestones`, `client/ui/announcements.h`), which leaves out what was done
  before the login.
- The arts change the picture alone and stay out of the [client hash](content.md#client-hash).

#### Pieces that fall off monsters

A monster whose body names pieces ([Monsters](monsters.md#pieces-that-come-off)) loses them as the
health falls, and a lost piece falls as a rigid body in Jolt Physics (`client/physics/physics.h`,
[decision 0068](decisions/0068-pieces-that-fall-off-monsters-are-rigid-bodies-in-jolt-physics-which-the-client-runs-for-show.md)).
The bodies are for show, which keeps them on the client and out of the messages between it and the
servers. `Limbs` (`client/figures/limbs.h`) keeps track of them, under a different name because
`Pieces` are the low-poly shapes of the skills' art.

`Physics` is a [Facade](https://www.geeksforgeeks.org/system-design/facade-design-pattern-introduction/)
over Jolt. `Limbs` gives it a land, shapes and bodies to drop and calls it once a frame, while the
layers, the filters, the memory and the jobs that Jolt asks for stay in `client/physics/physics.cc`,
the one file that includes the library.

- `Characters::Loosen` builds a mesh for a piece from the body's parts on the joints, in meters from
  the joint it comes off at, and `Limbs::Learn` has Jolt make a
  [convex hull](https://algs4.cs.princeton.edu/99hull/) of the corners of that mesh, rounded by 4 mm.
- `Limbs::Update` runs once a frame after `Reactions::Apply`. It compares the health of the
  monsters with the shares of their pieces and drops a body at the placing that `Characters::BoneAt`
  gives the bone in the pose about to be drawn, which starts a piece where it was drawn the frame
  before.
- `Characters::Draw` shrinks the bones of a lost piece to a point in the skinning matrices, which
  leaves the piece out of the body in the main pass, in the sun's shadow map and in the water's
  reflection, and draws the loose mesh with the world shader where Jolt has it. A weapon in a hand
  that came off is left out with it. The shadow of a piece that crumbles sinks into the
  ground, as that of a body does (`Renderer::DrawFigure`).
- The land is one height field of the terrain's 257 by 257 corners, cut along the same diagonal as
  `Terrain::Height`, which lays a piece on the ground that the figures stand on. The pieces collide
  with the ground, with one another and with the stumps of [towers](buildings.md#towers-of-campus-martius),
  which are static bodies (`Physics::Stand`), with a friction of 0.7 and a bounce of 0.25, while figures,
  trees and buildings pass through them.
- All bodies weigh the same, 10 kg, since the solver lets a stone press a rod of a thirtieth of that weight through
  the ground. With weights by volume, 28 of 72 fallen towers kept twitching, and with equal ones all of them
  lie still within 9 s.
- A body turns at two turns a second at most, since a bone that lands on end would turn
  further in a step than it is thick. The height field holds what is over it, which is why
  `Physics::Update` puts a body whose middle got under the ground back on it, at rest.
- A piece that has lain still for half a second goes to sleep, and `Physics::Update` returns before
  it steps while all of them sleep. Jolt frees the nodes of the broad phase in an update alone, which is why
  `Physics::Update` still updates it once after a body came or went. It aborts once they run out, and
  `Physics::Drop` refuses more than 256 pieces between two updates for that reason, which spares a client that wakes up
  late in a battle and finds most of the towers down. A frame takes as many steps of 1/55 s or shorter as it needs,
  which is one at 60 frames a second, and moves the bodies on by 0.05 s at most.
- A piece within a fifth of the monster's height of the ground presses the grass flat round it
  (`Renderer::Feet`), over 0.3 m per meter of that height, which shows a bone that lies in a meadow.
- Jolt runs the jobs on the frame's thread (`JPH::JobSystemSingleThreaded`), which a browser's
  page can do with or without threads.

The table has what `Limbs::Update` takes of a frame among a hundred skeletons on an M4 Pro, over
the 90 frames after the pieces come off together and over the frames once they lie asleep. Making a
land's height field takes about 2 ms as the land loads.

| Loose pieces | The frame they come off in | While they fall, median | While they fall, 95th percentile | Once they lie |
|---|---|---|---|---|
| 0 | 0.001 ms | 0.001 ms | 0.001 ms | 0.001 ms |
| 10 | 0.036 ms | 0.012 ms | 0.028 ms | 0.001 ms |
| 40 | 0.124 ms | 0.038 ms | 0.100 ms | 0.002 ms |
