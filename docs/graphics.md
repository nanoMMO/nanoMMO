# Graphics and sound

## Drawn from code

The aim is for code to drive the whole graphics pipeline, from the characters and their animations
to the buildings, the weapons and the rest of the game's assets, which come from maths and C++ in
the repository in place of models, textures or animations made in an editor and downloaded. A shape
is a handful of numbers in `data/`, such as a sword's blade length or a figure's limbs between the
joints of the rig, which the client turns into meshes as it loads. A change to how the game looks is
then a diff that's reviewed and tested like the rest of the code, while the desktop, browser and
phone clients draw the world from the same files.

The game started on downloaded models and moved off them, as Mixamo's characters left in 0.60.0,
Quaternius's sword in 0.116.7, whose proportions the swords made in code still keep, and
Quaternius's skeleton in 0.116.8.

| Part | Built by | From |
| --- | --- | --- |
| Characters, skeletons, their builds, hair and moves | `client/figures/rig.cc`, `figures.cc`, `hair.cc`, `moves.cc` | `data/rig.txtpb`, `data/figures.txtpb`, a monster's body in `data/monsters.txtpb` ([Figures and the rig](characters.md)) |
| Swords, flasks and bones | `client/figures/swords.cc` | An item's look in `data/items.txtpb` ([Swords](#swords)) |
| Polearms, axes, maces and staffs | `client/figures/weapons.cc` | An item's look in `data/items.txtpb` ([Weapons](#weapons)) |
| Spiders | `client/figures/spiders.cc` | Legs and balls placed in code ([Spiders](spiders.md)) |
| Skill effects | `client/figures/fx.cc` | The skill's fx in `data/skills.txtpb` ([Fx](#fx)) |
| Terrain, its trees and rocks | `client/scenery/chunks.cc`, `trees.cc`, `firs.cc`, `roots.cc`, `bark.cc`, `rocks.cc` | A land in `data/world.txtpb` ([The world file](world.md)) |
| Floating islands, their falls and the land seen from them | `client/scenery/sky_land.cc`, `falls.cc`, `far_land.cc`, `low_clouds.cc` | A land's `sky_islands` in `data/world.txtpb` ([Floating islands](#floating-islands)) |
| Sea and fish | `client/scenery/sea.cc`, `fish.cc` | [Fish](island.md#fish) |
| Towers, gates, standards, the palisade, campfires and lobbies | `client/scenery/` | `data/world.txtpb`, `data/campus.txtpb` |
| A town's stone wall, buildings and streets | `client/scenery/stone_wall.cc`, `wall_line.cc`, `creepers.cc`, `buildings.cc`, `fountain.cc`, `spills.cc`, `automatons.cc`, `houses.cc`, `carpentry.cc`, `street.cc`, `paving.cc`, `lamplight.cc`, `shapes.cc` | A town in `data/world.txtpb` ([Buildings](#buildings)) |
| Castles, with their rooms, stairs, furniture and gargoyles | `client/scenery/castle/` | A castle in `data/world.txtpb` ([Castles](castles.md#drawing)) |
| Sky, sun, moon, clouds and weather | `client/scenery/sky.cc`, `weather.cc` | [The sky](#the-sky), [The weather](#the-weather) |
| The interface, its icons and the maps | `client/ui/`, `client/ui/looks/` | Paths cut in code and drawn through ImGui ([The interface](#the-interface)) |
| Pictures of items | `client/figures/item_previews.cc` | The item's own model ([Its picture](items.md#its-picture)) |
| The logo | `scripts/logo.py`, into a picture the client ships | Cinzel Bold ([The logo](#the-logo)) |
| Hits, swings, skills and footsteps | `client/sound/soundboard.cc`, `mixer.cc`, `boom.cc`, `impacts.cc`, `swings.cc`, `strikes.cc`, `foley.cc` | [Sound effects](#sound-effects) |

The files that remain from outside the code are the interface's fonts (Grenze Gotisch, Commissioner
and Alegreya Sans, all under the SIL Open Font License), Font Awesome's icons, which rlImGui
carries, the game's own [music](#music), and Pixabay's recordings of
[the weather's sounds](#the-weathers-sounds).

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
  character from before the choice gets one picked by its id from the first `builds_by_id`.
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
- Body parts are white, tinted by the skin, and heads have no face. The file lists skins, hair colours and
  hairstyles (Short to Bald), one of each chosen when
  [making a character](gameplay.md#making-a-character).
- `head` in the file gives the head its outline, with half widths at the temples and the jaw, the
  distance from the middle to the top, chin, face, back and nape in radii of the ball on the head
  bone, and exponents that flatten the top and the face. `HeadShape` in `client/figures/head.cc` is a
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
  for a dyed item such as the Linen Shirt (see [Items](gameplay.md#items)). The world sends what
  each player wears. A player or an NPC whose body or legs are bare wears the Linen Shirt in
  their colour and the Cloth Trousers there, drawn by the client alone, which keeps a new character,
  a bot or a viewer in the stream's town out of bare skin.
- NPCs take skin, hair and clothes from their kind in the NPCs file, and their build from the kind's
  id (see [NPCs](npcs.md)).
- A figure casts a shadow in the sun's shadow map (see [Post-processing](#post-processing)), posed
  as it's drawn, and has a soft dark patch at its feet, which is darker when shadows are off.

#### Swords

Players hold their weapon in the main hand (see [Items](gameplay.md#items)). `client/figures/swords.cc`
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
  its foot clears the ground.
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
| Walk | 1.8 m/s |
| Run | 3.1 m/s |
| Blend between clips | 0.25 s |

#### Held poses

"Animation" in the graphics part of the Settings tab holds a pose for several frames, which drawn films do
to save drawings and which gives a game the look of stop motion. Animators call it limited animation, and
name it by the frames of film a drawing stays for at 24 frames a second.

| In the settings | Poses a second | Frames at 60 fps |
|---|---|---|
| Smooth | One per frame | 1 |
| On twos | 12 | 5 |
| On threes | 8 | 7 or 8 |

`HeldPoses` (`client/figures/held_poses.h`) keeps the clip times, the blend, the lean and the weapon's
way to the back of each figure, and hands the same ones to the drawing code until the next pose is due.
Position and yaw change on each frame, as do the camera, the trails of blades and the cloth of cloaks,
since a held position would read as lag. A new motion, a new cast and a landed hit start a pose at once.
The controls answer as fast as with smooth animation, and the pose of the contact is among those shown.
The figures start at different points of a step by their id, and a crowd doesn't change pose in one
frame. Sounds follow the smooth times.

#### Swimming

`Immerse` in `client/figures/animator.cc` tells from the ground and the player's height whether a figure
wades, swims or dives, and counts its strokes in cycles. [Swimming](gameplay.md#swimming) has the rules of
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
  lines of an art style as the land does, and new shapes come at the rate of the held poses.
- The sea is as clear as it is shallow, seen from above. At less than 17 degrees to the surface `sea.frag`
  makes it opaque by degrees, since a line of sight that clears a shoal goes on to a bed far behind it.
- An arc of the V is the part of a ring where it touches the V. A ring grows at 0.7 m/s, and behind a
  swimmer of speed v it touches at an angle of acos(0.7 / v) off their course.
- `Float` leaves the surface around a swimmer as a plane in `Figure::water`, by which the shader of the
  silhouettes tells what is under the waves. The rest keeps its own colors.
- The silhouettes are drawn after the sea from the matrices that the figures were drawn with. Their vertices
  keep their places on the screen and take the depth of the surface, which has a bridge or a bank before the
  water hide them. They blend by the lesser of two colors (`RL_MIN`), and overlapping limbs keep one tone.
- A pet paddles after its owner with its nose up. A mount levels its back as the water rises and swims from
  a depth of 0.8 m, which keeps its head and back out of the water until its rider gets off at 1.3 m.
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

| Kind in `fx` | What it does besides its [sound](#sound-effects) |
|---|---|
| `SHAKE` | camera shake for players within 15 m of the caster or the target, by its place, fading out to 40 m |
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

- The world shader drops the pixels of a crumbling figure where two layers of value noise over the
  world position, in cells of 1/6 m and 1/19 m, fall under a bar that rises with `dissolve`. A thin
  band along what is left glows in the `edge` colour of the biome's `flakes`
  ([Biomes](world.md#biomes)), at four times its brightness, which blooms. The shader blends the
  dropped pixels away and leaves its depth, which is why crumbling figures are drawn after the others,
  and with them the monsters that a loose piece crumbles beside.
  In the sun's shadow map the figure sinks into the ground in step with it, while the dark patch at its
  feet fades out.
- A player who drops out of the world the server sends, on logging out or going out of range, stays
  where it was last drawn and crumbles away over a second (`Animator::kCrumble`, `leaving_` in
  `client/render/renderer.h`), or goes into the magic if they stood at a gate
  ([The magic of a gate](#the-magic-of-a-gate)). A dead player whose body has crumbled away leaves without a trace,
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

The pose of a [dash](gameplay.md#dashing) is the `dash` of the rig, a long lunge with the arms and the weapon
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

## A frame of the client

`client/main.cc` reads the arguments and the content, opens the window and makes an `App`
(`client/app/app.h`), whose `Frame()` the loop calls until the window closes. The `App` holds what
the game keeps from one frame to the next, and a frame goes through its parts in the order they
need each other. Until 0.118.24 all of it was in `main.cc`, which had grown past 1,400 lines.

A call of `Frame()` is a turn of the [Game Loop](https://gameprogrammingpatterns.com/game-loop.html)
that Game Programming Patterns describes. It takes the input, moves the client on by the time since
the last frame and draws. A world played offline steps inside it at 20 ticks a second, as many ticks as
the time that has passed asks for and five at most (`LocalConnection::Poll`), which is the fixed update
with variable rendering that the chapter ends on.

| Part | Where | What it does in a frame |
|---|---|---|
| Input | `App::Frame` | Lays the HUD out for the screen, reads touches, text fields and Escape, and runs the servers' answers that came back through the main loop's queue |
| Hot reload | `HotReload` | Reads the content folder of `--watch` again once a file in it is saved, for the renderer, the animator, the hotbar and the sounds, and loads the shaders again once one in `client/shaders` is saved ([Shaders](#shaders)) |
| Connection | `Session` | Enters the world behind the loading screen, polls it, moves to the next instance a `Move` names and goes back to the login screen when the connection is lost |
| World | `world.cc` | Sends the keys once a server tick, builds a new land behind the loading screen, places the figures, moves the camera and takes the clicks in the world |
| Windows | `Windows` | Closes the window on top at Escape, opens the others by their keys and draws the previews of the character and the items before the frame |
| Drawing | `App::Draw` | Draws the world into an offscreen frame for the post-processing, or the scene of the login screens ([The login scene](#the-login-scene)), then the HUD (`hud.cc`), the windows or the login screen, the loading screen and the typing bar |
| Sound | `Sounds` | Plays the music, the ambience and the gates once the frame is drawn |

The app's files are the library `nanommo_client_app`, which the client links on computers, in
browsers and on Android alike. A line typed in the chat turns into the input it sends in `ChatLine`
(`client/ui/chat_window.h`), which tests call without a window.

### Crowds

- What a player wears is joined into one mesh the first time it is drawn (`Outfits`,
  `client/figures/outfits.h`), with the colors of the skin, the hair and the clothes in it. A player is
  then one draw call for the body and one each for the weapon and the cloak, where the body, the hair
  and each piece of clothing took one each. `Weld` keeps a corner that several faces share once, which
  takes the 75,000 corners of a dressed player to about a fifth. The 256 outfits drawn last are kept.
- `Instances` (`client/render/instances.h`) draws the figures, pets and mounts with what they hold and
  their cloaks, and the cubes of a land that have a plain color. `Renderer::Gather` poses a figure once
  per frame and writes the matrices of its bones, its color and its glow into a texture of 32-bit
  floats, which the shadow map, the reflections and the view all draw from. A vertex fetches its bones
  from there by `gl_InstanceID` (`client/shaders/instances.glsl`), and the figures and weapons that
  share a mesh are one instanced call. The passes used to pose the figures again and to send up to 128
  matrices as uniforms per figure, with a raylib call that bound the shader, the texture and the
  vertices and unbound them again. With 60 players, 40 pets and 50 monsters in the town, the main
  thread's part of the drawing went from 7.9 to 3.1 ms and the calls from 1,864 to 614.
- Figures, pets and mounts out of the camera's sight are left out of the view, and those outside the
  shadow map's square out of the map (`Renderer::DrawBodies`).
- What is solid is drawn with blending turned off (`Solid` in `client/render/renderer.cc`), and the
  world's shader has no `discard` in it. A GPU that sorts a frame in tiles, as Apple's and those of
  phones do, then lights a pixel for the nearest thing on it alone. With a hundred players in front of
  a forest, this halved the time of a frame. The parts of trees and buildings that give way to the camera
  are the exception ([What gives way to the camera](#what-gives-way-to-the-camera)).
- `Cloaks::Update` works out the cloaks in sight once per frame. With more than six of them it spreads
  them over up to eight threads, and it sends the vertices to the GPU from the main thread afterwards.
- `Window` gives raylib a batch of 32 vertex buffers in turn. With one, the interface and the names
  waited for the GPU at each flush, which took over half of the main thread's time.
- `FrameClock` (`client/platform/frame_clock.h`) keeps the average at 60 frames a second on computers.
  A frame that is done early sleeps, and macOS ends a sleep late to wake several threads at once, by
  2.5 to 3.3 ms in the middle case and up to 4.5 ms. raylib gives each frame a fixed length, which adds
  the delay to all of them. The game in a full town spent half of its time asleep at 48 frames a second.
  The clock ends each frame at a multiple of 1/60 s, which takes a delay off the next one, and
  `WakeSooner` asks macOS for a delay of 2 ms at most.
- The bot's `town` mode with a file of 100 names fills the town to try this.

## Stats for nerds

N opens a window that shows how the client draws a frame and what the server sends it, and Escape or
N closes it again (`NerdWindow`, `client/ui/nerd_window.h`). It stays readable while the other
windows fade when left alone, and closing it puts the world back as it was.

![Stats for nerds, with the times of a frame, the network and the triangles of the town](screens/stats-for-nerds.webp)

| Row | Where it comes from |
|---|---|
| Frames a second, a frame's milliseconds and the worst frame | The time between frames over the last half second, with the last 160 frames as a graph |
| The game's own work, drawing the world, drawing the interface | Timers in `App::Frame` and `App::Draw`, which measure the main thread before the GPU does its part |
| Draw calls and triangles | `DrawnSoFar` (`client/render/tally.h`), which counts where raylib calls OpenGL, with the shadow map and the mirror of the water apart |
| Characters and pixels | The figures the renderer was given and the size of the frame |
| To the server and back | `RoundTrip`, from an input's number to the world that answers it |
| Everyone else is drawn | `Interpolation::Delay`, the 60 to 150 ms in the past that the link needs ([Everyone else, a moment in the past](networking.md#everyone-else-a-moment-in-the-past)) |
| Updates a second, received and sent | `Link::traffic()`, which `Connection` counts as bytes and messages over TCP and UDP |
| An update | The bytes of the worlds divided by how many came |
| Held back for the budget | The players and monsters that a world left for a later tick ([A budget for each client](networking.md#a-budget-for-each-client)) |
| Inputs without an answer | The moves that `Prediction` still keeps to play again over the server's next answer |

"Where the server has everyone" draws a ring on the ground at the place of each player and monster
in the newest world, while the figures stand where the interpolation has them a moment earlier
([Everyone else, a moment in the past](networking.md#everyone-else-a-moment-in-the-past)).

The window counts draw calls on computers. A browser and a phone call OpenGL without the pointers
that `tally.cc` listens at, and there the row shows the renderer's own count of the land.

### The world as its wires

"Show the world as" has the picture, the picture with the wires over it and the wires alone, in
which a triangle is dark with its edges in the color it would have had.

![A standing glass sends a wave through the Meadows that shows the triangles the land is drawn with](screens/wires.webp)

- The fragment shaders draw the wires, since `glPolygonMode` is part of desktop OpenGL and absent
  from OpenGL ES and WebGL. A vertex says which corner of its triangle it is, as (1, 0, 0),
  (0, 1, 0) or (0, 0, 1), and a pixel is on an edge where one of the three numbers it gets is close
  to zero.
- A mesh without an index gets its corners from `gl_VertexID % 3` in `world.vert`. A cloak, a
  waterfall and an outfit share vertices between triangles, and say the corner in `vertexTangent` with a
  `w` of 2, which sets them apart from raylib's default tangent. `Weld` numbers an outfit's corners
  face by face, and keeps a second copy of a corner where two faces can't agree on its number. A blade
  of grass carries its corner in `vertexPosition.z`.
- `client/shaders/wires.glsl` holds the edge's width, the look and the wave, and the shaders of the
  ground, the figures, the grass with its plants, the sea, the falls, the sky and the clouds pull it in
  with `#include "wires.glsl"` ([Shaders](#shaders)). The width is 1.1 pixels on a frame 1,080 high,
  and triangles smaller than a few pixels get thinner edges, which keeps a far tree from filling in.
- A change of look crosses the world as a wave from the player, which `Wires`
  (`client/render/wires.h`) moves at 16 m a second and faster as it goes, to 320 m in about three
  seconds. Its front glows, the new look comes in over about 20 m behind it, and the sky turns as the
  wave ends.

### The standing glass

The terminals of a land ([Fields of an island](world.md#fields-of-an-island)) set off the same view
without its window (`StandingGlass`, `client/render/standing_glass.h`).

- Within 4 m the F key, a click or a tap starts a wave at the terminal, which leaves the picture with
  the wires over it behind. A line over the hotbar offers it (`DrawKeyPrompt`), after loot and gates in
  reach, and the pointer turns into a hand over the terminal.
- Ten seconds after the click the wave runs back from 320 m to the terminal (`Wires::Recall`), in the
  three seconds or so that it took on the way out, and leaves the picture. The terminal can be used
  again from then on.
- With the view on by N, the terminal leaves the look as the player has it.
- The cells of its pane light up faintly behind the cracks meanwhile (`Panes`,
  `client/scenery/terminals.h`), and a low hum from `Ambience` fades over 18 m. At rest a pane is
  dark, apart from one cell that lights for 0.7 s once in about three minutes.
- The view belongs to the client that clicked. The server and the other players get no message.

### Parts of a frame

The checkboxes under "Draw" leave a part of the world out (`Renderer::Parts`), and those under
"With" turn a pass off for as long as the window is open, without changing the settings.

| Checkbox | What it leaves out |
|---|---|
| Sky | The dome with its sun, moon and stars, and the clouds |
| Land | The ground, the trees and the buildings |
| Grass | The blades |
| Water | The sea, the falls, the fish, the lilies and the mirror pass |
| Props | Gates, campfires, drops and what else stands on the land |
| Characters | Players, monsters, pets and mounts |
| Cloaks | The cloth of the cloaks |
| Effects | Skills, fires and marks on the ground |
| Weather | Rain, snow and what the wind carries |
| Fog, Shadows, Reflections, Soft light, Bloom, Light shafts, Anti-aliasing | The pass of that name |

The draw calls and the triangles change with each checkbox, which shows what a part costs. On its
first day the window showed a round trip of six seconds, with 20 worlds a second sent and 10 read
([Reading the worlds](networking.md#reading-the-worlds)), and 23 ms of the game's own work, which
the grass spent writing its tread into a texture that the last frame still drew with
([Grass](#grass)).

## Shaders

The client's shaders are GLSL 3.30 files in `client/shaders`, a `.vert` or a `.frag` each, named
after what draws with them, such as `world.frag` for the ground, the trees and the figures,
`sea.vert` with `sea.frag` for the sea, and `fxaa.frag` for the last pass of the
post-processing. Until 0.118.27 they were string literals in the C++ files that load them.

- As the client builds, CMake runs `cmake/embed_shaders.cmake` over the folder, which writes the
  bytes of the files into arrays in `shaders.cc` in the build folder, compiled with
  `client/render/glsl.cc` into the library `nanommo_glsl`. A browser or a phone carries its shaders
  in the client this way, as a computer does. `EmbeddedGlsl("world.frag")` gives a file's text by
  its name, and a saved or added file builds `shaders.cc` again at the next build.
- `LoadGlslFiles(vertex, fragment)` loads a pair by their names through `LoadGlsl`, which heads
  them for a browser or Android, and takes raylib's own shader for a null name, as the
  post-processing does for its vertex shader. The renderer, the sky, the sea, the weather, the fx,
  the post-processing and the reinforcement learning viewer (`tools/reinforcement-learning/view.cc`)
  load theirs this way.
- With `--watch`, the client reads the shaders from the `client/shaders` beside the content folder
  it watches, such as `data`, and looks at their modification times twice a second. Once a `.vert`
  or `.frag` there is saved, the renderer, the sky, the weather and the post-processing load theirs
  again, and the fx and the land's sea are made anew with theirs, while the game runs.
- A pair that doesn't compile is named on standard error, and the client loads the last text of its
  files that compiled in its place, or the one built into the client, which keeps the game drawing
  while the file is fixed.
- A line `#include "wires.glsl"` in a shader stands for the text of that file from the same folder,
  which `WithIncludes` puts in its place before the shader is compiled. The files shared this way
  end in `.glsl`, are embedded with the others, and are watched with them.
- In VS Code, the extension `slevesque.shader` (Shader languages support for VS Code) colours the
  GLSL in these files.

Tests check that the build embeds `world.frag` as the file has it and that an include line becomes
the file it names (`client/render/glsl_test.cc`).

## The loading screen

A loading screen (`client/render/loading.h`) covers the world from entry, plain dark with
[the logo](#the-logo) standing still in the middle and a tip at the bottom
(`client/ui/tips.h`). Before it, the login screen froze while connecting and gates built the new
land mid-frame.

- The cover fades in over 0.4 s (`Loading::kFade`), over the login screen or over the last picture of
  the land the player leaves.
- Entering a world and building a land each stall their frame, and wait until the cover hides
  everything. `Loading::covered()` turns true once a frame with the full cover is on screen, and the
  land is built in the next one.
- The cover stays up at least 2.1 s from when it went up (`Loading::kShortest`), however soon the land
  is built, which keeps it from flashing by. A land built later lifts it at once.
- The cover then fades out over 0.4 s as well while the fog lifts over 1.5 s (`kLift`), easing out,
  from two metres to the land's own distance, revealing the nearest things first. The renderer draws
  the atmosphere with the lifted fog (`Renderer::set_clear`) and leaves the land's setting alone.
- A long frame counts as 1/30 s, which stops the fade and fog jumping.
- A `Move` to another instance, in a handover or to and from Campus Martius, covers the world from
  when it arrives until the next instance has sent the player's world. The client connects on
  another thread (see [Logging in from the client](accounts.md#logging-in-from-the-client)),
  which leaves the frame free to draw the cover, and builds a land that differs behind it, as on
  entry. Until 0.118.22 it connected within the frame and kept drawing the world it was leaving
  until the next one came.
- What `Loading` does in a frame depends on the stage it is in (`Loading::Stage`), which goes from
  covering to covered and from there to lifting. An enum and a switch on it are what the
  [State](https://gameprogrammingpatterns.com/state.html) chapter of Game Programming Patterns starts
  from, before it gives each state a class.
- `Loading` is kept apart from raylib and ImGui, which lets its tests run without a window.
  `DrawLoadingScreen` draws on ImGui's foreground list, over the interface.

## The logo

The logo is the name in Cinzel Bold, white with a black edge, which reads over a bright land and a
dark sky alike. `scripts/logo.py` draws it from the outlines of the font, which is in `docs/theme/fonts`
since the client ships the picture alone, and needs skia-python. It
writes the picture that the client shows over the login and on the loading screen,
`client/assets/images/logo.png` (`DrawLogo` in `client/ui/logo.h`), and the one on the docs home,
`docs/assets/logo-letters.svg`.

- The edge lies outside the letters at 4% of their size, with mitered joins that keep its corners
  pointed. Where two letters stand close, their edges meet.
- The client's picture has letters 2000 pixels wide, sharp up to a 4K screen, and is drawn from
  mipmaps with trilinear filtering. `--hd` writes one 3200 pixels wide for videos, and `--plain` an
  SVG of the white letters alone, which the bar of the website has, since a black edge doesn't show
  on a dark page.
- Over the login the logo is as wide as the column under it, 400 points at most, and is left out where
  the window is too low for it. On the loading screen its letters take 46% of the width of the screen.

## The login scene

Behind the login screens is the Meadows in the evening, seen from the road outside its town
(`LoginScene` in `client/render/login_scene.h`). The land is the one that the player enters, drawn by
the world's own `Renderer` with the graphics settings of the game.

![Choosing who to play, with the last one already picked](screens/character.webp)

```
 window
 +----------------+------------------------------+
 |  logo          |                              |
 |                |         the town             |
 |  one column    |                              |
 |  for all the   |            characters,       |
 |  steps         |            one in front      |
 |                |                              |
 +----------------+------------------------------+
   LoginScreen       LoginScene
   (client/ui)       (client/render)
```

- `LoginStageOf` works out where the characters stand from the terrain, 24 m before the north gate,
  which `Terrain::WayIn` gives, on the road that leads to it. The clock tower is over the lane behind
  that gate. The place moves with the wall of the town when its size changes in `world.txtpb`.
- `LoginStage::CameraAt` has the camera between two places, one with the town in the picture and one
  close to the characters. It eases from the first to the second once the player picks or makes a
  character, and back after logging out, and drifts by up to 35 cm to the side. In a window that is
  taller than wide the characters are in the upper half.
- The one in front has a warm light (`PointLight::figures_alone`), which leaves the grass and the
  others in the dusk. Whatever they hold, they stand in one upright idle of `rig.txtpb`
  (`LoginScene::kPose`).
- The characters appear by dissolving in the way of [Crumbling away](#crumbling-away). The picked one
  walks to the front and trades places with the one there. A drag turns it, and an owner of a mount
  sits in its saddle.
- `LoginScreen` (`client/ui/login_screen.h`) has the steps, the lists and the text, and gives the
  scene a `LoginView` of them once a frame. The scene answers with where the characters are in the
  window (`LoginSpots`), where the screen takes the clicks on them.
- `Sounds::HearLogin` plays what the place sounds like in the game, such as the wind and the birds.
- The first frame has the form on a dark ground. The terrain and its models are built in the frame
  after it, and the scene then fades in over 1.2 s.
- `App::Settle` builds a terrain, unless the renderer has it already. A player who enters the Meadows
  arrives in the terrain of the login, and one who logs out from there sees the login over the terrain
  they left, which saves building it again.

## The interface

The interface is ImGui with custom shapes, drawn as if cut in wood. The land's name, the tabs and
the other headings are in Grenze Gotisch, and the rest is in Commissioner, whose FlairBold cut is for
large numbers. Letters they lack, such as Greek and Cyrillic ones, come from Alegreya Sans, which is
merged into each (see [Translations](translations.md)). The fonts are in `client/assets/fonts` with
their licenses, and the build copies them next to the client.

| Color | For |
|---|---|
| Ink | The dark behind a window's words, blocks under skills, and drawing on paper |
| Bone | Words and icons on ink |
| Cream | Paper, for the bag, the maps, a quest's picture and tooltips |
| Red | Health, damage and what's hostile |
| Mustard | The one accent, for the tab in front, experience, gold and an item picked |

- The scale is the window height over 1080 points, with a floor of three quarters, times the
  interface size (75 to 150 percent, on the Interface page). ImGui's padding, spacing and text follow
  it, with text rasterised at the drawn size, and our own drawing takes sizes in points through `Ui()`.

### The menu

`GameMenu` (`client/ui/game_menu.h`) is one menu over the whole screen, with seven tabs.

![The skills that Adrian knows, over the hotbar](screens/skills.webp)

| Tab | Key | What it shows |
|---|---|---|
| Character | C | Your character, whom a drag turns, with what you wear, what your bag has to wear, and what you're worth in a fight (`WorthOf`, by the server's own sums) |
| Skills | P | The skills in a grid by school, with the one picked in large. A press of a number, or a drag, puts it on the hotbar, which stays up under the tab |
| Quests | T | The quests you're on, with a picture for the one picked |
| Map | M, or Tab while held | The land from above |
| Crafting | K | The recipes, with what each takes and what you have of it |
| Party and guild | Y or G | Both lists beside each other, as both are about who you play with |
| Settings | O, or H for the help | The settings, the help, Log out and Quit |

- Escape opens the menu at the tab it was closed on, and closes it. The key of the tab in front closes
  it too, and another tab's key goes there. Q and E, or the arrows, turn the tabs and go round at the
  ends. W, A, S and D close it at once, since they walk.
- The world goes on behind it, darkened and blurred by `PostProcess::set_veil`. The HUD, the chat and
  the announcements wait while it's open, and the keys of the world are held back (`GiveKeysToMenu`).
- A blow leaves the menu open, as a weak creature would otherwise close a map you're reading or
  lose a name you're typing. It lifts the dark for 0.9 s, colors the sides of the screen red and shows how much
  health it took. Your health stays up for 4 s after it. Dying and the start of a trade close the menu.
- On the Graphics page the right third of the screen stays clear, which shows what a setting does.
- A tab comes in over 0.16 s and the menu over 0.18 s.

### Windows over the world

The bag, on I, is a separate window, from which items are dragged onto another slot, into a trade or
onto the ground. Talking, teachers, merchants, quest givers, heralds, trades, duels, the chat and the
events have windows over the world as well.

- `BeginPanel` draws a window on a dark slab, and `BeginSheet` on a sheet of paper. A window is dragged
  by its title. `looks::Reink` goes over the vertices of a window once it's built and turns the colors
  of `theme.h` into the inks of its ground, which covers ImGui's own widgets. What `AsDrawn` or
  `OnSheet` drew, such as a paper tile on a dark window, keeps its colors.
- A window over the world fades a little once left alone for 3 s (`kLeftAlone`), over 0.6 s, to 95
  percent. The mouse over a window, or something in it in use, such as a field being typed in, brings it back
  at once, and a window that opens starts whole. `FadeWhenLeftAlone` thins the alpha of each vertex
  the window and the windows inside it drew.
- A window wider or taller than the screen shrinks to it, and one left past an edge by a smaller
  screen or a larger interface size comes back inside (`KeepInside`, in `theme.cc`).
- A tooltip is on paper, 16 points right of the mouse and 10 below, times the interface scale, at 1.5
  times the least (`MouseCursorScale`), which keeps it clear of the pointer. ImGui's `ScaleAllSizes`
  rounds that multiple down, which under a scale of one put tooltips under the pointer.
- Escape closes one thing at a time, which is the menu, then the window of whoever you're talking to,
  then the bag. After that it drops the picked target, and then it opens the menu.

### The HUD

- Drops show the names of the items over them (`client/ui/drop_names.cc`), for the player's own within
  6 m and for the one under the mouse, up to eight. Names that would overlap move up, with a thin line
  down to their item.
- With drops in reach, a line over the player's health shows F, "Pick up" and what it takes, up to three
  kinds with equal ones added up. A click on the line does what the key does. On a phone it is a plate
  over the player's health to tap.
- Your health is over the hotbar, with its number large at the left, and your experience is a thin line
  along the foot of the screen. The target is at the top middle, and a boss has a carved skull beside
  its bar, with marks where its phases change. The party's rows have the names, with a bar under those
  who are hurt. A phone shows up to four hoods with bars, in the colors of the members' cloaks.
- A thin chalk line under your health fills up over the cooldown of a dash and fades within a quarter of a
  second once it is full (`DrawDash` in `client/ui/looks/fight.cc`).
- The bars and the hotbar draw back while you're well, out of a fight and have no target (`looks::Stir`),
  and come up again at once.
- The end of a bar's fill runs out in splinters, and the health lost in the last moment is in bone.
- Names go to those the player asked for in the settings, then the party in mustard, then up to six
  others within 11 m, where there's room between the names and the HUD. The rest get a small mark. A
  hurt monster has a meter, and the target a red wedge. Heads behind the ground, a building or a tree
  lose theirs, which `Sight` tests against the land's shapes.
- Words over the world have a dark edge, and `looks::Dusk` lays still smoke behind the party, the chat, the
  quests, the events and the target, which keeps them readable over snow and grass at noon. It
  fills their box and fades out within 24 points of it.
  `client/shaders/smoke.frag` shapes and shades it as the smoke of the announcements, from noise that is
  worked out once into a texture of 256 pixels a side.
- The compass (`client/ui/compass.h`) shows in lands without a minimap, since the minimap has its marks,
  on the same smoke and with a larger N.
  It covers a quarter turn either side of the camera heading, with the picked monster, quest NPCs,
  gates and the walk target, and the distance to the one nearest the middle. Markers behind you wait
  at its ends.
- `LayOut` (`client/ui/layout.h`) places the pieces for the size of the screen, a phone's safe area and
  the interface scale. The top left stays free for announcements.
- Announcements (`client/ui/announcements.cc`) are written in chalk on dark smoke at the top left, which
  leaves the middle of the screen to the fight. They tell a land or a town on arriving, a town on
  walking in after at least 20 s outside (`TownGate::kAway`), a crossing likewise, a level, a finished quest and a new
  skill. One comes in over 0.9 s (`kComes`), stays for 3.2 s (`kHold`), or 1.3 s with another
  waiting (`kHoldBusy`), and blows away over 1.4 s (`kGoes`), after which the next one comes.
  - `client/shaders/chalk.frag` draws both the smoke and the words. The smoke is noise that drifts and
    that is bent by more noise, thickest behind the words, with slanted strokes where it thins out.
    The strokes keep to the screen and are drawn anew seven times a second, as a hand-drawn film is.
  - A letter is its outline, found where the font's texture falls off beside it, filled with two
    layers of strokes and thinned by a noise that stands for the tooth of a blackboard. A line runs
    across from the left at 620 points a second (`kHand`), behind which first the outlines and then
    the strokes appear.
  - ImGui draws the words as usual between two callbacks of its draw list, which turn the shader on
    and off. The smoke has the soot of the windows and the HUD, and the chalk their light lettering.
- A proclamation (`client/ui/proclamation.cc`) is a title across the screen in Grenze
  Gotisch, "Carpe diem" on dying, held while the player is dead. Its letters rise in 0.055 s apart
  (`kStagger`) over 0.5 s each (`kRise`) above a dark band. Once the letters are in, a gleam whitens
  them in a slanted band that crosses left to right in 1.1 s. It fades over 0.9 s (`kFade`) once the
  player is back.

### How it's drawn

| Piece | File in `client/ui/looks` |
|---|---|
| Strokes that swell, knife-cut edges and hatching, from a seed | `hand.cc` |
| Blocks, meters, paper and carved words | `carve.cc` |
| Icons, drawn as paths | `icons.cc` |
| The grounds, and the ink that stands for each color of the theme | `grounds.cc` |
| The frame of a window, buttons and fields | `parts.cc` |
| Lines, levels, rows and words over the dark | `dark.cc` |
| Health, skills, target, party, the stick and a phone's buttons | `fight.cc` |
| Names over heads | `plates.cc`, `sight.cc` |
| The maps, and the texture they're printed on | `chart.cc`, `town_print.cc`, `castle_print.cc`, `woodblock.cc` |
| Item places, stories and tallies | `pages.cc` |
| The picture over a quest | `headpiece.cc` |


![Carpe diem across the screen after a death in the Ash](screens/carpe-diem.webp)

- An edge takes its cuts from a seed, which differs from one shape to the next and stays the same from
  frame to frame. A shape is cut once and kept as vertices, by kind, seed, size and color (`Stamped`),
  and moved to where it's drawn. Text is laid out per frame.
- The picture over a quest (`DrawScene`) is worked out from the quest, with its land, its monster, how
  many of them it asks for and its id as the seed.
- A skill's icon is one of the drawings in `icons.cc`, found by the Font Awesome code point of the
  skill's `icon`, or that glyph where there's no drawing for it.
- `GuiRenderer` (`client/ui/gui_renderer.h`) uploads what ImGui laid out once per frame, in one vertex
  and one index buffer, then draws its commands from them. rlImGui, which still loads the fonts,
  sent off raylib's batch at each change of texture or clip instead, and an open bag changes texture
  once per item. Lists longer than 65,536 vertices work, since the renderer takes ImGui's `VtxOffset`,
  and what's between two callbacks goes through raylib's batch with the shader they put on.

## The map and the minimap

`CutLand` (`client/ui/looks/chart.cc`) draws a land's map once, as the land is built, from its terrain.
The coast, the hills, the trees and the roads are cut in ink on a texture of 6 pixels a meter for a land
512 m across, or 4 on a phone, and both maps lay that over a sheet of paper (`LandMap`,
`client/ui/map.h`). A town comes from its entry in the world file (`CutTown` in `town_print.cc`), with its
streets and squares as one shape, its wall as stakes or stones, and a small shape to a building, which goes
by the building's kind. Lamps, flags and props are left out. A bridge is drawn over the river with its
planks and rails, a little wider than it is (`CutBridges`).

A castle is on a second texture over the land's (`CutCastle` in `castle_print.cc`), at 6 pixels a
meter, and it comes from the floors, walls and roofs that players walk in
([Storeys](castles.md#storeys)). In the open it shows the roofs and the towers from the south. Under a
roof it shows the storey you're on, cut at 1.4 m over the floor, with its walls, doorways, stairs and
furniture (`LevelAt`). The map keeps the last five it cut. The maps then leave out the NPCs, the
monsters and the players on other storeys, apart from your party, your target and those with a quest, and
a click on the Map walks to the storey it shows.

| | Minimap | Map |
|---|---|---|
| Area | a square of 25, 45 or 80 m around you (plus, minus, wheel) | the whole land, which a drag moves and the wheel zooms |
| Gates, NPCs, quest marks, walk target, party, you | yes | yes |
| Monsters and other players | the picked monster | all |
| Names of the town, of a crossing and of the lands the gates lead to | | where they have room, and for the gates of a crossing once zoomed in |
| Past the edge | the picked monster and quests wait on the rim | |
| Up | north, or the camera heading (Interface page) | north |

- "Show the minimap" on the Interface page hides it, moving the quests up into the corner.
- A land whose entry in the world file says `minimap: false` hides both maps, as Campus Martius does in
  its lobbies and on its field, where they would give away the other side
  ([Lands and gates](world.md#lands-and-gates)). The Map tab says there that nobody has drawn a map of
  the land, the quests move up into the corner, and the compass comes up at the top. A phone's battle
  board takes the minimap's room this way (`LayOut`'s `mapped`).
- A double click on the minimap opens the Map tab, and a click on the map walks you there (see
  [Walking by yourself](worlds.md#walking-by-yourself)).

## Music

In the world the client plays the songs in `client/assets/music`, which are the game's own
([client/assets/music/README.md](../client/assets/music/README.md)). The build copies the folder next to
the client, and a download has it, while the web page and the APK leave it out for its size.

- `client/sound/audio.h` holds raylib's audio device (miniaudio, opened after the window) and the streamed
  song, and `Songs` lists the folder's. Without a sound card, as in a container, the client runs silent
  and logs why, and without songs the music alone is silent.
- A stream plays from two buffer halves of about 0.25 s, `UpdateMusicStream` decoding one while the
  device plays the other. The client calls it per frame, and the music skips when a frame takes a
  quarter of a second.
- `client/sound/jukebox.h` fades in over 3 s on entering the world (`kFadeIn`), rests 45 s after a song
  ends (`kRest`), and fades out over 1.5 s on leaving (`kFadeOut`). `Playlist`, beside it,
  [shuffles](https://algs4.cs.princeton.edu/11model/Knuth.java.html) the songs, playing each once a
  round, and a round doesn't open on the song that closed the one before. Both work from the frame time
  and state, apart from raylib, and their tests need no sound card. A song turns off raylib's default
  looping.
- The Sound page has Volume (raylib's master volume), Music, Effects (steps, skills, gates and
  ambience) and Mute. Sliders span 40 dB, a tenth of the amplitude at the middle, with silence at the bottom,
  since loudness is heard logarithmically.
- Settings are kept in `settings.txtpb` (protobuf text format), in
  `~/Library/Application Support/nanoMMO` on macOS and the XDG config folder elsewhere
  (`~/.config/nanommo` unless `XDG_CONFIG_HOME` is set). Missing fields or a missing file give the
  defaults, hand-edited volumes are clamped between silence and full, and a value that isn't a
  number keeps its default. The client writes the file when a slider is released, to
  `settings.txtpb.new`, then renames it over the old one, which survives a crash mid-write.

## Sound effects

Steps, hits, skills and gates have sounds synthesized in C++, which keeps sound files for them out of the
repo. `Soundboard` (`client/sound/soundboard.h`) turns the figures and the hits of a frame into shots, and
`Mixer` (`client/sound/mixer.h`) plays them on 28 voices in the callback of the audio device.

```text
figures --Casts------> swing or cast sound -+
figures --Footsteps--> step ----------------+--Takes--> Shot --> Mixer --> audio callback
figures --Stow-------> slide ---------------+
contacts ------------> impact or hit sound -+
```

- `client/sound/synth.h` has the building blocks, which are samples at 44,100 a second from -1 to 1, seeded
  noise, a state variable filter (low, band or high pass, sweepable per sample), a sine with a
  gliding pitch, an attack-decay envelope, and a loudness meter after ITU-R BS.1770, the standard of
  broadcasting.
- `client/sound/layers.h` has what the sounds are layered from, such as hisses, clicks, struck notes, thumps
  and the reverb.
- `client/sound/foley.h` has the sounds. A step is the heel, then the rest of the foot 40 to 70 ms later,
  shaped by the ground. `GroundAt` returns the sea, or else the surface the ground colour comes from
  (`SurfaceAt` in `client/scenery/ground.h`), mapped per biome (`underfoot` in the
  [world file](world.md#biomes), `SoundOf`). On a [castle's](castles.md) floors and under its roofs it's
  stone, and on a [bridge](#bridges) wood.

| Ground | Step |
|---|---|
| Grass | soft thud and a brush |
| Sand | hiss of grains |
| Snow | crunch |
| Ashlands ash | dry crack |
| Rock | knock and grit |
| Crypt stone | knock with an echo |
| Wood | low knock of the board with the hollow under it, and now and then a creak |
| Sea | splash and bubbles |

- `PickUp` is a rustle of cloth and a soft knock as something lands in the bag, with the ring of four
  coins for gold. It plays once for all that is taken together.
- `RushOfAir` (`client/sound/swings.h`) is the air of a [dash](gameplay.md#dashing), 0.23 s of noise that
  peaks after 60 ms and is 12 dB lower 130 ms later. Its octaves from 2.5 to 10 kHz are level, and what is
  under 1 kHz is 12 dB lower in all. It has four takes, and those of other players get quieter with their
  number, as skills do.
- `Slide` is the leather of a weapon that goes onto a [back](#weapons-on-the-back), with a little steel
  when it's drawn. It plays at a quarter of a sound's volume.
- A skill's sound comes from its `fx` (see [Moves and fx](#moves-and-fx)), a layer per kind at the
  fx's `from_ms`, which gives new skills sound without extra work. `TARGET` fx sound when a monster
  is picked. The fx color sets the pitch of what rings, two octaves from red up to blue, which makes frost
  ring higher than fire. [How a fight sounds](#how-a-fight-sounds) has the way the layers fit together.

| Fx | Sound |
|---|---|
| `TRAIL` | a rush of air that rises and falls away as the next blow lands, with the shimmer of the blade |
| `SLASH` | a blow per cut, with a click, a tear, a clang and a thump |
| `SPARKS` | a spray of high, short notes, and the blow of a spell where they fly off a monster without a cut |
| `EDGE` | a note that rises and swells until the blow |
| `SHAKE` | the main blow, with air drawn in ahead of it, a gap, a boom and the longest reverb |
| `FLASH` | a crack |
| `RING` | a rush of air outward, with a thump where there's no blow at the time |
| `GLOW` | a soft chord |
| `MOTES` | notes from a scale whose notes don't clash |
| `SHARDS`, `SPIKES` | ice cracks and rings like glass, and earth rumbles under falling debris (`Debris`) |
| `BOLT` | five cracks within a tenth of a second, a buzz, and thunder at the target |
| `WAVE` | a roar that flutters and crackles for fire, and a hum of air for other colors |
| `GLYPH` | the hiss of the point along the letter, under a cut per blow |
| `GHOSTS` | tearing air |
| `SPLASH` | plop, hiss and drips, lower for a bigger splash |

- A gate plays a sound rising two octaves as the cover comes down, or a teleport sound effect from
  `client/assets/sounds/` where one exists, as loud as the synthesised one at its peak. Arriving and
  entering the world strike the land's chord like glockenspiel bars, C major in the Meadows, A minor
  in the Ashlands, a diminished chord in the Crypt and D minor on Campus Martius's field, whose steps
  sound of grass and sand.
- `Takes` (`client/sound/takes.h`) renders a sound in two to eight takes when it's first wanted, on a
  worker thread, or for up to 4 ms a frame in a browser, which has one thread for it. A take has 16 bits a
  sample. The same take doesn't play twice in a row, and pitch and volume vary slightly.
- The takes for a player's swings and for the hard materials around are queued as a figure comes within
  40 m. A sound that is missing when it's needed is rendered on the spot.
- On one core of an M-series Mac, the takes for the swings of one player are ready about 60 ms later and
  hold 2 MB. The hits of a sword on all hard materials add 20 ms and 1.6 MB, and the longest skill takes
  25 ms.
- On load the client finds when each foot bone comes down near its lowest in each clip. The shared
  walk and run put the left foot down at the start of the cycle and the right halfway. `Footsteps`
  tracks each figure's clip time and plays a step at each foot's moment.
- Sounds are full within 4 m (`kNear`) of you, fall linearly to silence at 40 m (`kFar`), and are
  panned relative to the camera.
- `./build/bin/nanommo_sounds`, from `tools/sounds`, plays the sounds outside the game. Up and down
  pick one, and Space plays and draws it. With a folder, as in `nanommo_sounds /tmp/sounds`, it
  writes them there as WAV files without opening a window or the speakers. There's a reel for each pair of
  weapon and hard material (`hit-sword-bone.wav`), for misses, for each skill and for a walk and a run on
  each ground. `combo-sword-armor.wav` has the basic attack on the Living Armor, and `fight-20s.wav` a
  scripted fight of six players in the Meadows, which run through the game's `Soundboard` and `Mixer`.

### How a fight sounds

A blow is two sounds, the swing and the hit, which play apart. `Fx` (`client/figures/fx.h`) reports a
`Contact` on the frame a player's blow reaches its hit time, which is the frame the hit stop starts on.
`BeatsOf` (`client/figures/blows.h`) has the times, from the weapon for a basic attack and from the skill
for the rest, and `StruckBy` lists the monsters in reach. A miss has an empty list and sounds of the swing
alone.

The hit depends on the `material` of the monster ([Monsters](monsters.md#what-a-monster-is-made-of)). All
hits have a `Boom` under them (`client/sound/boom.h`), which is a crack of 8 ms, noise in eight bands from
55 Hz to 7.8 kHz with a decay per band, and a sine that falls below 90 Hz within 6 ms. The bands from 210 to
430 Hz fade with a time constant of 20 ms, since a longer one sounds like a wooden box.

| Material | Hit | Swing of a basic attack |
|---|---|---|
| `BONE`, `PLATE`, `STONE` | `Impact` (`client/sound/impacts.cc`) by weapon, material and weight | `Swing` (`client/sound/swings.cc`) |
| `FLESH`, `SHELL` and players | `HitSound` (`client/sound/strikes.cc`) from the fx of the skill, with a layer for the material | the rush of air from its `TRAIL` |

- A swing without a target sounds as one at a hard material does, and louder, since a hit seldom follows.
- `Bladed` tells the skills that hit with the weapon, by a `SLASH`, or by a `TRAIL` in a skill with `blows`.
  The spells keep their blows in the sound of the cast.

#### Hits on hard materials

An impact is a `Boom` with a layer for the material over it, at half of its level and 0.85 of it for bone.
The layer is modal synthesis, which is a sum of decaying resonances set off by a contact force, with noise
in bands that decay at different rates (`client/sound/matter.h`).

| Material | Made of |
|---|---|
| `BONE` | short, stiff bars at 520 to 1,250 Hz that decay within a few milliseconds, and splinters |
| `PLATE` | a damped plate from 260 Hz up, the ring of the blade and a rattle of the other pieces |
| `STONE` | a click, grit and the ring of the blade |

- The contact lasts 0.12 ms for a sword and 3 ms for a fist, and a longer one has less energy above
  1 kHz. A heavier weapon has a lower thud.
- The third swing of a basic attack is heavy, and a kill or the last blow of a skill that shakes the camera
  has the heaviest hit. A kill is predicted from the damage of the last hit, since the server reports the
  death about a round trip later.
- The air of a swing is an [Aeolian tone](https://en.wikipedia.org/wiki/Aeolian_sound) for each of seven
  sections of the weapon, at 0.2 times its speed over its thickness. It peaks 22 ms ahead of the contact
  at under half of the level of the hit, which keeps the onset of the hit clear.

#### Hits from the fx of a skill

`client/sound/strikes.cc` puts a skill's layers together in the style of sword fights in Korean action
MMOs, where a swing is a short, bright rush of air, a hit is several sounds at once, and a combo grows
toward its last blow.

- `CastSound` has the layers of a skill without its hits, and `HitSound` one hit from its first cut on. Both
  take their gain from the skill as a whole.
- A hit starts its two layers on the same sample, which are a `Boom` as long as the weapon is heavy, and a
  tear of noise that sweeps down from 5,200 Hz to 1,100 Hz, fainter for a hammer or a staff.
- In a run of cuts the pitch climbs up to five semitones. The last cut is louder, lasts longer and sends
  more to the reverb. The three swings of a basic attack are a run too, from Strike to Overhead Cut.
- The blow at a skill's `SHAKE` is its main one, and the size of the shake sets how heavy it is. Up to 0.4
  seconds of air drawn in lead to it, then all that sounded before it stops 30 ms ahead, and the blow comes
  out of the silence. Its `Boom` is up to 1.9 times as long, and comes back at half of its level after 70 ms
  and at 0.28 of it after 150 ms.
- A skill breaks the ground when its shake is 0.3 m or more and it has `SPIKES` or `SHARDS` of earth, as
  Earthsplitter, Skyrend, Scorched Earth and Heart of Stone do. Its main blow is `Quake`
  (`client/sound/quake.h`), which is noise in nine bands from 62 Hz to 13 kHz with a decay per band, repeated
  after 75 and 160 ms, under a crack and a cloud of 95 grains. It takes the place of the `Boom`.
- The reverb is a feedback delay network of four lines, in stereo, which takes 0.35 to 0.9 seconds to go
  quiet and gets darker on the way.
- A skill is brought to -9.7 LUFS over its loudest 0.4 seconds, plus up to one for its shake, and a swing to
  between -13.3 and -10.8 over its run, since we hear far more of them. The soundboard plays a skill another
  3.2 dB louder than a swing (`kSkillLevel`), and the limiter of the mix holds its peaks.
- A basic swing sounds of the weapon in the hand (`ArmOf`), which the item's look tells. A sword longer
  than 1.5 m whose blade is wider than 10 cm is a greatsword.

| Weapon | Swing | `Boom` |
|---|---|---|
| Sword | short and bright, with a shimmer | a tear |
| Greatsword | longer and lower | 1.2 times as long, with a tear |
| Spear | the shortest and highest | 0.9 times as long, with a softer tear |
| Axe | low | 1.15 times as long, with a softer tear |
| Hammer, mace | the lowest, a rush without a shimmer | 1.35 times as long, nearly without a tear |
| Staff | soft | 0.95 times as long, nearly without a tear |

- Your own hits add a short sound of what they land on (`Struck`), which is a crack for shell and a soft
  thud for flesh. A spell adds a rattle on bone and plate as well, and grit on a tower's stone.
- A skill has two takes, a skill designed from parts one, and a duller copy for when others use it. Those
  play at 0.6 of your volume, and lower as more of them start within about a second (`Crowd`), which keeps
  a crowd of fighters about as loud as one of them.
- A skeleton's swing starts late enough for its rush of air to end as its blow lands.

### The mix

`Role` is the priority of a sound. A sound that finds no free voice takes over the faintest voice of the
least important role, which keeps a player's own hits in a crowd.

| Role, in order | Voices at most |
|---|---|
| your hits | 10 |
| gates and mentions | 3 |
| your swings and skills | 6 |
| hits of others | 5 |
| swings and skills of others | 4 |
| your steps | 4 |
| steps of others | 8 |

- Hits of others on one hard target within 35 ms play as one.
- Your hits turn the steps and the sounds of others down by 6 dB for about 70 ms.
- Impacts and the swings that go with them lose their highs with the distance, from 18 kHz near to 3.3 kHz
  at 40 m, and send to the echoes, which are five early reflections in the open and a short reverb on
  stone floors. The other sounds are `dry`, which plays them as rendered.
- A limiter that looks 2 ms ahead keeps the peaks under -1 dB.

## Buildings

A town's buildings and its stone wall are built in code from the numbers and colours of the town in
`data/world.txtpb` ([Town buildings](world.md#town-buildings)), in the flat-shaded low-poly style of
the trees and the palisade. `client/scenery/shapes.cc` has the pieces they share, such as a block, a
frustum between two outlines of as many corners, a bar between two points and a cone, each turned
by a building's frame, whose x runs across its front, y up and z out of its front.

- `PlaceBuildings` stands each building on the ground. Its floor is the highest ground under its
  footprint, and its footings reach down past the lowest, so that a house on a slope stands on a
  plinth of stone. A gatehouse at a way in stands on the street where the wall crosses the way.
- Stone comes in courses, a block or a ring's face at a time, each a little lighter or darker by a
  hash of its place, which reads as masonry from near and as one surface from afar.
- Wood has the alpha 254, which gives it the world shader's grain, as the palisade's logs have.
  Windows and arrow slits have the alpha 251 (`kLamplit`), and the shader mixes them towards a warm
  lamp's light as night falls, from the atmosphere's `lamplight`, which `Paint` raises from 0 by day
  to 1 at night. `WindowLights` (`client/scenery/ground_map.h`) finds the panes of each window in a
  chunk's mesh by that alpha and puts one warm point light 0.9 m outside of it, which lights the
  street in front of a house at night.
- A planted fir and a wild one are drawn by `AddFir` (`client/scenery/firs.cc`), a trunk and tiers
  of drooping boughs, and a planted broad-leaved tree by `GrowTree`, as a wild one is.
  `AddDecorations` hangs what a building wears where `AddFir` says its boughs are, or on the highest
  of a building's faces over its middle. A fir's bulbs have the alpha 250 and a star 249, which the
  shader draws in their own colour, brighter as `lamplight` rises, and the bulbs twinkle by the
  renderer's `clock`, out of step with one another, from a hash of the last bits of their colours,
  which `AddBulb` nudges from one bulb to the next. At night a fir that wears lights also casts a
  warm light round it (`TreeLights`), which is among the town's [lamplight](#lamplight).
- What stands still goes into the chunk it stands in, with the ground and the trees, which draws it
  in the chunk's one draw call, culls it with the chunk and casts its shadow into the shadow map.
  The ground round each building's foot is marked bare earth.
- A windmill's sails, the cloth of the flags and of the watchtowers' pennants, and the hands of a clock
  tower, which tell the land's time of day, move (`Movers`), in a mesh that `Renderer::Animate` fills again each frame. The sails turn at the windmill's
  `turns`, faster in a stronger wind. The cloth is a grid that flies out the way the wind blows,
  easing round over a few seconds, ripples in a wave from the pole to its free end, faster in a
  stronger wind, and hangs down the pole in a calm. A pennant narrows to its tip, and a flag's end
  is cut into its tails. Smoke rises from the chimneys in soft sprites that swell, drift downwind and
  fade (`DrawChimneys`).

### Fountains

`BuildFountain` (`client/scenery/fountain.cc`) builds a town's fountain into the chunk it stands in, with a basin of
coursed blocks, a coping, a tiled bottom with coins on it, a turned stem, scalloped bowls and moss, which grows thickest
where the water runs. The heron's lantern is lit at night with the windows.

- `WaterOf` gives the surfaces (`Pool`) and the sheets of falling water (`Spill`), which `Spills`
  (`client/scenery/spills.h`) draws as one mesh with `spill.frag`.
- A sheet leaves the lip at `kSpillSpeed` in the curve of a falling stream, narrows on its way down and is torn into
  strands. A pool takes rings from where the sheets land, and is clear enough elsewhere to show its tiles and coins.
- The print style draws the water in two tones of the ink that the sea takes at that hour, with long strokes of bare paper
  that move down with the water and thin arcs that spread over the pools. Lamps and lit windows color the strokes at
  night. The sheets are opaque there and write depth, while the other styles blend them over what is behind.
- `Spills::Draw` lowers the frame's alpha by how much the water hides, which keeps the outlines of a style off it.

### Clockwork figures

`Automatons` (`client/scenery/automatons.h`) draws the figures of `data/automatons.txtpb` that a town places
([Automatons](world.md#automatons)), through the same `Instances` calls as the players and monsters.

![A clockwork violinist plays in the square for Elaine and Nimue](screens/automatons.webp)

- `CueAt` turns the time since the program started into an act, a clockwork time that runs at the rate of the act in
  steps, and the weight of the act before while the two blend.
- `Rigging::Pose` poses the players' rig with the moves of the act, the same as for a skill, and turns the joints that spin.
  The hands are held on the bow, the broom or a pawn by the inverse kinematics of the skills' `tracks`.
- A figure is one mesh, in which a piece is rigid on a single joint and what stands still, such as the plinth and the chess
  table, is on bone 0. The matrices are uploaded when the clockwork has moved, which it does up to 70 m from the camera, and
  a figure is drawn up to 140 m away.
- The programs start and repeat by the time since the Unix epoch, which the client passes to `Renderer::set_wall_clock`. All
  clients show the same bow stroke at the same time, as far as their clocks agree.
- `Renderer::playing` tells the sounds which loops play, where and how far into them the figures are.

### The town's wall

`StoneWall` (`client/scenery/stone_wall.cc`) builds a town's wall from the numbers in its entry as the land
loads, in pieces of 2 m that go into the chunks they stand in. Its collision, the camera's boxes along it
and the maps come from the terrain's outline of the wall alone, which the relief stays within half a meter of.

| Part | Where | What it does |
|---|---|---|
| The line | `WallLine`, `client/scenery/wall_line.h` | Holds the wall's center line, its normal and the ground under it at steps of 0.1 m, by the distance along the wall, and the runs between the gates |
| The faces | `WallShape`, `client/scenery/wall_line.h` | Gives the edges of the courses, how the wall narrows toward its top, where courses have fallen, and the buttresses |
| The stones | `Mason`, `client/scenery/stone_wall.cc` | Lays the blocks, the boulders at the foot, the slabs and merlons on top, buttresses, spouts and the piers at the gates over a core of mortar |
| The ivy | `GrowCreepers`, `client/scenery/creepers.h` | Covers stretches of the wall with leaves, from the foot up |
| The plants in the joints | `GrowTuft`, `client/scenery/creepers.h` | Grows grass, ferns and flowers in joints and in the holes of fallen blocks |
| The moss | `BlendWall`, `client/scenery/stone_wall.h` | Has the ground climb the foot, as it climbs a trunk, and turn into moss above it |
| The plants along the foot | `PlaceVerges`, `client/scenery/undergrowth.h` | Adds the wall's `verges` to the undergrowth |

- The courses follow the ground along the wall's line, evened out over a few meters, and low courses
  are the tallest. Noise moves an edge of a course up and down along the wall, a thick course is laid as two
  thin ones in places, and joints keep 11 cm from the ones under them.
- A block is an outline of four corners moved at random, with a chipped corner in some, and a front that
  stands up to 6 cm proud of the face or 1 cm behind it, with a bevel round it. The bevels on top are lighter
  than those below, which draws the relief without a texture.
- The leaves of the ivy lie over one another in clumps of about 0.6 m. A clump bulges by up to 15 cm, and
  its leaves take the normals of the bulge, which gives the styles one shape to shade in place of each leaf.
  Behind them lies a layer in a darker green.
- A leaf has the alpha 248 (`kCreeping`), which the world shader reads as the surface `kCreeper`. It is lit
  by the sun and shaded by what stands in front of the wall, while its reads of the shadow map start 0.2 m
  off the wall, which leaves out the shadows of the leaves on one another. The print draws it in the
  ink of the foliage, and the styles with lines draw none inside a clump.
- The wind moves the leaves on the wall by about a centimeter and the ends of hanging stems by up to 6 cm.
- The grass grows up to the stones, and stands taller beside them as it does beside a trunk.
- The two faces of the wall lie apart in the mesh of a chunk, in pieces 2 m long that `TakeFaces` splits off. The
  renderer leaves out the pieces that the wall hides from the camera, and in the shadow map those it hides from the
  sun (`BehindWall`). That is 30 to 45% of the triangles of the wall in view.

### Houses

`HouseBuilder` (`client/scenery/houses.cc`) builds a house from the numbers in its entry with a
`Carpenter` (`client/scenery/carpentry.cc`), which measures in the house's own meters and moves each
corner as the house leans, bends and twists with its height. What touches the ground stays on the
footprint, and a test holds the walls to it up to a player's head. The quirks roll from the house's
`seed` with integer hashes, which come out alike on each machine.

The two divide the work as the [Builder](https://www.geeksforgeeks.org/system-design/builder-design-pattern/)
pattern does. `Carpenter` has the steps, such as walls, timbers and windows, which add their faces to
the `BuiltParts`, and `HouseBuilder` is the director that calls them in order, from the footings to the
roof. The lamps and the props of a street are made with the same `Carpenter`
(`client/scenery/street.cc`).

- Each floor over the ground floor stands a few degrees out of line with the one under it and juts out
  on brackets. Its walls are panels about a meter across, for the bend to show, under timbers in one of
  six patterns or plaster with quoins. The ground floor is laid in stones with an arch round the door.
- `RoofShape` gives the height of a roof at each place in plan, with the ridge hanging in the middle and
  the eaves sweeping out. `AddRoof` lays courses of tiles over it, `AddDormer` and `AddChimney` cut into
  it, and `AddGables` closes the walls up to its underside.
- Where the town has `snow`, it lies longest under the ridge and slides off the eaves in ragged edges, by
  a noise over each slope. Sills, signs, lamps and carts wear a cap of it, icicles hang from the eaves,
  and `DriftSnow` heaps it on the ground along the walls that face away from the sun.
- `BuiltParts` keeps what a building is made of in three lists. The `solid` ones, such as walls, roofs
  and chimneys, are closed, which a test checks edge by edge, and cast shadows. The `trim`, such as
  the fronts of timbers, shows from afar without casting a shadow. The `fine` ones, such as tiles,
  panes, stones, cobbles and the sides of timbers, are drawn in squares of 16 m within 46 m of the
  camera, or 24 m on a phone and in a browser.
- `Renderer::Draw` goes through the pieces from the nearest on, with what lies on a wall before the wall,
  which lets the GPU skip what they hide.
- Signs and strings of lights sway on the GPU. `Triangles::Sway` gives a corner how far the wind moves it
  in its vertex, and `world.vert` moves it by the renderer's `swing`, which grows with the wind.

### Streets

`LayCobbles` (`client/scenery/paving.cc`) lays each lane in rows across its way and each square in rings,
a stone at a time, as high as the terrain says players stand. The ground's own mesh sinks under them
(`SunkFor`), a plain bed shows between them and from afar, and grass and plants keep off them. A cobble has a
flat top with sides that slope down to the joint. One in seven stands about 2 cm higher and is lighter in
color, and nearly one in five has settled lower and is darker, which makes the relief readable from the height
of the camera. In the Meadows a road goes on from the end of the lane at each of the four ways in.

A lane that ends in the open goes on for 8 m (`Paved::kFrays`), where it narrows to 40% of its width
(`Paved::Frayed`). The bed stops, the ground comes back up over the first third, more and more cobbles are
missing, and the ones left are smaller, mossier and further apart.

### A crossing

`RaiseCrossing` (`client/scenery/crossing.cc`) builds the platform a land gathers its gates on
([Crossings](world.md#crossings)) once, as the land loads, in the pieces that carry the town's buildings to the
chunks of the land.

- Stones lie in rings round a medallion, a row at a time. `Outside` cuts them where a path or the yard of a gate
  crosses them, into convex pieces, which `Slab` insets for the joints.
- `Growth` puts moss and tufts in the joints, more of them toward the edge.
- A taper is a six-sided stone in six courses, which leans a little and thins to half its width at the top, where an
  iron bowl holds the fire.
- `DrawFlames` draws the fires of the tapers and the ruin as two layers of a flame shape that turns to the
  camera, in one batch. By night each one is a point light, whose reach comes from the height of its flame.
- `CrossingScene::bulks` has the boxes of the basalt, which the follow camera stays in front of.
- A gate on a crossing is the same set of cubes as elsewhere, turned to the center (`Turn` in
  `client/scenery/gate.cc`).

### The magic of a gate

A knot of strands hangs 2 m over the platform of a gate, in the `magic` of the biome it leads to
([Biomes](world.md#biomes)). `Knots` (`client/scenery/knots.cc`) builds one mesh of about 7,000 triangles for all
gates and draws it once per gate in view. The vertices hold which part they belong to and where on it they lie,
and `knot.vert` works out their places on each frame from three numbers.

| Uniform | Range | Meaning |
|---|---|---|
| `phase` | s | how long the knot has moved, which runs at 0.8 of the clock at rest and at 1.7 near a player |
| `anger` | 0 to 1 | how close the player is, from 11 m down to 2.5 m, eased over about a third of a second |
| `gulp` | 0 to 1 | how far the knot is into swallowing a figure |

| Part | How it moves |
|---|---|
| 10 tongues | Two follow each other round each of five closed loops, tilted at different angles. A stretch of a loop leaves the knot at irregular times and returns |
| 5 whips | Shoot out of the core, come loose at the foot and return. All five reach for a figure that goes in |
| Core | A ball whose spikes change places nine times a second |
| 14 shards | Fly off and shrink |
| 3 bolts | Reach one of the crystals over the pillars for a tenth of a beat, two times out of three |

`knot.frag` gives them three flat tones, with an edge of ink where a surface turns away from the camera and cracks
of light in the dark core. The tones don't depend on the time of day. Between two poses of a figure the knot keeps
its shape too when the game holds poses (`Knots::set_rate`).

A player who arrives stands with the gate behind them, where the camera looks through its knot. The strands keep
1.4 m off the line from the camera to the chest of the player there, the core shrinks to nothing and what still
crosses the line is discarded, which leaves the player in the middle of a wreath. A strand also thins from 2.6 m
off the camera and is gone at 0.7 m. A click goes through a knot that stands between the camera and the player.

A player on the way through a gate is drawn into the knot over 0.6 s and dissolves on the way
(`Renderer::Swallow`), as do others who leave from a gate. `PickKnot` finds the knot under the pointer.

### Bridges

`BuildFootbridges` (`client/scenery/footbridge.cc`) builds the mesh of each of the land's
[bridges](island.md#bridges) from the deck that players walk on, with rolls from a seed that its place
gives. The whole of it goes into the meshes of the chunk that its middle is in.

| Part | How it's made |
|---|---|
| Deck | Planks 17 to 33 cm wide laid across, with gaps of 1 to 6 cm, ends that stick out by 5 to 27 cm, and a slight skew and tilt. Two are newer wood |
| Beams | Two under the planks, hewn, with a thickness that changes along them |
| Rails | Posts about every 1.9 m that lean a little, a handrail that dips between them and lies on their inside, a thinner rail at half the height, and one or two braces in most bays |
| Piles | Round logs, darker and green up to 16 to 26 cm over the water, with a beam across their heads, a cross between the two of a pair and struts up to the beams |
| Ends | Stones along the bank at both sides, and a taller post with a lantern of the town's kind on opposite sides |
| Growth | Moss from the ends of some planks inward, in some seams and on some posts, more of it in damp stretches, of which a bridge has at least two, and ivy up three posts and along the rail beside them, whose leaves sway as those on the town's wall do |

The planks, rails, piles and posts cast shadows and show in the river's mirror. The nails, cracks and moss
are in the fine meshes, which are drawn within reach of the camera. The bridge lanterns light up with
those of the roads (`BridgeLanterns`).

### Lamplight

A town's windows, lanterns and lit tree shine on the walls and the cobbles round them and leave the ground
between them dark. `Lamplight` (`client/scenery/lamplight.cc`) works their light out once as the land loads,
on several threads. It fills a grid of 25 cm cubes with the town's solids, walks from each corner of the
ground and the buildings to the lights in reach, and keeps the light that arrives and how shut in from the sky
the corner is, as under eaves and in alleys, in the vertex attribute that holds a tangent in other games.
`world.frag` adds the lamplight as `lamplight` rises at dusk and darkens the sky's light by the rest, at the
same cost for one lantern as for forty. Up to three quarters of the moonlight gives way to it, since a moon
over a lamp would wash the pool of light out and draw a house's shadow through it.

Figures, grass and puddles get the same lights from the `GlowMap` ([Post-processing](#post-processing)) when
soft light is on. The map keeps the share of its light that the land is painted with in the alpha of its
colors, which `world.frag` leaves out where it draws the land. A light for the figures alone has twice
its share there, which grass and plants leave out as well. `Lamplight::SightFrom` walks the grid from each
light on 48 ways round it, and a row of a small texture holds how far it gets before a wall on each, which
stops the light in the map there as well. A town's campfires, which flicker and burn by day too, are in the
map alone, with their own sight and a reach of 6.5 m where a fire in the wild has 15 m.

The windows glow in colors a little apart, since panes differ from each other, and some rooms are dark.

### The camera in town

`BulksOf` gives the camera a box for each floor of a house, which juts out and leans as the floor does
(`BulksOfHouse` in `client/scenery/houses.h`), and a box for the roof, whose sides lean in up to the ridge.
The clock tower and the other towers have theirs too, and `WallBulks` adds boxes along the wall round the town,
open at the four ways in. `FollowCamera` comes in front of one that stands between it and the player at once,
backs out again at leisure, and looks from higher up where the player stands with their back to a wall, 1.6 m
away at its nearest (`kCornered`). In an archway it comes in as close as 1 m. Chimneys and dormers have no box,
since the camera would jump in and out as the player walks past them, and they can hide the player for a moment.
A sign that hangs between the two isn't drawn
(`Hides`).

The client builds the town again with the land, so that saving `world.txtpb` while the client runs with
`--watch` redraws them, as it does the palisade.

### What gives way to the camera

A camera that follows the player from 4 to 40 m passes through the crowns of the woods. `Parting`
(`client/render/parting.h`) says how much is left of a leaf, a trunk or a wall at a place, and
`parting.glsl` has the same sum for the GPU.

- Near the lens a surface thins out and is gone before the camera reaches it, which keeps the camera from
  showing the inside of a crown. At 15 m from the player, leaves start to thin 4 m from the lens and are gone
  at 1.4 m, trunks from 1 m to 0.3 m, and walls from 0.6 m to 0.25 m.
- Between the lens and the chest of the player the leaves lose up to 55% of their dots, in a round part with a
  soft edge that narrows toward the lens and grows with the distance of the camera. Walls stay solid there, since
  the camera moves in front of them. What stands beside the player or behind them stays whole.
- A trunk that hides the player fades as a whole, with its boughs and roots, to a third of its strength
  (`TrunkFades` in `parting.h`). A hole in it that followed the camera would draw more attention than the player.
- Boughs more than 4 m over the player go by the rule of the trunks at first and by the rule of the leaves
  from 9 m on, so that a crown doesn't leave its branches in the air.

| Left | Leaves | Trunks and boughs | Buildings and the town's wall |
|---|---|---|---|
| Whole from the lens, at a distance of d meters | 1 + 0.2 d, from 2 to 6 m | 1 m | 0.6 m |
| Gone | 0.35 of that | 0.3 m | 0.25 m |
| Half the width of the thinned part at the player | 1 + 0.13 d | | |
| Half its height | 1.4 + 0.13 d | | |

`TrunkFades::Update` looks once per frame for trunks on the line from the camera to the chest of the player. A trunk
counts when it hides the body up to 20 cm on both sides of its middle, which leaves out a trunk thinner than that.
It stays solid for half a second, long enough for a player to run past it, and then fades within a quarter of a
second. It comes back in the same time once its edge is 30 cm away from the middle of the body. At most two trunks
fade at once, those nearest to the middle.

`Renderer::DrawFaded` blends such a trunk over the finished land, figures and water. `DepthLayer`
(`client/render/depth_layer.h`) first takes the depth of the faded trunks alone, and `parting.frag` then draws the
pixels that match it, which blends the nearest surface of a trunk once, independent of the order of its triangles. The
trunk leaves no depth in the frame, and the outlines that a style finds in the depth belong to what stands behind
it. `LayerEdge` in `parting.glsl` draws the outline of the trunk from the layer, at the same strength as its wood. With a
trunk 4 m in front of the player this and the thinned leaves take 0.4 ms of the GPU on an M4 Pro at 1920 by 1028.

Leaves, and all wood close to the lens, are drawn in dots a pixel wide and without blending. Which dots go first comes
from the place of the pixel on the screen, by a sequence that spreads them evenly at each share
(`Parted` in `parting.glsl`). They keep still while the camera moves, and what's behind shows through as if
through a veil. Where several leaves lie behind each other, the dots of the nearest one that is left win, which
saves sorting them. An art style with drawn lines would put one round each dot, and the dots write the same mark
into the frame as a blade of grass does, which tells it to leave them out.

The dots need a `discard`, which would cost the whole world the sorting described under [Crowds](#crowds).
`parting.frag` is `bark.frag` with `PARTING` defined, and it draws few triangles. `LoadChunks` notes where the
mesh of a chunk has its trees and buildings, in runs of 48 triangles with a box round each (`Chunk::Stand`). For
each frame `Renderer::Part` picks the runs that reach the lens or the thinned part and those of a trunk that
fades, `DrawWhole` and `DrawBark` leave them out of their chunk, and `DrawParting` draws them after the rest of
the land, where the depth of what is nearer already hides some of them. The shadow map and the mirror in the
water draw the whole chunk, so a tree that dissolves or fades keeps its shadow. On an M4 Pro at 2560 by 1440
this takes from 0 to 0.35 ms of the GPU in the woods and in the lanes, and about 0.6 ms while the lens is in the
middle of a fir, where a part of it goes to the land that the needles hid before.

`Renderer::set_camera` asks for it with its second argument, which the world sets and the login scene and the
cinema don't. The magic over a gate opens instead of thinning out ([The magic of a gate](#the-magic-of-a-gate)). A
name shows through leaves that have thinned in front of it (`Sight` in
`client/ui/looks/sight.h`). Plants shrink into the ground within 2.4 m of the lens instead, as grass does within
1.8 m.

## Grass

Grass grows on the ground that has the color of grass, as opaque blades that the graphics card places
from their numbers. A biome says how it grows with its `turf`, and a land adds `pastures` where it
stands tall, low or not at all ([The world file](world.md#biomes)).

| Part | Where | What it does |
|---|---|---|
| Where it grows | `Meadow`, `client/scenery/meadow.h` | Works out for each square meter of a land how much of it is covered, how much of that is tall and how well it grows, from the land's seed and the world file, as the land loads |
| What presses it down | `Tread`, `client/scenery/tread.h` | Keeps which way the grass is pushed in squares of 0.25 m, 32 m across round the player, and lets it rise again |
| Drawing | `Grass`, `client/scenery/grass.h` with `grass.vert` and `grass.frag` | Picks the tiles in sight, and places, bends and lights their blades |

- It keeps off water, beaches and steep rock through the ground's height and slope, and off trunks,
  boulders, gates, campfires, falls, bridges, roads, buildings, the town with its wall and the trodden ways in.
  The turf's `shade` thins and lowers it under trees. A texel also holds how far off the wood of the
  nearest trunk or stone wall is, up to 2 m, by which blades keep out of it and stand up to 70% taller beside it.
- The land is cut into tiles of 8 m. A tile holds up to 8,192 blades, whose places, facing and clumps
  come from one texture that all tiles share, turned by quarters from tile to tile. The first blades of
  the texture are spread as evenly as all of them, which lets a far tile draw fewer of them and still
  look even.
- The shader reads the ground's height, normal and color from a texture with a texel per corner of the
  ground, on the same triangle that the ground draws. A blade starts from the ground's own color and
  runs to the color of its tip, which varies by patches.
- Past 7.5 to 10 m, by the setting, blades shrink into the ground one by one as others grow wider, and
  their color fades into the ground's. A blade is 5 triangles near the camera, 3 from there and 1 far
  off, and at least about a pixel wide, which keeps it from flickering.
- The light, the clouds' shade, the shadow map, the light map of the fires and windows, the haze and the
  fog are worked out per corner of a blade as `world.frag` does per pixel, from the same textures. The sun shines through blades that stand between it
  and the camera, by the turf's `shine`. Grass casts no shadow, and the water doesn't mirror it.
- The weather's wind bends it, in gusts that roll across the land along the wind. It hardly moves in
  calm air and lies almost flat in a storm. The gusts move by a distance that adds up from frame to
  frame, since a turn of the wind would otherwise throw them across the land.
- Players, monsters, mounts and pets lean it aside by about a third of the way to the ground, and it rises
  again behind them over about a second. Toward the edge of the map that keeps this, 11.5 to 15.5 m from
  the player, the lean fades out.
  The tread goes to the GPU as a texture, written to four textures in turn. Written to one, the
  upload waited each frame until the GPU had finished the frame that drew with it, which took 23 ms
  of a frame on a busy GPU.

`Renderer::Feet` gives what leans it and by how much. It leans round monsters by their size and 1.5 m round
the player's target. A drop presses it lower within 1 m, a monster's blow blows it half down over its reach as
it lands, and the ring of a duel's flag lays it flat within 16 m of the player.

The Grass setting has Off, Low, Medium and High.

| Setting | Share of the blades | Thins out from | Ends at |
|---|---|---|---|
| Low, the default on phones and in the browser | 40% | 7.5 m | 40 m |
| Medium | 70% | 9 m | 58 m |
| High, the default on computers | 100% | 10 m | 78 m |

## Corruption

Corrupted monsters and corrupted ground are covered in cells, which are square, near black and set on a
strict grid. The cells are drawn alike in all of the art styles. A face has one of three dark values, for
the top, the side toward the sun and the side away from it, and the larger faces have an ink line
round them. Some of the cells that stand out have a hairline of one cold color along an edge.

![Gawain faces a corrupted Woolly Mammoth, whose body comes apart into black squares](screens/corrupted.webp)

- `Cuboid` (`client/render/cells.h`) is a cell, and `MeshOf` packs a list of them into a mesh with the
  state of a cell in the attributes that the mesh leaves free. `cells.glsl` places the cells in the
  vertex shader. A patch is one draw call with its life in the uniforms `grown`, `clock` and `phase`,
  while the cells of figures go through a second `Instances`, where the monsters of a kind that share
  a variant are one instanced call.
- Four kinds of cell share the grid. A black one is the usual, a cut one keeps the color of the surface
  that it lifts, a bare one is the paper of the print, and a frame is the outline alone.
- The cells hold still for 5.5 s and change within a sixth of a second, in two steps. In a change about
  one row in fourteen sinks by a pitch, while the rows of the change before come back up, and one cell
  in 170 slides out.
- The hairlines are measured in pixels with `fwidth`, which keeps them 1.6 pixels wide at each
  distance, and faces under 7 pixels across are drawn without them.
- `Infest` (`client/figures/corruption.h`) covers a skinned body. It lays a grid over the bind pose with
  a pitch of about a fiftieth of the size of the body, and puts cells of one, two and four pitches where
  the surface passes through, with the larger ones on the flat parts, where they don't stick out. They
  start from one place on one side, which is the head, a shoulder or a leg, and thin out from there over
  an eighth to a third of the surface. A bone thinner than five pitches gets bands two pitches wide that
  are as wide as the limb, and the cells on an antler are as wide as its branch. A cell follows the bone
  that most of the surface under it follows. A kind has three variants, which the id of the monster
  picks. Spiders have no skin, and `PartCells` covers the parts of their bodies and legs.
- `Overrun` (`client/scenery/blight.h`) covers a patch of ground, in cells of 100, 50 and 25 cm that
  follow the terrain. Their heights come in steps of 5 cm, and groups a meter wide stand higher where
  the patch is oldest, up to the knee or the hip. The outline is the one that hurts
  ([Corrupted ground](gameplay.md#corrupted-ground)), apart from a few single cells that lie loose in
  the grass round it.
- The grass under a patch is cut to the height of the ground, by two maps of 64 × 64 texels that say
  where a patch has grown over it (`cutPlaces` in `grass.vert`), and the plants of the undergrowth are
  left out. Both are back once the patch has gone.
- The fog over a patch is 15 upright slats that turn to the camera (`FogOver`, `slats.vert`), blended
  without depth writes. Their ends break up into squares of 12.5 cm and they shift along the grid by a
  quarter of a meter at a time.
- When a corrupted monster dies, its cells go with the pieces that come off it and crumble in the order
  of their random numbers.

## Undergrowth

![Ferns, lupins and mushrooms between the trees of the Meadows](screens/undergrowth.webp)

What grows, lies and glows between the grass comes from the `plants` of a land's biome
([The world file](world.md#biomes)), and the client alone knows of it. It has no collision.

| Part | Where | What it does |
|---|---|---|
| What stands in the way | `Survey`, `client/scenery/survey.h` | Maps a land by squares of a meter as it loads, with what trunks, boulders, buildings, the town, gates, fires, falls, bridges, roads and lantern posts take up, and how far off the nearest tree, road and fresh water are |
| Where a kind grows | `Habitat` and `PlacePlants`, `client/scenery/undergrowth.h` | Rolls dice over the squares of a kind's `spacing` from the land's seed and the kind's name, which gives all machines the same plants |
| What it looks like | `GrowPlant`, `client/scenery/plants.h` | Grows two meshes of a kind from its shape in the world file, each with a plainer one for afar |
| Drawing | `Undergrowth`, `client/scenery/undergrowth.h` with `plants.vert` | Picks the plants in sight and draws those of a mesh together, as instances |

- Drifts come from noise. `Habitat` samples the noise once for the height that leaves the share of the
  land that the world file asks for, and fades the plants out over the edge of a drift.
- The plants stand in tiles of 8 m. A frame goes through the tiles in sight and fills one buffer with an
  instance of 44 bytes a plant, up to 16,384 of them. Three buffers take turns, since the graphics
  card may still read the last frame's.
- The plants of a kind share its meshes, and an instance has what differs between them, such as the
  place, the size, the turn and the color. Sharing them is the
  [Flyweight](https://gameprogrammingpatterns.com/flyweight.html) pattern of Game Programming Patterns,
  which the chapter explains with a forest drawn this way.
- Kinds that show from more than 36 m take their plainer mesh from 20 to 24 m away. Plants grow out of
  the ground over the last two fifths of the distance that they show from. Grass and plants measure these
  distances from the camera or from what it follows (`FocusOf` in `client/scenery/chunks.h`), whichever
  is closer, which keeps the ground round the player the same while the camera turns.
- The shader lights a plant per corner from the textures that the grass reads, which hold the clouds'
  shade, the light map, the cover of trees and the damp of the hollows. A plant that glows gives off its
  color times its `glow`, which the bloom spreads.
- Logs and stumps keep one mesh at all distances. A trunk has ten sides and seven rings with random radii,
  tapers to its broken end, and mixes moss into its bark by how far a side faces up.

![A fallen trunk in the Meadows, bent and mossy, with its end broken off](screens/fallen-trunk.webp)

- The 48 plants with a `light`, such as candles, that are nearest to the player within 48 m join the
  lights of the world. The light of the furthest fades as another gets as near.
- Bushes, logs and crystals darken the ground under them with the same marks as boulders.
- Flowers, ferns, reeds and bushes sway in the same gusts as the grass. They lean away from the feet that
  the grass's `Tread` keeps, by about a tenth of their height, and keep their size.
- The Grass setting covers plants too. Medium draws 80% of them from 80% of the distance, Low 50% from
  60%, and Off none.

`GroundPaint` (`client/scenery/ground_paint.h`) works out the ground's color at the corners of its cells
once as the land loads, for the ground's mesh and for the feet of the grass alike. Over the colors that
heights and slopes give, it lays the biome's `floor`, the `blush` of the drifts and the land's roads.

`RoadPath` (`client/scenery/roads.h`) turns a road's places into a step about each meter along a curve
through them, which the survey, the ground, the grass and the lanterns follow. Each
lantern joins the lights of the world at its flame.

## Where wood and stone meet the ground

A trunk set on a plain ends in a straight line, and on a slope one side of it hangs in the air. The
client works out where trees and rocks meet their ground as the land loads, into the mesh of the
ground's square, which adds no draw call and no work per frame on the CPU.

| Part | Where | What it does |
|---|---|---|
| The foot of a tree | `RootsOf`, `AddRoots` and `LayDown`, `client/scenery/roots.h` | Grows the roots from the tree's seed and lays them and the foot of the trunk along the terrain |
| The bare ground round it | `Bed`, `client/scenery/roots.h` | Lays a patch of earth and litter over the ground, which reaches out along the roots |
| What the ground is like there | `Soil`, `client/scenery/ground.h` | Gives the color and the normal that the ground's mesh has at a place |
| The blend | `Blend` and `BlendRock`, `client/scenery/roots.h`, with `round.glsl` and `world.frag` | Has the ground climb the bark and the stone unevenly |

- The buried corners of a root go by the lowest ground near them, which keeps its sides in the ground
  where two slopes meet. The backs of the roots follow the ground within 5 cm.
- A corner near the ground carries the ground's color there and its height over the ground, in place of
  the second color of the [rounded normals](#rounded-normals). `PackGrounded` packs the color in 16
  bits and the height in 8, as a number below 0, which tells the two apart.
- `world.frag` compares that height with noise. Where the height is less, the pixel takes the ground's
  color and is lit by the ground's normal, which puts moss, sand, ash or snow on the foot of a trunk by
  the land it stands in. The styles draw such a pixel as they draw the ground (`kClimbed`).
- The ground climbs at most 70 cm of a trunk of the usual girth and 1.7 m of a giant's, and mostly
  about a third of that. It keeps lower on roots, where the bark shows along the back, and on a rock
  it is a hem of at most 14% of the rock's size.
- Marks are drawn over the ground with their edges broken up by noise, in the land's earth mixed with a
  darker shade of the ground below them.

On an M4 Pro at 1600 by 900 this adds 1 to 5% to the median time of a frame in the woods, or 0.05 to
0.25 ms, and 4 to 11% to the triangles in sight. A land takes 85 to 235 ms longer to load.

### Bark

`bark.glsl` draws the bark of trunks, boughs, roots and logs in the fragment shader, from a place on the
limb that the mesh carries, without a texture. The place comes from `BarkGrain` (`client/scenery/bark.h`) in
the texture coordinates.

| Coordinate | What it holds |
|---|---|
| `x` | The kind of bark times 64, and the grooves counted around the limb from 1 on |
| `y` | Meters along the limb, from the ground for a trunk and from the trunk outward for a root |

- `GroovesOf` gives a limb a whole number of grooves about 16 cm apart, which it keeps from end to end. The
  grooves lie closer together toward the thin end and further apart on the flare of the foot, and they stay
  on the wood as the camera moves.
- `GROOVED` has long cuts that run along the limb, fork, break off and part around knots. `SCALED` has columns
  of ragged plates in uneven rows, and `BANDED` has dashes across a smooth trunk. A species names one of them
  as its `bark` ([Trees and decorations](world.md#trees-and-decorations)), or a fir is scaled and a
  broad-leaved tree grooved.
- `BarkAt` returns how far a cut covers the pixel, how far the lit edge beside a cut does, and a
  tone for each ridge or plate. The side away from the sun has more and wider cuts, and all of them widen
  toward the foot of the trunk.
- As a pixel grows with distance, the cuts blend into ones twice as far apart and twice as wide, up to 16
  times, before they'd be narrower than about two pixels. A cut under a pixel in width covers a share of it,
  and the last ones fade out where a pixel covers 10 to 25 cm of the trunk. This keeps a trunk from shimmering
  under a moving camera.
- `BarkGrowth` adds moss on the north side of the lowest meters and faint spots of lichen above it.

| Style | What it makes of the bark |
|---|---|
| Woodblock print | Fewer and bolder cuts in the key ink, and an edge of the shade that follows the ridges |
| Original | Darker cuts and ridges that differ in value, under the light of the game |
| Flat color, inked | Cuts in the color of the trunk's shade |
| Painted | Cuts and lit edges in the paint, which the style's light then colors |

Logs and stumps are plants, which `plants.vert` lights at their corners, and `StyledLog` lays the same cuts
over the color that it gives.

The bark has separate shaders, `bark.vert` and `bark.frag`, which are those of the world with `BARK` defined.
In the common shader it cost 0.5 ms a frame at 1920 by 1028 on an M4 Pro, half of it for passing two more
numbers from the corners of 1.1 million triangles, few of which are wood. `LoadChunks` puts the bark at the
front of the mesh of a chunk, `DrawBark` draws it for the chunks in view, and `DrawWhole` draws the rest.

## Floating islands

`SkyLand` (`client/scenery/sky_land.h`) draws the islands that hang over a land from the shape that
the server and the client share ([Floating islands](island.md#floating-islands)). An island is one
mesh in the world shader, with these parts.

![The White Crane passes a floating island, whose stream falls off its edge](screens/islands.webp)

| Part | Built by | How |
|---|---|---|
| Top | `AddSkyTop` | The cells of the ground, with the triangles that cross the edge cut along it, in the colors `Soil` gives the ground of a land |
| Rim | `SkyUnderside` | A lip of turf that hangs over the edge, a layer of earth and a first ledge of rock, in rings of uneven steps |
| Rock below | `SkyUnderside` | Eleven rings from the edge in to the lowest tip, with ribs from noise and ledges that dip to one side. Rings have different numbers of corners and are joined as a zipper, which keeps the faces uneven. The rock is half as bright below an uneven border, from about a third of the way down |
| Crags | `AddCrag` | A leaning, tapered rock with seven sides under each spur |
| Roots and loose rocks | `AddRoot`, `GrowRock` | Roots out of the earth about every 4.5 m along the edge, one in four of them thick and up to 40% as long as the island is deep, and a few boulders that hang beside the island |
| Trees and rocks | `AddWildTree`, `GrowRock` | The species that grow wild on the land. Their bark is at the front of the mesh and drawn with the shader for bark, as in a chunk ([Bark](#bark)) |

`Terrain::hovering()` marks the ground of the islands, which `Grass` and `Undergrowth` take in place
of a land for a second set of tiles. They keep off the edge and the streams, and follow the grass
setting. An island with a `bob` moves its mesh by a matrix and its grass and plants by an offset per
tile (`lifts` in `grass.vert`). Its streams, the figures and drops on it and the camera move along
(`Renderer::LiftAt`).

- The islands are drawn in fog that starts and ends 3.2 times as far away as the land's, which keeps
  their outlines clear from the ground.
- `Falls` draws a stream with its fall as one sheet of water, from the pool at the spring to the end
  of the fall 74% of the way down to the ground. The water falls with drag up to 15 m/s and leaves
  the edge at 2 m/s. A share that grows down the fall (`thinned` in `fall.frag`) cuts it into strands
  and those into drops, until it is gone. The stream and the first 4% of the fall are opaque. They are
  drawn apart and write depth, which keeps the ink outlines of what lies behind them off the water, and
  the fall clears from there to a fifth of the way down.
- `Sky::CastShade` draws the islands into the green channel of the clouds' picture, as ellipses with
  an uneven outline and a soft edge. The ground, the grass and the plants under the islands multiply
  it with the clouds' shade, which costs the frame one more channel of a read it already does. A test
  walks the sun over the Meadows and checks that the shade stays off the squares of the town.
- An island throws a sharp shadow from the shadow map once the camera looks at a place over its
  lowest point, for its trees on its own top. On the ground it stays out of the map.

### The view from above

The fog hides a land from 90 to 170 m on, since the ground has too much detail to draw it whole.
`AloftAt` (`client/scenery/far_land.h`) turns the height of the camera over the ground into a share
from 0 at 14 m to 1 at 55 m, and the frame changes with it. A hill counts as ground up to 10 m, which
keeps the fog steady for a camera that flies over the land.

| What | From above |
|---|---|
| Fog | Starts up to 2.7 times and ends up to 5 times as far away, and the haze thins to a quarter (`AirAloft`) |
| Land further than 125 m | `FarLand`, one mesh for a square of 64 m, with the ground, the leaves on plain trunks and the boulders. Faces share their corners, those that look down are left out, and the ground is darker under the trees, which the shadow map is too short for |
| Chunks with buildings, a wall or a landmark | Drawn as they are, at all distances |
| Sea | A ring of flat water around the grid of waves, out to 8,960 m, which is about a degree under the horizon from the highest flight. Haze by the distance takes the sea into the sky there (`above` in `sea.frag`), and the far clip plane moves from 4 to 13 km. `sea.frag` paints the shoals paler and the deep darker, in uneven bands by the depth, and lays long strokes of light along the waves that come and go, with more of them on the way to the sun |
| Low clouds | `LowClouds`, nine rows of domes with flat feet between 26 and 40 m up. They drift 14 m back and forth more than 150 m from the middle of the land, which keeps the view of the town clear, and shrink around the camera as it passes their height |
| Outlines | Reach up to 3 times as far |
| Reflections | Off above a share of 0.5, since the waves hide them from there |
| Near plane | Moves from 5 to 25 cm, which gives the depth buffer five times finer steps far away |

A land without floating islands keeps the frame it had, as `FarLand`, `LowClouds` and the ring of
water are built for one that has them. Figures, grass and plants end where their settings end them,
which is far above the land for a camera on an island.

## Flocks

`Flocks` (`client/scenery/flocks.h`) moves the biome's `flyers` on the client, without the servers, and
two players side by side see different birds. Those with a `startle` sit on open ground, more often near a road, and hop now and
then. A player that comes that near sends the flock up within half a second, and it circles until 9
seconds have passed without a player there. The others stay on the wing over their home, where
butterflies wander from flower to flower. A flyer steers with a limited turn of speed toward its place
on the circle, beats its wings harder uphill and glides in between. Flyers of the day shrink away as it
gets dark.

A flock moves within 90 m of the camera, and a flyer draws within 150 times its span, between 26 and
120 m. They share one mesh of 9,000 corners at most, which the client rewrites once a frame.

## Landmarks

`BuildLandmark` (`client/scenery/landmarks.h`) builds the `landmarks` of a land into its chunks, where the
sun, the shadow map and the water's reflection treat them as the rest of the land. A lighthouse's
windows and lamp light up at night as the town's windows do, and `DrawBeams` draws its two shafts of
light, which add to what's behind them and turn once in 18 seconds. The basalt columns are the
`BasaltColumns` of `client/scenery/basalt.h`, which the crossings stand on too.

## The sky

The sky is a ball around the camera, drawn first (`client/scenery/sky.h`), from the land's `sky` colour at
the horizon, which the fog fades into, to its `zenith`. The sun is a disc brighter than white with a
glow, spread by the bloom. The `day` sky of a land's biome in the [world file](world.md#biomes) sets
them (`AtmosphereOf`, `client/scenery/atmosphere.h`), with a white sun over the Meadows, a big red one
low in the Ashlands' smoke and a pale moon over the Crypt.

- The sun and the moon are flat discs as wide as the sky's `disc_across` overhead, with a soft glow
  round them, which `sky.frag` swells as they near the horizon, to twice their size (the biome's
  `discs.swell`), while their colour turns to the one the biome gives them low down (`sun_low`,
  `moon_low`), orange and red by default. Their height above the horizon sets both, from the light
  `Paint` (`client/scenery/daylight.h`) places by the time of day.
- At sunrise and sunset the sky round the sun takes its low colour in a wide glow along the horizon,
  as strong as the biome's `sky_glow`, and a band of rose stands over the horizon on the other side.
  Clouds and the ceiling of bad weather are lit from below then (`under`), while lava lights the
  Ashlands' smoke from below at all hours, from the biome's `glow.under`.
- The stars turn over the night, with the moon, round a pole 30° over the horizon. `sky.frag` turns the way the camera looks
  before it cuts the sky into the stars' cells, and draws the milky way as a band of smooth noise with
  darker lanes through it, on the same turning sky.
- A biome with an `aurora`, as the Crypt has, gets curtains of light in the sky while the stars are out.
  The shader steps through 9 heights of a sheet folded by noise, which it does for the pixels of the
  sky alone, and colors them from the biome's `low` to its `high`.
- A rainbow stands opposite the sun after rain, once the rain has stopped and while the ground is wet,
  with a fainter one outside it whose colors run the other way. `Rainbow` in
  `client/scenery/daylight.h` fades it in with the sun between about 2° and 40° up, since the bow is
  under the horizon with the sun higher than 42°.
- The sun has a core brighter than its edge, a soft ring just past it and, where the biome gives it
  `rays`, rays that turn slowly round it, all of which the bloom spreads. The Ashlands' sun has no
  rays and swells to 2.4 times its size as it sinks into a deep red.
- The moon is drawn as a ball lit from the side its phase says, with darker patches on its face from
  smooth noise, as dark as the biome's `patches`, and the side away from the light faint against the
  sky. The phase goes round in eight nights of the 40-minute day by the wall clock (`MoonPhase`),
  turning at noon, which keeps one moon through a night, and stops short of a new moon. The Crypt's
  disc is the moon at all hours (`discs.moon`).
- The light shafts start from where the sun or the moon is on screen ([Post-processing](#post-processing)).

- Clouds are rows of a few low-poly balls, biggest in the middle, generated from the land seed, at 80
  to 130 m or 22 m over the highest floating island. The
  wind moves them at 2.5 m/s through a 900 m square around the camera, and a cloud leaving it fades
  into the horizon and wraps to the other side. `cloudiness` sets how many of a land's 40 are out,
  changed by the time of day and weather (see [The weather](#the-weather)).
- In bad weather a ceiling of cloud closes over the sky (`overcast`), all of it in rain, a storm or
  ash, and with gaps in cloudy weather. The sky shader draws it as a grid of triangles with heights
  from smooth noise, lit face by face, dark where the cloud hangs low. The clouds on their own go
  into it as it closes.
- Faces are lit from their slope, computed in the shader from screen-space derivatives of the
  position, which keeps the clouds faceted. A face under a pixel is lit as facing up, since
  normalising a zero vector gives NaN, which the bloom would spread over the picture.
- Cloud shadows drift over the land. Once per frame `Sky::CastShade` draws the shade of the 64 balls
  nearest the camera target into a picture of 128 pixels square over 400 m of land (`Plan`,
  `client/render/plan.h`), by where the way to the sun would meet the sea's level. The world shader
  follows the way to the sun down to that level and reads the picture once, where it used to go
  through all 64 balls for each pixel, which took over a third of a frame. A clear day skips both.
- The sea and the clouds run on the renderer's clock, advanced by `Animate`, which a film can slow
  (see [Cinema](cinema.md)).

## Day and night

The server sends the time of day with the world (`World.sky`, see
[decision 0037](decisions/0037-the-server-owns-the-sky.md)), where 0 is midnight, 0.25 sunrise, 0.5
noon and 0.75 sunset, and a day lasts 40 minutes. `AtmosphereUnder` (`client/scenery/daylight.h`) works out
the atmosphere from it each frame.

- A land's own look is its day. A biome with a `dawn`, `dusk` and `night`, as the Meadows, the
  Ashlands and Campus Martius have, blends night to dawn to day between 0.18 and 0.33 and day to
  dusk to night between 0.67 and 0.82, across all colours, the fog, the sun disc and the clouds.
- The sun rises in the east, passes a little south of overhead and sets in the west (`SunAt`). While
  it's down the moon lights the land from the opposite side, with a pale disc. Both lights fade out
  at the horizon, which hides the switch.
- A sun or a moon under 27° lights the land from 27° up on the same way across the ground
  (`light_from` in the `Atmosphere`), as its shadows are cast ([Post-processing](#post-processing)).
  Flat ground would otherwise get next to no light at dawn and dusk, with long shadows that hardly
  show in it. The disc, the glow round it, the rim of light and the glitter on water stay with the real
  sun.
- The night is blue and bright enough to tell a figure's colors by. In the Meadows the moon's light is a
  third stronger than the shade's, which keeps the woods from going black under it, and the fires and windows
  bring back the warm colors round them.
- At night stars come out on the sky ball, a few per cell of the sky seen from below, bright enough
  to bloom, twinkling at their own phases. Weather that covers the sky hides them.
- The Crypt keeps its night and moon, with stars out when the mist allows.
- The windows, lanterns and arrow slits of a town's buildings light up warm from dusk to dawn
  ([Buildings](#buildings)).
- Day and night, in the Graphics settings, turns it off, fixing the land at its day.

## The weather

The server also sends the weather's kind, its strength (0 to 1 as it comes and goes) and the wind.
The server ramps its own spells up and down in strength over 90 s, while a game master's
`/weather` sets one at once, and the client eases both across over 8 s with `SkyBlend`
(`client/scenery/weather.h`). It keeps the weather it shows apart from the one it was sent, and the
going weather's clouds, fog and light fade into the coming one's over the whole ease, while what
falls from the old one thins out over the first half before the new one starts in the second, which
keeps rain from turning into snow in a single frame. Rain into a storm, and weather into or out of a
clear sky, fade straight across, and the wind eases towards the one sent. The atmosphere turns greyer, darker and nearer under rain, darker in a storm, pale and close in mist,
brown under ash and red under fire, with the clouds out and the sun dimmed. `Weather`
(`client/scenery/weather.h`) draws what falls and glows, after the sea.

- Drops, flakes and embers are computed from the clock alone, falling from the top of a box around
  the camera to the ground, with their landing place per round from a hash of their number and the
  round. Frames keep no state, and the box follows the camera by wrapping.
- Rain falls at 10 m/s as wind-slanted streaks, leaving rings where drops land, wider on water.
  Above 19 m, where the ground is white, it falls as slow, swaying snow.
- The art styles with flat color draw a drop longer and more solid, and the woodblock print cuts it as
  a thin line of 1.5 m, two in the key ink for one in the color of the paper, which shows on dark
  ground and on light, with seven drops drawn for ten of the other styles (`RainStrokes`, `client/scenery/weather.h`).
- Rain soaks the ground over about a minute and the sun dries it over about three. The world shader
  darkens wet upward faces and adds a specular highlight.
- Puddles gather on wet, flat ground, in hollows and in patches of noise that the
  [ground map](#post-processing) holds, larger the wetter it is, and stay for a while after the rain.
  They mirror the color of the sky the reflected way, the light of the fires and windows near them and
  the sun, while rings spread on them where drops land.
- A storm throws lightning, more often the stronger it is, mostly ahead of the camera, as a jagged
  blooming line with a fork, flickering. For as long as it lasts the land is lit from the bolt
  (`Renderer::Strike`), which throws the shadows of trees and figures away from it, and the clouds
  light up from within round it.
- In the styles with flat color a flash brightens the land evenly and the shadows stay where the sun
  puts them, since a light that moves for a tenth of a second would redraw each shade twice.
- The Ashlands get ash (grey tumbling flakes) and fire (trailing embers that burst into sparks and
  spread a ring of light on lava).
- Glows are round additive lights fading to zero at the edge. Wisps drift in the Crypt, and sparks rise
  off the Ashlands' lava, more at night. They sit in ground cells around the camera, placed by a hash
  of the cell, which keeps them fixed as the camera moves.
- Motes drift in the air round the camera in all weathers, from the biome's `motes` in the
  [world file](world.md#biomes), as pollen in the Meadows, sparks rising off the Ashlands, dust in the
  Crypt and golden dust over Campus Martius. They fill a box 26 m wide a little ahead of the camera,
  up to 6 m over the ground, placed by a hash of their number and moved by the wind and the clock, and
  they fade in at the box's sides and where they come round at its top and bottom. Each is a round
  additive glow, as bright as its own `glow` and the light it catches (`shine`), which twinkles as it
  turns, and rain and storms wash out up to 85% of them.
- At night the motes of a biome with `night_colors` give way to fireflies one after the other as it gets
  dark. They fly lower, are dark for about a quarter of the time as they blink, and light the ground within 2.6 m of them.
- Weather, in the Graphics settings, turns it and its sounds off, while the flakes of a body
  crumbling away and the motes still show ([Crumbling away](#crumbling-away)).

## The weather's sounds

`Ambience` (`client/sound/ambience.h`) is the weather and time of day as sound, synthesised at startup
and played on a raylib audio stream filled 1/20 s at a time.
Loops are eight seconds, made slightly longer and crossfaded end into start.

| Loop | Made of |
|---|---|
| Rain | hundreds of drops a second, short ticks that differ in pitch, over a soft low bed |
| Downpour | thousands of drops a second |
| Drops on water | ticks rising in pitch, as each traps a bubble |
| Wind | noise through a band that wanders and swells |
| Fire falling | crackles in bursts, with a hiss now and then |
| Lava | slow low bubbles |
| Crickets | three quick pulses each, on their own pitch |

- `HearingOf` sets loop levels from the land, the sky and nearby water, giving rain on water by the
  sea, crickets and owls at night, birds in the morning (none in a downpour), and drips in the Crypt.
  Loops glide to their level over 1.5 s.
- Bird calls, an owl's hoo, hoo-hoo, and echoing drips are made one at a time, now and then. Thunder
  follows its flash by the distance at 343 m/s, a crack when near, then a long low swelling roll.
- Where `client/assets/sounds/` has a sound effect (see its README), the client plays it in place of
  the one it makes. These are a minute of rain, with other parts of it for a downpour and for rain
  on the sea, a minute of fire, and a wind gust that plays more often the windier it is. They are
  crossfaded like the loops and as loud as what they replace. Pixabay's licence allows use but not
  redistribution, which keeps them out of git like the music, and a browser synthesises its own.
- The level follows the Effects setting, and the ambience is silent outside the world.

### Loops at a place

`Loops` (`client/sound/loops.h`) plays loops that come from a place, such as a fountain and the violinist, into the stream of the
ambience.

- A loop is at full volume up to 5 m from the player, at half at 12 m and silent from 30 m on (`Carries`), and pans by the angle
  to the camera's right.
- `Renderer::playing` gives the position in a loop with each frame. A loop that is more than 0.15 s away from it, as after a
  stall, fades out for a moment and goes on from there, which keeps the violin in step with the bow.
- `Loops::Use` sets the samples of a name. `fountain` is synthesized at startup (`FountainSound`) from two bands of noise for the
  sheets of water and about 230 bubbles a second that ring with a rising pitch.
- `Loops::Make` synthesizes a loop on a separate thread, as `violin` needs. The loop is silent until the first frame that finds it
  ready, where `Hear` takes the samples over. As the client quits, the synthesis stops early and the thread is joined.
- A loop has 16 bits a sample in memory, as the takes of the [sound effects](#sound-effects) do.
- A loop peaks at 0.8 and plays at half of that, which puts the violin at a median of -17 LUFS within 5 m, 1 dB above the
  fountain.

### The violin

`ViolinSound` (`client/sound/violin.h`) synthesizes the waltz that the violinist in the town square plays, by physical modeling.
`client/sound/tune.cc` has its notes, whose times the violinist's moves in `data/automatons.txtpb` follow.

```text
notes --> hands --> 4 strings --> force on the bridge --> body --+--> echo --> loop
                       ^                |                        |
                       +---- bridge <---+              ratchet --+
```

| Part | Model |
|---|---|
| Hands | The pitch of the strings and the force, speed and place of the bow at 2,756 frames a second (`client/sound/bowing.h`), with vibrato, slides and strokes whose speed goes through 0 where the bow turns |
| String | A digital waveguide at 176,400 samples a second, which carries transverse and torsional waves between the bow and both ends, with stick-slip friction under the bow |
| Bridge | Five resonances driven by all strings, through which the open strings ring along |
| Body | 127 resonances from 277 Hz to 13 kHz, the lowest four near those measured on violins |
| Echo | A square of 15 by 19 m, with 24 reflections off its walls and one off the ground from image sources, and a tail from a feedback delay network that falls by 60 dB in 1.15 s |
| Ratchet | The clicks of the clockwork, four a beat, as seven resonances each |

- The echo is part of the loop and is folded to mono, since the loop comes from a place. The first reflections keep their level to
  half a decibel. The tail is 4 dB lower next to the violin than in stereo, where its two sides are uncorrelated.
- The loop has the length of the tune, 3,911,349 samples or 88.69 s. The synthesis starts 1.5 s ahead of it, which puts the echo
  of the last note under the first, and the first 30 ms are crossfaded with what follows the end.
- The seeds of the random numbers are fixed, which gives the same samples at each start.
- On one core of an M4 Pro the loop takes 1.1 s. It needs 31 MB until it is done and 7.8 MB from then on.
- The violinist is silent in a browser and in the iOS app, which runs the web build, since that build has one thread and the
  synthesis would hold up its frames. The Android build has the thread.

## Art styles

"Art style" in the graphics part of the menu's Settings tab picks how the world is drawn, and the
world changes with it while the menu is open, since the renderer takes the setting once per frame.
Woodblock print is the default. Original is the game as the rest of this page describes it, while the
others keep its shapes and change what the light does on them. The setting is `GraphicsSettings::style`,
the settings file keeps it by the style's key, and a key the client doesn't know loads as Original.

`world.frag` hands a style its inputs under `style != kOwn`, where the moon's dimming beside a lamp
and the shut-in share of a place are worked out a second time from the vertex and the ground map.
A term that the style shared with the game's own light made the shader compiler round that light
another way, which moved a value by 1 of 255 in a few pixels of Original. With the two apart,
Original matches a build without the styles in all values of five of the six views that were
compared. The sixth is a fight, where the cloth of one cloak differs between two runs of one build.

| Key | In the settings | What it draws |
|---|---|---|
| `original` | Original | The world as it was, pixel for pixel |
| `flat` | Flat color | A surface in two tones with a crisp edge between them, as a film drawn by hand has it |
| `inked` | Flat color with lines | The same, with fine lines along figures, buildings and trees |
| `painted` | Painted | A land with wear on its surfaces, stones lit at their edges and crowns in dabs of leaves, under a warm sun with wine in the shade, while figures stay in flat color with a clean line |
| `print` | Woodblock print | Flat color with lines, pulled to the few inks of the land, with the edge of a shade cut into strokes, a sky wiped down from the top of the picture and mist left as bare paper |

### What a style is

A style is a row of `Styles()` in `client/render/style.cc`, with numbers for its light, its shade,
its lines and its grade, and a `Surface` that names the functions of `client/shaders/style.glsl` that
draw the world for it.

- `Renderer::set_style` takes the setting, and `ShadeStyle` hands the row to the shaders of the
  ground, the figures, the grass, the undergrowth, the sea, the sky and the clouds as uniforms whose
  names start with `style`.
- These shaders pull in `style.glsl` and call its functions near their end, which give back what
  they were handed for Original. The table below has which shader calls what.
- A look's surfaces are in one file, which is `flat.glsl` for flat color, and the two flat
  styles share it.
- What a look does to the whole frame is in `finish.glsl`, which `combine.frag` calls as `Finished`
  after the bloom and the land's grade. `PostProcess` keeps the frame's depth as a texture while the
  style has a finish (`Style::finishes`), and as a render buffer for Original.
- The view for nerds ([The world as its wires](#the-world-as-its-wires)) works under each style. The
  wires alone look the same in all of them, since `Finished` leaves a pixel as it is where the wires
  stand alone, and follows the wave between the two.
- The character preview of the bag is lit by the style too, without the finish.
- The skills' strokes and pieces ([Moves and fx](#moves-and-fx)) keep their own shaders under each
  style.

| Shader | Calls | For |
|---|---|---|
| `world.frag` | `StyleFacing`, `Styled`, `StyledFog`, `StyledMark` | The normal to light by, the surface's color, the fog in layers, and the alpha that marks leaves for the lines |
| `grass.frag`, which `plants.vert` shares | `StyledGrass`, `StyledLog`, `StyledGrassMark` | A blade's or a plant's color, the bark of a log over it, and the alpha that keeps the lines off them |
| `sea.frag` | `StyledWater`, `StyledWaterMark` | The water's color, and the alpha that keeps folds off its waves |
| `spill.frag` | `PrintDice` and the inks | The strokes and rings of a fountain's water in the print style |
| `sky.frag` | `StyledSky` | The sky's steps and its banks of cumulus |
| `clouds.frag` | `StyledCloud` | A cloud over the land |
| `combine.frag` | `Finished` | The lines and the grade |

`world.frag` hands `Styled` three things it keeps on the way to its own lighting. `lamps` is the
light of the fires, the lamps and the glow of the surface, `aglow` is what a window, a bulb, a star
or an ember shines with, and the wet of the rain darkens the color.

A later look is a row in `Styles()`, a value of `Style::Surface` with its constant in `style.glsl`,
a file beside `flat.glsl`, a branch in the functions of `style.glsl` it draws differently,
and its name in the translations ([Translations](translations.md)).

### Light and shade

`LightOf` works out a style's light and its shade from the hour's atmosphere, which gives a land and
an hour their own pair of colors.

| Part | What it is |
|---|---|
| Light | `sun` of the sun's light, 80% for flat color, with what the sky gives a face turned up |
| Shade | `shade_depth` of the light, 70%, turned `shade_turn`, 42%, of the way to a violet (0.42, 0.36, 0.92) that takes `shade_sky`, 30%, of the color of the sky overhead |
| Under a ceiling of cloud | The shade closes on the light as the sun's share of the light falls from 45% to 10%, down to 30% of its depth and its turn, which leaves a storm in greys |
| Under a moon | The light gives up `calm`, 50%, of its color and 15% of its brightness as it dims from 0.75 to 0.3, since a wall in full moonlight would glow blue |

### Rounded normals

The world is lit face by face, which a tone with a crisp edge would follow, one facet at a time. A
corner therefore carries a second normal and a second color in the mesh's second texture coordinates,
which Original leaves unread.

- `RoundNormals` (`client/render/triangles.h`) gives a corner the mean of the faces that meet at its
  place less than 66° apart, weighted by the corner's angle in each. A trunk of six sides and a rock
  come out round, while a wall keeps its corners. It gives the corner the mean color of those faces
  whose paint is close to its own as well, which hides the tint that the ground has triangle by
  triangle and keeps a striped awning striped.
- `PackRounded` packs the two as whole numbers under 2^24, which a float holds exactly. The normal
  takes 12 bits each way of an octahedron's unfolding, the color 8 bits a channel, and a negative
  number marks hair. `round.glsl` unpacks them in `world.vert` and `instanced.vert` as `rounded`
  and `massed`, and a mesh without them gets its own normal and color.
- A figure's parts take the normals of the shapes they were cut from, a limb's capsule, a ball or the
  skin's own slope (`Builder` in `client/figures/figures.cc`). Hair leans 55% of the way to the
  normals of a ball about the head and takes the mean of its shades, which draws it as one mass.
  `Characters::Joined` tints the packed colors as it tints an outfit's parts.
- A tree's leaves are one crown. `AddFaces` (`client/scenery/trees.cc`) gives them the normals of a
  ball about a point a third of the way up the crown, in the mean of their colors
  (`Triangles::Ball`).
- A mesh with indices, such as a cloak or a waterfall, keeps the normals it has.

### Flat color

`flat.glsl` draws a surface as its own color in the light or in the shade.

| Part | How it's drawn |
|---|---|
| Land and buildings | Lit by the sun's own direction, with the shadow map's shadows as crisp shapes. Ground that faces up is in three tones, in patches about 13 m across, and wet ground is 38% darker |
| Figures | Lit from the side, by a light that leans to the camera, which leaves about two thirds of a figure in the light and runs the shade down the side of a face. One read of the shadow map, 0.7 m toward the sun, says whether the figure stands in the sun, which keeps the shadows of its hair and limbs off it. A thin edge of light is on the sun's side and wider against the sun, and hair has a ragged band of light |
| Trees | A crown is in two tones of a fresher green, lit from the sky, with an edge clumped by noise. The shadow map's shadows fall from trees and stay off them |
| Grass | A blade is the color of its turf, which is the blades' own without what sets one blade from the next, and takes the tone of the ground's patch, which makes a meadow one mass. The tips of one blade in three are lighter, one in fourteen is drawn lighter along its length, and flowers keep their colors |
| Undergrowth | A plant is one mass in its own color, in the light or the shade by the corner, and what glows on it keeps the color it has |
| Water | 40% of the way to four flat steps of its light, with white dashes across the camera's view that hold for 0.4 s each, more of them where the sun comes off the water |
| Sky | The gradient in three steps, with two banks of cumulus along the horizon, white where the sun is on them and in one lavender tone elsewhere. A cloud is a mound of twelve stacks of discs with a flat foot, and its lit side is what its own shape leaves bare when moved from the sun |
| Clouds over the land | A ball in two tones |
| Fires and lamps | Their light goes on a surface as a pool of two flat steps, the outer one faint, at 0.06 and 0.4 of a white surface's light, and about twice as strong by night |
| Windows, bulbs, stars and embers | What they shine with stays as it is |
| Distance | Past 90 m a surface goes to one tone, and the fog comes on in six steps, which sets far hills and trees apart as flat layers |

### Lines

`inked` adds lines in `finish.glsl`, from the frame's depth and its alpha.

- The depth that OpenGL keeps is even across a flat face however it leans, so twice a pixel's depth
  less its neighbors' is zero on a face, and large where two faces fold or one thing ends before
  another. The shader turns it into how far the slope turns there, and draws a line past a turn of
  1.15, on the nearer side of a break.
- A fold that turns in, such as a wall's foot, takes a fainter line, and the far side of a break
  takes none.
- A line is a dark of the color under it with more color to it, 1.1 pixels wide on a frame 1,080
  high and up to 1.7 times that up close. It swells and thins along its way by a noise in the
  world, thins to 40% by 45 m and is gone by 90 m, which leaves far trees and clouds bare.
- The frame's alpha says what a pixel is. Grass and undergrowth write 0.25 and take no lines, for
  which they're drawn without blending. A crown of leaves writes 0.96, and the water at most 0.9
  blended over its bed, and both take lines where one thing ends before another and none at their
  folds.
- What's see-through, such as the weather, the fires, the skills' strokes and the shadows under
  feet, is drawn with the alpha's writes off (`rlColorMask`), which keeps the marks under it.
- The lines come after the frame is whole. A line of something behind a skill's dust or smoke
  therefore shows through it.

### A woodblock print

The print is flat color with lines and four more parts, in `print.glsl`. A land that has
`inks` in its biome (`docs/world.md`) hands them to the atmosphere, which carries them through the
day as it does the sky, and `PrintInks` pulls a surface's color to the ink whose hue by day is
nearest, as that ink is at this hour. A color with little hue, such as stone, plaster and
snow, is printed from the shadow's block, thinned to bare paper for white, and a color much darker
than its ink has a little of the key ink over it. Figures take less of the pull (`figure_inks`)
than the land (`inks`), which keeps players, monsters and items readable. What glows, such as a lit
window or a bulb, stays as the game lights it.

![The high street of Kindlewick at night, with crooked houses, shop signs and lanterns grown from a few numbers in a file](screens/high-street.webp)

`PrintCut` cuts the edge of a shade into tapered strokes. On a figure the strokes are placed by the
height of the corner before the bones move it, on a crown by the place in the world, on a trunk by
its [bark](#bark), and on the land they sit on the edge of a cast shadow, which keeps them still on the surface from
frame to frame. `PrintSky` wipes the sky from its deep ink at the top of the picture down to pale
at the horizon, with the grain of the block in it, a band of the accent while the sun is low and a
wide moon by night. `StyledAir` turns the fog's color to the paper's, and the far land lies in four
steps with mist at the foot of what's far. `PrintWater` lays the water in bands of the sky's ink
with ripples cut across it, which are fixed to the water. The line is the key ink's and changes
its width along its way, and the frame takes a trace of paper, which is fixed to the screen as the
paper is.

A land without inks is drawn as the lined style with the cuts, the paper and the sky's clouds. The
Meadows have inks by day, at dusk and by night, and the other lands wait for theirs.

### A painted land

The painted style splits the picture in two. The land is painted, in `paint.glsl`, and figures keep
flat color's own shading with one hard shadow and a clean line round them. The paint is worked out
from the place in the world, which leaves it still when the camera moves.

| Part | How it's made |
|---|---|
| Wear | Two noises over the place in the world change how light a surface is and turn it warm or cool, with the finer one drawn out down a wall and fine enough on the ground to show inside a paving stone |
| Stones | A wall is in the light or out of it as a whole, by the normal of its face, and the rounded normal of a corner lightens the edge of a stone that leans to the sun and darkens the other |
| Foot of a wall | The share of the sky that a place is shut in from, which the village bakes at its corners and the ground's map has under trees and at the foot of what stands up, deepens and warms the color |
| Crowns | `PaintCrown` lays dabs of leaves across a face of a crown, each in one of three tones by where the light is, with gaps of deep shade among them, more of them where a face turns from the camera |
| Light | The sun is multiplied by `sun_tint`, of which a figure takes half, and the shade turns to wine (`shade`, `shade_turn`). What lies in shade is drawn a little over halfway to gray before the shade's color goes on, which lays a shadow in one color across stones of many |
| Ground | The ground turns from the light by its smooth normal and over a wider step than a wall, which leaves a rolling bank without facets |
| Cast shadows | The shadow map's own softness is kept at the edge |
| Sky | A deeper blue overhead, with the banks of cloud soft at the edge |
| Lines | A figure leaves 0.98 in the frame's alpha and takes a whole line. The land's line is brown (`line_color`), fine and broken, and is gone by twice `line_reach` |

The castle's shader hands a style the stones as `masonry.glsl` lays and lights them. A crown's
outline is still the outline of its polygons and it has gaps of shade where a painter would leave
holes, since `world.frag` is drawn without `discard` and a fragment shader can't draw past the edge
of a face.

### What a style costs

Measured on the M4 Pro at 2560x1440 in a street of the village at night with 100 characters in it,
as GPU time per frame over 16 rounds. The low settings ran on a quiet machine and are medians. The
full settings ran while other programs were drawing, which put the median of all five styles
between 10.0 and 11.0 ms, and the table has the least of the rounds for them.

| Style | Low settings | Over Original | Full settings | Over Original |
|---|---|---|---|---|
| Original | 3.5 ms | | 5.7 ms | |
| Flat color | 4.0 ms | 0.5 ms | 5.9 ms | 0.2 ms |
| Flat color with lines | 4.3 ms | 0.8 ms | 6.5 ms | 0.8 ms |
| Painted | 4.7 ms | 1.2 ms | 7.4 ms | 1.7 ms |
| Woodblock print | 6.2 ms | 2.7 ms | 8.8 ms | 3.1 ms |

Over five more runs of Original against Painted on full settings, Painted took between 1.2 and
1.7 ms more by the least of the rounds and between 0.5 and 0.9 ms more by the median. The largest
single part of the print is its match of a color against eight inks, which depends on a corner's
color alone and can move to the vertex shaders.

### Checks

Tests check that the settings keep a style by its key and take Original for a key they don't know
(`client/ui/settings_test.cc`), what the light and the shade are at noon, under a ceiling of cloud
and under a moon, that Original is the same frame once the other styles have been and gone, that
each style draws a different frame, that flat color lays more of the frame in runs of one color and
keeps its shade lighter than Original's, that the lines darken edges, and that the wires alone look
the same under each style (`client/render/style_test.cc`). `client/render/triangles_test.cc` checks
what a corner packs and which faces round together.

## Post-processing

The client draws the world into a render texture and puts it on screen under the GUI, as raylib's
[post-processing example](https://github.com/raysan5/raylib/blob/master/examples/shaders/shaders_postprocessing.c)
does, which lets shaders work on the whole picture (`client/render/postprocess.h`).

- OpenGL keeps texture rows bottom up, and the frame is drawn with a negative height to flip it.
- The sea and the fx leave the frame see-through, and the final shader writes it opaque, since
  blending would let an older picture show through.
- The frame is the screen's size in pixels (`GetRenderWidth`, `GetRenderHeight`), fitted to its
  points, since a frame in points looks coarse on a high-DPI screen. A render texture has one sample
  per pixel, and the window doesn't request multisampling, which would smooth the GUI alone.
- Bloom spreads light around what's brighter than the screen shows. The frame holds a half float per
  channel, where raylib's render textures stop at white with eight bits. The bloom keeps what's past
  white at half size, halves it four more times down to 1/32 of the screen, and adds the levels back
  up from the smallest, spreading each over nine pixels as it doubles. A quarter of it goes over the
  frame by default, with each biome's `glow` in the [world file](world.md#biomes) setting its share,
  how far short of white a colour still blooms (`soft_bloom`) and how wide it spreads
  (`bloom_reach`), for a softer, wider glow. raylib's example blurs the whole picture over the
  original, which washes it out.
- Light shafts streak from the sun past the trees, through mist and over the edges of hills, as a
  radial blur in `shafts.frag`. Each pixel of a frame a quarter as wide and high takes 64 steps of the
  frame towards where the sun is on screen, keeping what's bright and near the sun and fading with
  each step, and the combine shader adds it in the colour of the sunlight. They fade out as the sun
  leaves the screen, over half a screen past its edge, and as it sets, which leaves the moon without
  them.
- The world shader lights a pixel with a fill from the sky above and the ground below, blended by its
  normal, where it used to have one flat ambient colour. The sky's share is cool and turns blue at
  night, and the ground's is warm with the sunlight it bounces up, which colors the shadows.
  `Paint` in `client/scenery/daylight.h` warms the sunlight as the sun gets low, and the
  sun's light wraps a little past the side turned to it, which softens where light turns to shade.
- Figures, monsters and trees have a rim of light along their edges, in the colour of the sun and the
  sky, strongest with the sun behind them, at the strength of the biome's `glow.rim`. A low sun and the
  moon give two and a half times as much of it as a high sun, which keeps a dark cloak apart from the
  woods at night. Figures and monsters also have a soft shine where the sun comes off them to the eye.
  Leaves and a fir's needles are marked by an alpha of 252 and bark by 253, which the shader reads.
- A haze lies in hollows, thinning out to a third at the biome's `haze_height` over the sea and
  gathering with distance, and the fog and the haze take the sunlight's colour where the eye looks
  towards the sun, which gives distance layers of depth. The haze is up to two and a half times as thick
  in the bottom of a hollow, and it glows near fires and windows.
- Campfires, lit windows, a town's lanterns, a gate's magic, fireflies, the glows of skills and a sea of
  lava light the ground, the grass, the water and the figures near them. `GlowMap`
  (`client/render/glow.h`) draws the lights within 64 m of a point 24 m ahead of what the camera looks at
  into two half-float pictures of 256 pixels square seen from above, one square per light, adding them
  up. One picture holds the color that reaches each place, and the other where that light comes from
  on average, weighted by its brightness. The shaders read both once, which costs them the same for one
  light as for hundreds, and work out how far a face is turned to the light and how high it is over it.
  A light fades out over its reach and wraps a little round the side turned away, the campfires flicker
  out of step with each other, and a glowing sea lights what's low beside it in the colour of its
  shallows.
- A light shows its own color on land that has little of it. The shader mixes the color of the ground and of
  what stands on it 60% of the way to its brightness before a lamp lights it, since a green meadow would
  reflect hardly any of a fire's red, and a figure's 10% of the way, which keeps clothes in their colors.
- `GroundMap` (`client/scenery/ground_map.h`) is a picture of 512 pixels square of the whole land, worked
  out once as the land loads, that holds how much of the sky the leaves, roofs and walls over a place
  cover, how soon it has puddles, its height, and how far it lies under the ground within about 14 m of
  it. The world shader takes up to 25% of the sky's fill off flat ground under cover and 15% off what
  stands on it, fading from 1 m to 4.5 m over the ground, and darkens the foot of whatever stands up. That
  grounds trees, walls and figures without a screen-space pass.
- All of it works with cel shading, which puts the rim and the shine in flat bands like the sun's
  light.
- Lava and ooze add emission to the sun's light, strongest at wave tops, which takes them past white
  to bloom, as the fx do. A colour past white is scaled down to white by its brightest channel,
  since clipping channels apart turns a bright orange yellow.
- A biome's sea can have a `crust` ([world file](world.md#biomes)), which the sea's shader draws as
  plates cut by cell (Worley) noise, the cell of the nearest of points scattered one to a cell. They
  drift with the flow, finer cracks cross them, and their seams of molten rock glow past white into
  the bloom and open wider where the waves crest. Bubbles rise one at most to each 4 m square and
  burst at the end of their round, and the weather spits sparks from them, worked out from the same
  hash and clock on the CPU (`BubbleIn`, `client/scenery/sea.h`).
- Whoever wades leaves rings on the water, players, NPCs and monsters alike, which the client works
  out from where it draws each figure, so the server sends nothing for them. `Wake`
  (`client/scenery/wake.h`) starts a ring where a figure steps in, another each 0.6 m it goes, and a
  faint one each 1.5 s it stands, stronger the deeper the water is up to 0.25 m. A ring spreads at
  0.7 m a second and lasts up to 7 s, less when it's weaker. The 96 newest within 60 m go to the
  sea's shader, which draws a line of foam round all of them together and a fainter one inside it,
  with each ring barely showing between. Whoever walks outruns the rings, and trails the two arms of a
  wake for about 12 m, while a diver leaves none. On lava or ooze it draws them as molten cracks through
  the crust.
- A lake with `lilies` in the world file has lily pads (`client/scenery/lilies.h`), placed from the seed
  in patches where the water is 0.3 to 1.5 m deep, some of them in bloom. `WaterAt` works out the height
  and the slope of the water under each as the shader does, which keeps them on the waves. A wader
  pushes them aside and they drift back, while a passing ring rocks them. The Meadows' lake has them.
- The stream of a fall ([Falls](island.md#falls)) is a sheet (`Falls`, `client/scenery/falls.h`),
  laid 8 cm over the ground across the hill's top from up to 12 m behind the lip, and falling from
  the lip in the curve of a stream that leaves it at 1.8 m a second, 0.35 m clear of the cliff's
  triangles and leaning out ahead of where they would push it. Its shader (`fall.frag`) streaks it
  along the flow by how long the water takes to come to each point, so the streaks move as fast as
  the water does, slowly on top and stretching long as it speeds down the fall. Water runs clear
  with white foam, more of it lower down, and lava and ooze glow under plates of crust that the fall
  tears apart, in the colours of the land's sea.
- Where a fall's stream goes in, it drops a ring on its pool each 0.3 s, as wading does, and the
  weather draws drops and puffs of mist off water, and sparks off lava and ooze, with the weather
  turned off too. A fall of lava or ooze lights its cliff and its pool with a point light reaching
  12 m, and the rush of a fall is heard within 36 m of where it lands, as splashing and rain on
  water, or as louder lava with crackling.
- The magic of a gate lights its platform and the ground round it in the color of its strands, from
  one point light per gate in the middle of the knot, which reaches 9 m, flickers and shines from
  0.7 by day to 2.6 beside an angry one by night (`Knots::Lights`).
- Water glitters on the way to the sun or the moon, and to the fires by the shore. `sea.frag`
  reflects the way to the camera off four small waves that it adds, which lean different ways, and
  raises how closely it meets the light to a high power, which breaks the path into sparks. Foam
  runs along the shore in a laced line that comes and goes.
- Heat shimmers over lava. Before drawing its own colours, the sea's shader draws into an eight-bit
  heat frame that shares the frame's depth, writing which way and how much the air over each of its
  pixels bends, fading out past 25 m. The final pass moves where it reads the frame by up to 0.4% of the screen,
  by the strongest heat at the pixel or a little way below it, so the air over the lava wobbles too.
- The sun's shadows come from a shadow map, as in raylib's
  [shadow map example](https://github.com/raysan5/raylib/blob/master/examples/shaders/shaders_shadowmap.c).
  Before the world is drawn, the hills, trees, stones and figures near the camera are drawn from the
  sun, with an orthographic projection, into a depth texture of 2048 texels square (1024 in a
  browser or on a phone). It covers 48 m across the sun's view, or up to 96 m with the camera far out,
  and `SpanOf` centers it ahead of what the camera looks at by as much as keeps the ground at the lower edge
  of the screen in the map. It moves by whole texels so that shadow edges stay put as the camera moves. The world's
  own shaders draw it, which poses the figures' shadows with the same bones as the figures, and the
  shadow of a body that crumbles sinks into the ground as it goes. The fragment shader reads the map
  through a shadow sampler, whose linear filter compares a depth with the four texels round a point and
  blends the answers. It reads 4 points of a disc of 8 cm radius, turned by an angle that changes from
  pixel to pixel, and where some are lit and some are not, 12 more (4 in a browser or on a phone) on a
  golden-angle spiral, which gives a shadow a soft edge about 16 cm wide.
  The depth a point is compared with is the one the surface has there, found from how its depth in
  the map changes between neighbouring pixels, with 2 cm to spare, which keeps a surface from
  casting stripes of shadow on its own face. A face turned nearly edge on to the map's sun fades out
  of the map's shade, since the map holds its flat triangle while the light follows the normals
  smoothed between triangles. The map is cast from the sun while it's 27° up or higher, and below
  that from a sun on the same way across the ground lifted to 27° (`ShadowSun`), which keeps a
  shadow within about twice the height of what casts it, as games keep them. The faces are shaded from
  there too, while the light's colour follows the real sun. The shadows fade out towards the map's edge
  and, smoothly, as the sun goes down from about 6° to about 1° above the horizon, and they
  multiply with the clouds' shadows. A figure keeps a lighter dark patch at its feet, which is as
  dark as before when shadows are off. Water takes the shadows of what stands over it from the same map
  with four reads (`Sunned` in `sea.frag`), at a place that the slope of its waves moves, which gives the
  shadow a wavering edge. A shadow leaves 55% of the light on the water.
- Water mirrors what stands round it. After the shadow map, `Renderer::DrawReflections` draws the
  world from the camera turned upside down under the water (`Mirrored`,
  `client/render/reflections.h`), into a half-float picture half as wide and high as the frame, which
  comes out turned left to right and so keeps the fronts of its triangles. The near side of the
  projection lies along the water (`CutBelow`), which leaves out what's more than 12 cm under it. The picture holds the sky, the hills with their
  trees and buildings, a fall, and within 40 m the campfires, the figures, their pets and
  mounts, while the rain and the glow of skills stay out. `Sea::Shows` skips what would be mirrored
  where the ground is dry, and the pass is skipped where the camera has no water in its view, or the
  land has lava or ooze, whose crust hides a mirror. The fog in the picture starts and ends at 0.7 of
  its distance. `sea.frag` reads the picture where the smooth slope of its waves, a fifth as steep,
  turns the way to a point 10 m off, with less of a bend within a tenth of the picture's edges, and
  mixes it in where the sky's colors go without it, a little more strongly.
- The combine pass grades the frame in the colours of its land. Each biome in the
  [world file](world.md#biomes) gives a `grade` by day and a `night_grade`, whose `lift` raises the
  shadows towards a colour, `gamma` bends the middle tones and `gain` scales the whole, as
  `gain * (c + lift * (1 - c))` raised to `1 / gamma`, per channel. `Paint` turns between them by how
  dark the hour is, which gives the Ashlands purple shadows, the Crypt cold ones and nights a cooler
  blue. A grade's `vibrance` then moves colors away from grey, the dull ones the most, which leaves
  faces and what's bright already as they are, and its `contrast` mixes in a curve that darkens the
  shadows and brightens the lights. The grade is five uniforms and a few instructions per pixel, over the
  world alone, since the interface is drawn after it.
- A pixel that's far past white is mixed up to halfway to white, which gives a fire, the sun and a bolt a
  pale core in a colored glow.
- A heavy blow jolts the frame (`Renderer::Jolt`). A hit that takes a tenth or more of the player's
  health, or a boss's special landing within 30 m of the camera, darkens the edges of the screen
  towards a deep red and pulls red and blue apart from the middle outwards, by up to 1.4% of the
  frame at its corners, fading out over 0.45 s. The Heavy blows setting scales it, down to off.
- FXAA (Timothy Lottes' fast approximate anti-aliasing) is the last pass. The frame and its bloom go
  into an eight-bit picture at screen size, and a shader finds each edge's direction from the
  brightness around a pixel and blends along it.

| Graphics setting | Default |
|---|---|
| Bloom | on |
| Anti-aliasing | on |
| Shadows | on |
| Light shafts | on, and off on phones and in the browser |
| Soft light (the haze and the lights of fires, windows, gates and fireflies) | on, and off on phones and in the browser |
| Reflections (the land and the figures in the water) | on, and off on phones and in the browser |
| [Grass](#grass) (Off, Low, Medium or High) | High, and Low on phones and in the browser |
| Heavy blows (the dark edges and split colours of a heavy blow) | 100% |

The client keeps them with the sound settings in `settings.txtpb` (see [Music](#music)).
