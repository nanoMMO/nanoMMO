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
  shoulders, and scales the body's radii by its `girth` (chest and neck), `belly` (belly and hips,
  rounder front to back) and `limbs`. A player has the build chosen at character creation, and a
  character from before the choice gets one picked by its id from the first `builds_by_id`. The four
  stand 17 cm over the rig, with 14 of them in the legs, while a skeleton keeps the lengths of the rig.
  `client/figures/rig.cc` makes a raylib model per build, a bone per joint, resting unturned.
- The stance is a key that turns the arms down, with the sword hand turned to point the blade
  ahead. The idle (breathing, shifting weight, looped) and the death (jerk back, double over, sit
  down hard, roll onto the back) are moves over it. A key that puts a body part under the ground is
  lifted out of it.
- A standing figure plays stances, fidgets and, after a fight, a ready stance over the idle, picked by
  its id and the time it has stood ([Idles](characters.md#idles)). They are posed per frame
  (`Rigging::Pose` in `client/figures/rigged.cc`), in the order of the diagram in
  `client/figures/rigged.h`, with the feet and the hands placed by inverse kinematics.
- The walk and the run are parameters, which set the speed, the step time and the share of it a
  foot is down, foot lift, stance width, hip drop, bob and sway, lean, hip and chest turn, arm swing,
  and heel and toe roll.
- A planted foot moves back at the server's speed, staying fixed on the ground, then lifts and swings
  forward, and the middle of its time down is where its forward and backward reach are equal. Legs
  reach the feet as two fixed-length bones bending at the knee, in the plane of the hip, the ankle
  and the foot direction. Past most of the leg's length the foot falls short, more the further out,
  which straightens the knee smoothly. The sword hand bends back with its elbow, keeping the
  blade pointing ahead.
- The rig's `legs` name the joints that walk, the players' rig a left leg and its twin. Another
  rig, such as the Wildcat's, has more legs, which land when its gait's `lands` say, as shares of
  the cycle, such as the hind legs at 0 and 0.5 and the front legs at 0.25 and 0.75, a cat's walk.
  Without them, a leg lands half a cycle after the one before. A `backward` leg bends the other way,
  as the elbow of a cat's front leg does, and a leg's `bend` points its knee where it says, such as
  up and out on the scorpion's eight legs and the salamander's four, its twin's out to the right. A
  gait's `move` loops over its cycle, on top of the numbers, which sways a tail as the cat walks and
  swings the salamander's body from side to side.
- On load the client bakes the motions at 60 frames a second into raylib clips, played and blended
  like a model's. A monster stands at its look's `height`, scaled from its rig's, and plays its walk
  and run faster or slower to keep its feet still on the ground at its kind's speeds.

![The Slight, Broad, Strong and Heavy builds side by side](screens/builds.webp)

#### Figures

A figure is made of parts in [data/figures.txtpb](../data/figures.txtpb), which
are round-ended limbs between rig joints, low-poly balls at a joint, shells through rings, sheets and rows of feathers,
mirrorable left to right. The client builds them at the rest pose with all corners of a limb or a ball
bound to its bone, which poses them rigidly, like a jointed doll. The content checks refuse a part on
a joint the rig lacks.

- A shell is a surface through elliptical rings, which draws what limbs and balls are too round for,
  such as the plates, sleeves, collars, skirts and boots of armor (`client/figures/shells.cc`). It
  covers a sweep of degrees around the way it faces, or closes into a tube, and can be split into
  overlapping lames with a rim, a ridge, pleats and straps with buckles and studs, all from fields of
  the part.
- A hand is a shell with flat sides for the palm and four fingers, bent as round a grip, and two limbs for
  the thumb.
  Gloves have the same shape 5 mm larger.
- A ring of a shell can share the motion of a second joint, which bends a sleeve at the elbow without
  a gap. A ring that is `split` gives its left half to the left joint and its right half to the right
  one, which has the skirt of a coat follow both thighs.
- A sheet is folded paper (`client/figures/sheets.cc`), made of flat facets on one bone with a color
  for each side and thin lines on the front, along `along` or the first edge of each facet. Two sheets that share an
  edge with a joint on it have a crease there, which opens and closes as the joint turns. A side in the shade keeps
  the share `sheer` of its lit color, as paper lets light through. The alpha of the mesh holds it, from 192 to 247.
- Plumes are a row of feathers (`client/figures/plumes.cc`) along a curve through two or more roots, which each have a
  joint, the tip of a feather there and its width. A feather takes its place, its length and its turn from the two
  roots beside it, and follows both of their joints, which slides the feathers over one another as a wing closes.
  Its color fades to a `shade` at the root, and a `line` in the color `edge` is on the edge that shows. A row with
  `cover` has shorter feathers with an upper side alone, and lies on the row below it. The outline of a sheet or a
  feather takes the ink of the look, and the inside of it keeps to its own lines.
- A skull (`client/figures/skull.cc`) has a cranium that narrows at the temples, sockets and a nose cut into the bone,
  cheekbones, two rows of teeth and a jaw. The bone is a distance field that surface nets mesh once
  (`client/figures/contour.cc`, which the bodies use too), and the `size` of the part scales it. All skeletons have
  one.
- Body parts are white, tinted by the skin, and heads have no face. The file lists skins, hair colours and
  hairstyles (Short to Bald), one of each chosen when
  [making a character](gameplay.md#making-a-character).
- `head` in the file gives the head its outline, with half widths at the temples and the jaw, the
  distance from the middle to the top, chin, face, back and nape in radii of the ball on the head
  bone, and exponents that flatten the top, the face and the chin. `HeadShape` in `client/figures/head.cc` is a
  map of the space around that ball, scaled along each ray from its middle and faded out at 1.9 radii,
  and the corners of the body, hair and worn items go through it as their meshes are built. Hair and
  hats are therefore made for a ball and fit all outlines.
- A hairstyle with `locks` is grown on load by `Grow` in `client/figures/hair.cc`, in units of the head's
  radius. It is a cap clipped at a hairline, smoothly joined with locks rooted above it, flattened
  tubes whose paths lie on the head until it faces down, then fall, kept out of the face and of the
  thickest build's body, with an optional tail and beard. Surface nets mesh the field on a 0.03 grid,
  sampled closely near the surface and coarsely elsewhere, and meshoptimizer brings it down to the style's
  `triangles`. Triangles are shaded per lock, darker in the seams between locks and near the head,
  and all corners are bound to the head bone. Each style grows once for all builds, in about 0.25 s
  for the five styles over eight threads, on one in the browser.
- Looks are indices that clients wrap to the list lengths, which draws an out-of-range index the same
  on all clients (`FeaturesOf` in `client/figures/animator.h`, `Characters::For` for the build). A character
  from before the choice has its id pick them (`FeaturesOf` in `common/content/figures.h`).
- An item's look can have parts, worn over the figure in their own colours, or the player's colour
  for a dyed item such as the Linen Shirt (see [Items](items.md)). The world sends what
  each player wears. A player or an NPC whose body or legs are bare wears the Linen Shirt in
  their colour and the Cloth Trousers there, drawn by the client alone, which keeps a new character,
  a bot or a viewer in the stream's town out of bare skin.
- NPCs take skin, hair and clothes from their kind in the NPCs file, and their build from the kind's
  id (see [NPCs](npcs.md)).
- A figure casts a shadow in the sun's shadow map (see [Post-processing](shaders.md#post-processing)), posed
  as it's drawn, and has a soft dark patch at its feet, which is darker when shadows are off.

#### Swords

Players hold their weapon in the main hand (see [Items](items.md)). `client/figures/swords.cc`
builds swords in code, in the proportions of Quaternius's sword, which the game drew until 0.116.7.
A sword has a pommel, a wrapped grip, a guard with a central wedge, and a bevelled blade narrowing
to a point.

- An item's look can set the blade's length, width, swell and point, the guard's width and end
  bend, the grip's turns and the colours, which shapes the Ash Blade and the Bone Sword. The item's
  tint goes over the colours.
- A `curve` bows the blade back toward its spine by that share of the length at its point, as a
  sabre's, with a thick back in the steel's colour and the edge's colour on the outer bevel alone,
  which shapes the Sabre.
- A `crystal` replaces the forged blade and hilt (`GrowSword`, `client/figures/crystals.cc`), which
  shapes the Crystal Sword. The [next section](#crystal-swords) describes it.
- The same file turns a potion's flask (`ForgeFlask`) and makes a bone (`ForgeBone`) for the bag's
  pictures, from an item's `flask` or `bone` ([Items](items.md#how-an-item-looks)).
- The sword is scaled to its length in the file (a metre for the first) and held at its grip point
  (a sixth of the way up), placed each frame along the knuckles of the right hand bone, blade out
  past the thumb and leaning a little towards the fingers.
- A second sword, worn in the off hand, sits in the left hand bone as the mirror image of the first,
  which leans it towards the fingers of that hand, and the copies a fast move leaves behind hold it
  as well.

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
  scene, which leaves the blade dark at night around its line.
- The item picture has a mesh for itself (`GrowSwordForPicture`), 1.8 times as thick, with at most four
  shards and less contrast between the facets, since `print.frag` inks a line wherever the color changes
  by more than about a quarter.
- A crystal sword has about 1,500 triangles, where a forged one has 600 to 800.

#### Weapons

`client/figures/weapons.cc` forges the other weapons an item's look can have, a `polearm`, an `axe`,
a `mace` and a `staff`, and a sword's `curve` bows its blade into a sabre. Each runs from its foot
at y = 0 to its top at the look's `length`, in metres, so that a head keeps its size while the
shaft under it grows, and each part the look leaves out takes a plain weapon's value from `Filled`
in `common/content/weapons.cc`, which the content checks also go by
([Items](items.md#how-an-item-looks)). The steel of the heads is built from sheets, rows of points
from a thick back to an edge of no thickness, whose last stretch takes the edge's colour, and the
shafts are bars of rings, as the sword's grip is.

| Look | Parts | Plain |
|---|---|---|
| `polearm` | A shaft with `bands` spread down it from the socket, 12 cm apart at most, a tapering `socket`, a `butt` cap that turns into a spike when longer than the shaft is thick, a `tassel` of strands round the socket's foot, and a head, a `HEAD_LEAF`, a `HEAD_BROAD` blade, a four-sided `HEAD_SPIKE`, a `HEAD_HALBERD` spike with a blade on its edge side and a hook behind, or a `HEAD_GLAIVE` blade curving back | A leaf 34 cm long and 10 cm wide, a 3.4 cm shaft, two bands, a 5 cm butt spike |
| `axe` | A haft with a knob and `wraps` at its foot, an eye of steel at its top, and one blade, or two back to back with `blades: 2`, whose edge is `bit` tall, stands `reach` out, bows out by `curve` and hangs a `beard` below, with a `spike` or a short poll behind one blade | One blade, a 24 cm bit 17 cm out, a 5 cm beard, six turns of wrapping |
| `mace` | A haft with a pommel, `wraps` and a collar, and a head, a `HEAD_BLOCK` with flaring faces, a beak behind it with one or two `points` and a spike on top past two, a `HEAD_FLANGED` core with `points` flanges, or a `HEAD_SPIKED` ball with one spike up and the rest spread by the golden angle | A 20 cm block, a 10 cm flanged core with six flanges, a 12 cm ball with fourteen spikes |
| `staff` | One to six `strands` twisted `twist` times round each other, one strand wandering a little when it doesn't twist, `knots` bulging along them, a cup, and `prongs` curling up round a `GEM_ORB` or a six-sided `GEM_CRYSTAL` | An 11 cm orb, one strand, two knots, three brass prongs, a glow of 1.5 |

- A staff's gem is a separate model, drawn with the cube shader's emission at the staff's
  `glow`, which lights it past white in its own colour for the bloom to spread, by day or night. A
  copy that a fast move leaves behind draws it in the copy's colour alone.
- The look's `grip` places the hand, a third of the way up a spear and near the foot of an axe or a
  hammer's haft, and its `raise` turns the weapon up from pointing ahead, away from the fingers,
  which the stance turns down. A sword, an axe and a mace lean 20 degrees down, as the first sword
  did, a polearm rises 25 degrees, which puts its head by the player's shoulder and its butt behind
  the heels, and a staff rises 70 degrees to stand upright, held two fifths of the way up so that
  its foot clears the ground. The Greatsword rises 15 degrees, since at 20 degrees down its 2.2 m went into the
  ground with the swing of the arm.

![A player walks with the Greatsword drawn, its point well over the ground](screens/greatsword.webp)

- `glow` on a sword, a polearm, an axe or a mace lights the faces in the edge's colour, which
  `ForgeGlow` splits from the rest by their colour, and the client draws them with that much
  emission on top of the light, as it draws a staff's gem, so that the bloom spreads them. A mace
  takes its `edge` colour on its spikes' points, its flanges' rims and its block's striking faces.
- `tint` multiplies all of a weapon's colours, the gem's too.
- The bag's picture of a polearm or a staff shows its top 1.3 m, the head and the shaft under it,
  where the whole of a long one would be a thin line, and draws the gem lit as the rest, since the
  picture has no bloom to spread its glow.
- Saving `items.txtpb` while the client watches it builds the weapons again, as `Renderer::Reload`
  holds each item anew, and the bag's pictures are drawn again by `ItemPreviews::Reload`.

#### Movement

The server decides facing and whether a player stands, walks or runs, at the clip speeds, which
keeps the feet from sliding. A monster moves at its kind's `walk_speed` and `run_speed`, when it has
them, and its clips keep up. The client smooths positions between server ticks.

| | |
|---|---|
| Walk | 2.2 m/s |
| Run | 4.66 m/s |
| Blend between clips | 0.25 s |

![A player runs over the dunes of the Ashlands with a foot on the ground](screens/run.webp)

#### Held poses

A figure holds a pose for several frames, which drawn films do to save drawings and which gives a game the
look of stop motion. Animators call it limited animation. The figures take 12 poses a second
(`kPosesASecond`), which is a pose for five frames at 60 fps and which a film at 24 frames a second calls
animation on twos.

`HeldPoses` (`client/figures/held_poses.h`) keeps the clip times, the blend, the lean and the weapon's
way to the back of each figure, and hands the same ones to the drawing code until the next pose is due.
Position and yaw change on each frame, as do the camera, the trails of blades and the cloth of cloaks,
since a held position would read as lag. A new motion, a new cast and a landed hit start a pose at once.
The controls answer in the frame of the key press, and the pose of the contact is among those shown.
The figures start at different points of a step by their id, and a crowd doesn't change pose in one
frame. Sounds follow the smooth times.

#### Swimming

`Immerse` in `client/figures/animator.cc` tells from the ground and the player's height whether a figure
wades, swims or dives, and counts its strokes in cycles. [Swimming](movement.md#swimming) has the rules of
the simulation. The rig (`data/rig.txtpb`) has a loop for each way to swim.

| Loop | When | What it shows | Cycles a second |
|---|---|---|---|
| `tread` | Standing still | Upright, with hands that scull and legs that circle | 0.45 |
| `swim` | The walking speed | A breaststroke, with a glide in which the body sinks a little and the legs drift | 0.5 |
| `crawl` | The running speed at the surface | Arms over the water in turn, a body that rolls, and a face that turns to breathe | 0.8 |
| `dive` | The running speed under water, or a steep way up or down | Hands together ahead of the head, and a wave that starts in the chest and ends in the kick of both feet | 0.75 |

- The keys of a loop stand upright, and `StrokeOf` tips the body forward by the way it moves in its vertical
  plane, up to 76 degrees in the slow stroke, 83 in the crawl and 155 on the way down.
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
| A silhouette of what is under the surface, in the color of the water, which wobbles and fades with the depth | `submerged.vert` and `submerged.frag` |

- A splash has a foot in the color of the water and pale tongues of uneven heights over it. A swimmer who
  comes up throws three separate tongues, with a gap before the face. The splashes, drops and bubbles are
  solid triangles in one mesh, drawn with the shader of the land before the sea. They take the inks and the
  lines of the print as the land does, and new shapes come at the rate of the held poses.
- The sea is as clear as it is shallow, seen from above. At less than 17 degrees to the surface `sea.frag`
  makes it opaque by degrees, since a line of sight that clears a shoal goes on to a bed far behind it.
- An arc of the V is the part of a ring where it touches the V. A ring grows at 0.7 m/s, and behind a
  swimmer of speed v it touches at an angle of acos(0.7 / v) off their course.
- `Float` leaves the surface around a swimmer as a plane in `Figure::water`, by which the shader of the
  silhouettes tells what is under the waves. The rest keeps its own colors.
- The silhouettes are drawn after the sea from the matrices that the figures were drawn with. Their vertices
  keep their places on the screen and take the depth of the surface, which has a bridge or a bank before the
  water hide them. They blend by the lesser of two colors (`RL_MIN`), and overlapping limbs keep one tone.
- A mount levels its back as the water rises and swims from a depth of 0.8 m, which keeps its head and back
  out of the water until its rider gets off at 1.3 m.
- A cloak lies on the surface behind a swimmer, and streams along the body of a diver.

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

A player in lava is drawn with flames in three layers of dark ink, orange and a pale middle (`Blaze`,
`client/scenery/blaze.h`), large ones behind the body, which stays dark before them, and small ones in
front. They stand on the body or on the lava over it. It also throws embers in place of drops. The mesh
turns to the camera and changes at the rate of the held poses.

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
- The weapon moves along a curve round the shoulder, which starts at its place in the hand and ends at
  its place on the back, and the arm is bent to follow it (`Reach` in `client/figures/moves.cc`). A
  test follows each weapon in the items file along the way and checks that it doesn't jump.
- `OnBack` in `client/figures/slings.cc` places a weapon by the length, the width and the thickness of
  its mesh, which gives a new weapon a place without extra work.

| What | Place |
|---|---|
| A sword, an axe, a hammer or a morning star | The grip over the right shoulder and the head by the left hip, 34 degrees from upright |
| A greatsword | The same, 10 cm higher and leaning farther, which holds the tip 32 cm above the feet |
| A weapon in the left hand | The mirror image, with the grip over the left shoulder, on top of the first |
| A spear, a halberd, a staff or a fishing rod | The head up over the right shoulder, 42 degrees from upright |
| A shield | Flat in the middle of the back, under the weapon |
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
| At rest | They lie along the slope of the ground or of the floor of their storey. On earth a weapon sticks in the ground by its head, and on paving and floors it lies flat |
| A glint | A star of four points runs along the item in 0.7 s, once in 3.5 to 6.5 s, at a different time for each |
| Taken | They fly to the chest of the player who took them in 0.34 s and shrink on the way (`kFlight`) |

- A drop of an older server message, or one that fell more than a second ago, lies at rest at once.
- The places come from the server, and the hop is worked out by the client from the monster's figure,
  without rigid bodies, since the end of the hop is known at its start.
- Drops are drawn up to 45 m away, and those within 9 m of the camera's target cast shadows
  (`kDropsFar`, `kDropShades`). A frame binds the shader once and sets three matrices per drop.
- [Benchmarking](benchmarking.md#drops-on-the-ground) has what they cost.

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
- Points that would enter a limb move back to its surface, with their neighbors. The room they gain
  shrinks slowly, which keeps the cloth still while an arm swings under it.
- On a mount the cloth follows the animal's back and hangs over its sides.
- Behind a swimmer the cloth lies level on the water, by the weight of the swimming pose.
- The mesh has 37 by 23 vertices on each face, with folds that deepen toward the hem.
- A cloak is shaded as a figure (`rimmed` in `world.frag`), which has the woodblock print keep the color
  of its cloth as it keeps the colors of clothes.

## Moves and fx

A skill's move, in its look in the skills file, is a list of keys, each a pose at a time into the
skill (`Key` in `common/content/skills.proto`).

- A key turns some of 13 joints (`Joint`, mapped to bones by `kJointBones` in `client/figures/moves.h`), or
  bones by their `bone` name, such as a cat's `Tail1`, by a pitch, yaw and roll in degrees about the
  player's left, up and forward axes, by the right-hand rule. A figure without a named bone stands
  as it is. A positive pitch bows the chest forward and swings a hanging arm back. `lift`, `ahead` and
  `aside` move the whole body in meters, for a jump or a lunge.
- Before the first key the move is the clip under it (the idle), and after the last it holds that
  key, usually the clip again, unless a turn is a whole one, as in Whirlwind's two turns.
- The content checks refuse keys that go back in time or run past the end of the skill.

| Ease | From the key before |
|---|---|
| `SMOOTH` | slowly away, slowly in |
| `SNAP` | fast away, slowly in, for a strike |
| `GATHER` | slowly away, then fast, for a wind-up |
| `SETTLE` | fast away, a tenth past the key and back, for a body that comes to rest |
| `LINEAR` | at an even speed, for a loop that goes on past its keys |

`client/figures/moves.cc` poses the clips, then turns the bones parent first, each joint taking the bones
below it along, which makes a chest turn move the arms and the head. Turns are about the axes as the
parent joints left them. raylib skins on the GPU from a bind-to-current matrix per bone, which is
recomputed.

#### Fx

A skill's fx (`Fx` in `skills.proto`) have a `kind`, a place `at` (`PLAYER` feet, `BLADE` tip,
`TARGET` feet, skipped without a target, or `FLOAT`, where a player fishing has their line in the
water, skipped while they're not), `from_ms` and `for_ms` into the skill, a `color`, a `size`
in metres, a `count` and an `up` offset. They come in two lists. A look's `fx` are what a skill sounds
like and how it moves the camera, and its `art` is what a skill looks like.

| Kind in `fx` | What it does besides its [sound](sound.md#sound-effects) |
|---|---|
| `SHAKE` | the caster's camera shakes by 0.2 m per `size`, fading out over `for_ms`. Of several casts at once the strongest counts |
| `ZOOM` | the caster's camera in by `size` metres and back, stopping short of what it looks at |
| `SPLASH` | a ring spreading `size` metres over the water and `count` drops thrown up that fall back, for a line landing and a fish biting |

#### Skill art

Each skill has one idea that a person could draw with a pencil, made of a few kinds of art laid over
one another in time. Strike is a brush stroke in the own color of the player, Frost Nova is one flake of snow
that grows to 8 m across, and Skyrend tears the sky open on the stars behind it.

![Heart of Stone raises a rock out of the ground, which splits open on violet crystals](screens/heart-of-stone.webp)

![Severing Moon brings a moon down and cuts it in two](screens/severing-moon.webp)

| Kind in `art` | What it draws | File |
|---|---|---|
| `BRUSH` | The way of the blade as one stroke of a brush, `angle` degrees round the player, which dries into its bristles | `arts.cc` |
| `CUT` | A stroke across the place, slanted by `angle` | `arts.cc` |
| `BURST` | `count` splinters of light out of a blow, full for a frame or two and then drawn out from the middle | `arts.cc` |
| `SCATTER` | `count` of a `piece` thrown out to `size`, which float like petals and feathers or fall and settle like stones | `arts.cc` |
| `PULL`, `WHIRL` | `count` of a `piece` drawn in from `size` away, or carried round the player by a wind and let go | `arts.cc` |
| `WIND`, `LANCE`, `DART` | Ribbons of wind, a needle of light through rings of air, and what flies from the blade to the target | `arts.cc` |
| `SHOCK` | A wave that bends the picture behind it, lays the grass flat and rings the water | `arts.cc` |
| `PUFFS`, `FLAMES` | Dust that rolls out over the ground, and small fires spread over the skill's arc | `arts.cc` |
| `FRACTURE` | The ground in slabs between `count` cracked spokes, tipped `up` meters, or cracks filled with gold where `up` is 0 | `showpieces.cc` |
| `SNOWFLAKE` | A flake with six equal arms, a different one per cast, whose tips stand up in ice | `showpieces.cc` |
| `FIREBIRD` | A bird of fire that flies `size` meters with its wings beating | `showpieces.cc` |
| `LIGHTNING`, `ROOTS` | A forked bolt, and the branched figure that lightning burns into the ground | `showpieces.cc` |
| `RIFT` | A torn seam in the air with a night sky behind it, `size` meters tall | `showpieces.cc` |
| `MOON` | A faceted moon that waxes for `for_ms` and is cut in two along `angle` | `showpieces.cc` |
| `LETTER`, `HOLE`, `PACKET` | A Greek capital written a part per blow, the hole that opens inside the omega, and a wave packet that is measured into one spike for the psi | `showpieces.cc` |
| `BLOOM`, `ROSE` | Flowers and petals placed a golden angle (137.5°) apart | `showpieces.cc` |
| `POLYGON` | The star {`count`/3}, an edge per blow | `showpieces.cc` |
| `FIREBALL` | An explosion of `count` lobes, white-hot at first, that swells to `size`, stands still for 0.1 s, rolls over itself and turns into smoke that the wind takes. Its small lobes thin out from 30 m away, as the pieces of `HURL` do | `blasts.cc` |
| `INRUSH` | `count` lines of light that spiral in from `size` away, and a glint that grows where they meet | `blasts.cc` |
| `HURL` | `count` of a `piece` thrown up to `size` away, which bounce and come to rest. `CLOD` has the colors of the land, and a `SCRAP` burns with a tail | `blasts.cc` |
| `SCORCH` | A star of soot on the ground, with embers along its edge for `for_ms` | `blasts.cc` |
| `SHELL`, `GEODE` | Plates of stone that rise out of the ground and close into a ball, and the ball broken open, with the bands of an agate in its edges and `count` crystals standing in it | `geode.cc` |
| `LIGHT` | A point light on the ground and the people near it, `count` times as bright as its color and dimmer by day | `fx.cc` |
| `FLASH` | An impact frame for the caster alone, the whole picture in `color` and the first of the `shades` for `for_ms`, as strong as the Heavy blows setting, and left out at 0% | `combine.frag` |

- An art goes on for `for_ms` and then has `stay_ms` to settle and dissolve. A cast is kept until its
  last art is over, also when the player has gone on to something else.
- `Fx::Gather` works out all the art of a frame once, from the time since each cast began and
  pseudo-random numbers seeded per cast. Two casts of a skill differ, while a cast looks the same at
  all frame rates and in captures.
- What is drawn goes into two batches. `Pieces` (`client/figures/pieces.h`) are solid, low-poly shapes
  with flat faces, such as petals, crystals, slabs and stones, which are lit, cast shadows, show in the
  water and burn away from their edges like paper. `Strokes` (`client/figures/strokes.h`) are light and
  ink, drawn last without hiding what's behind them. One shader draws all the styles of a batch, which
  takes a draw call per pass however many skills go off.
- Ink covers what's behind it with a dark rim and a narrow bright core, since additive light on green
  grass turns green.
- `client/figures/growth.h` has the patterns that grow, as plain functions of a seed. `GrowSnowflake`
  grows one arm and turns it six times, `GrowLightning` forks a bolt, `GrowRoots` lets twigs creep
  outwards, `Crack` splits a disc into slabs that share their corners, and `StarPolygon` gives the
  corners of {n/k} in the order they're drawn.
- A shock goes to two places. `Fx::DrawBends` writes it into the heat buffer, where `combine.frag` moves
  the picture along the wave, and `Fx::TakeShocks` hands it over once per art to the water's ripples or
  to the flakes of the biome. `Fx::Press` lays the grass down under a snowflake or broken ground.
- In a crowd the casts further from the camera draw fewer pieces and burn less brightly, except for the
  player's own, and at most four casts light the ground.
- Swings and skills also leave a thin ribbon of air behind the tip of the weapon while it moves faster
  than 5 m/s, in full from 12 m/s, in the color of the skill's `element` ([Skills](skills.md)) or a
  pale shade of the player's color.
- The strokes of a letter are polylines in a box a unit tall, from `common/content/glyphs.cc`, which has
  Γ, Δ, Θ, Λ, Ξ, Π, Σ, Φ, Ψ and Ω. A letter turns sharply where the pen is lifted, and a straight stroke
  bows a little, as a wrist does. `ParseSkills` refuses a letter that the table hasn't got.

#### Hits

- A blow that lands holds the player and its target still for the skill's `stop_ms`, half as long
  again per metre of push, up to 2.5 times.
- The client decides a blow lands if, in its own view, the target is alive and within the reach plus
  0.5 m, since it sees others a moment late. Clips then run at 1/20 speed for the hold and catch up
  over 1.5 times its length, which keeps the skill ending on the server's time (`Fx::Hold`). The strokes
  that follow the blade are held with the body, while the rest carries on.
- A hit from the server lights the monster by the shader's emission, fading over 0.15 s, and tips it
  back about its feet, away from the attacker, in 0.03 s, before it slowly comes upright
  (`client/figures/reactions.h`).
- A monster thrown up is drawn at the server's height, smoothed, and tipped the way the last blow
  sent it, more the higher it is, landing upright.

#### Crumbling away

A dead player or monster crumbles as it falls, from 0.15 s into the death move
(`Animator::kCrumbleFrom`) until 0.3 s after it ends (`Animator::kLieStill`), which the animator hands
the renderer as `Figure::dissolve`, from 0 to 1. Towers stay standing. A dead player's nameplate
goes once the body has crumbled away. A player or a monster back from the dead forms again over
0.8 s (`Animator::kRise`), as its crumbling played backwards, which also hides it for the moment the
smoothing of positions still has it where it fell.

![A tortoise, a spider and a skeleton crumble away on a meadow, with their outlines](screens/crumbling.webp)

- The world shader drops the pixels of a crumbling figure where two layers of value noise over the
  world position, in cells of 1/6 m and 1/19 m, fall under a bar that rises with `dissolve`. A thin
  band along what is left glows in the `edge` colour of the biome's `flakes`
  ([Biomes](world.md#biomes)), at four times its brightness, which blooms. The shader blends the
  dropped pixels away and leaves its depth, which is why crumbling figures are drawn after the others,
  and with them the monsters that a loose piece crumbles beside. The dropped pixels write an alpha of 0,
  which keeps the lines of `finish.glsl` off them ([Art styles](art-styles.md)).
  In the sun's shadow map the figure sinks into the ground in step with it, while the dark patch at its
  feet fades out.
- A player who drops out of the world the server sends, on logging out or going out of range, stays
  where it was last drawn and crumbles away over a second (`Animator::kCrumble`, `leaving_` in
  `client/render/renderer.h`), or goes into the magic if they stood at a gate
  ([The magic of a gate](buildings.md#the-magic-of-a-gate)). A dead player whose body has crumbled away leaves without a trace,
  as when they respawn in town out of range, and one caught partway goes on crumbling without a
  second burst. Monsters and NPCs that drop out vanish at once, and a new land clears the players
  still crumbling.
- A player who logs in, comes through a gate or comes back to life forms the other way round, and so
  does a monster that comes back at its home (`Renderer::Arrive`). For 0.35 s flakes fly in from
  1.6 m around in a turning path (`Weather::Gather`), the body then forms over 1.1 s with its edges
  glowing, and the last flakes glow as they reach it. Your own waits for the loading screen to lift.
  Others form when they are first seen within 40 m of you, since one further off walked into sight.
  The client turns this on with `set_arrivals`, which leaves films and previews as they were.
- As a body starts to crumble, or a living player to leave, `Weather::Scatter` (`client/scenery/weather.h`)
  throws off a burst of the biome's `count` flakes in its shape, up the height of a body as it
  starts to fall or of a player who leaves, in the colours of who they come from, a player's shirt
  or a monster's tint, from a third darker to a third lighter by the flake. A monster's skill
  landing throws off a burst too, in the skill's colour, over the middle of its reach. The flakes set off at random through the first second and live 1.4 to
  2.4 s, puffing out, rising as they slow and sinking again while they drift on the gusts of the
  wind. They start hot in the `edge` colour, cool to their own over 0.4 s and fade out over their
  last 0.6 s.
- `LEAF` flakes spin and flutter, `ASH` flakes face the camera and pulse in size, while `DUST`
  swells into a soft glow as it drifts. `Weather` draws the bursts with the Weather setting on or
  off, dropping a burst once its last flake has gone, 3.4 s after it starts.

#### A dash

The pose of a [dash](movement.md#dashing) is the `dash` of the rig, a long lunge with the arms and the weapon
behind. `Rush` in the figure has the time since its start, which is the press for the own player and the first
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
  shirt without one.
- `Style::kInk` in `strokes.frag` is one flat tone by the light of the land, with gaps of dry bristles toward
  the ends.
- A dash that starts on the ground leaves a cloud of dust, seven puffs of 13 to 38 cm that overlap into one
  outline of 1.5 m behind the start. Its color is that of the ground made lighter, with earth for grass.
- The strokes and the dust blend over what is behind them and lower the outline mark of it by the same share
  (`How::hides` in `client/figures/strokes.h`), which keeps the lines of what they cover from showing through.

#### Pieces that fall off monsters

A monster whose body names pieces ([Monsters](monsters.md#pieces-that-come-off)) loses them as its
health falls, and a lost piece falls as a rigid body in Jolt Physics (`client/physics/physics.h`,
[decision 0068](decisions/0068-pieces-that-fall-off-monsters-are-rigid-bodies-in-jolt-physics-which-the-client-runs-for-show.md)).
The bodies are for show, which keeps them on the client and out of the messages between it and the
servers. `Limbs` (`client/figures/limbs.h`) keeps track of them, under a different name because
`Pieces` are the low-poly shapes of the skills' art.

`Physics` is a [Facade](https://www.geeksforgeeks.org/system-design/facade-design-pattern-introduction/)
over Jolt. `Limbs` gives it a land, shapes and bodies to drop and calls it once a frame, while the
layers, the filters, the memory and the jobs that Jolt asks for stay in `client/physics/physics.cc`,
the one file that includes the library.

- `Characters::Loosen` builds a mesh for a piece from the body's parts on its joints, in meters from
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
  with the ground and with one another, with a friction of 0.7 and a bounce of 0.25, while figures,
  trees and buildings pass through them.
- A body turns at two turns a second at its fastest, since a bone that lands on its end would turn
  further in a step than it is thick. The height field holds what is over it, which is why
  `Physics::Update` puts a body whose middle got under the ground back on it, at rest.
- A piece that has lain still for half a second goes to sleep, and `Physics::Update` returns before
  it steps while all of them sleep. A frame takes as many steps of 1/55 s or shorter as it needs,
  which is one at 60 frames a second, and moves the bodies on by 0.05 s at most.
- A piece within a fifth of its monster's height of the ground presses the grass flat round it
  (`Renderer::Feet`), over 0.3 m per meter of that height, which shows a bone that lies in a meadow.
- Jolt runs its jobs on the frame's own thread (`JPH::JobSystemSingleThreaded`), which a browser's
  page can do with or without threads.

The table has what `Limbs::Update` takes of a frame among a hundred skeletons on an M4 Pro, over
the 90 frames after the pieces come off together and over the frames once they lie asleep. Making a
land's height field takes about 2 ms as the land loads.

| Loose pieces | The frame they come off in | While they fall, median | While they fall, 95th percentile | Once they lie |
|---|---|---|---|---|
| 0 | 0.001 ms | 0.001 ms | 0.001 ms | 0.001 ms |
| 10 | 0.036 ms | 0.012 ms | 0.028 ms | 0.001 ms |
| 40 | 0.124 ms | 0.038 ms | 0.100 ms | 0.002 ms |
