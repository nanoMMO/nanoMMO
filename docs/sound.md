# Sound

The client makes its sound effects from code as it starts, apart from those of the skills, which are recordings
like its music.

## Music

In the world the client plays the songs in `client/assets/music`, which are the game's own
([client/assets/music/README.md](../client/assets/music/README.md)). The build copies the folder next to
the client, and a download has it, while the APK leaves it out for its size. A page downloads the songs
from `music/` beside it, a song at a time as `Programs` picks it, since together they are larger than
the game (`Fetch` in `client/sound/audio.h`). It keeps the songs it has until it is closed.

- `client/sound/audio.h` holds raylib's audio device (miniaudio, opened after the window) and the streamed
  song, and `Songs` lists the folder's. Without a sound card, as in a container, the client runs silent
  and logs why, and without songs the music alone is silent.
- A stream plays from two buffer halves of about 0.25 s, `UpdateMusicStream` decoding one while the
  device plays the other. The client calls it per frame, and the music skips when a frame takes a
  quarter of a second.
- `client/sound/jukebox.h` holds `Jukebox`, which has the volumes and says when a song starts, changes
  and stops, and `Programs`, which picks the song. `Playlist`
  [shuffles](https://algs4.cs.princeton.edu/11model/Knuth.java.html) the songs of a place, playing each
  once a round, and a round doesn't open on the song that closed the one before. They work from the
  frame time and state, apart from raylib, and their tests need no sound card. A song turns off raylib's
  default looping.
- The Sound page has Volume (raylib's master volume), Music, Effects (steps, skills, gates and
  ambience) and Mute. Sliders span 40 dB, a tenth of the amplitude at the middle, with silence at the bottom,
  since loudness is heard logarithmically. A slider at $s$ between 0 and 1 multiplies the amplitude by
  $10^{2(s - 1)}$ (`Gain`, `client/sound/sound.cc`).
- Settings are kept in `settings.txtpb` (protobuf text format), in
  `~/Library/Application Support/nanoMMO` on macOS and the XDG config folder elsewhere
  (`~/.config/nanommo` unless `XDG_CONFIG_HOME` is set). Missing fields or a missing file give the
  defaults, hand-edited volumes are clamped between silence and full, and a value that isn't a
  number keeps its default. The client writes the file when a slider is released, to
  `settings.txtpb.new`, then renames it over the old one, which survives a crash mid-write.

### The songs of a land

| Place | Songs |
|---|---|
| A land | `songs` of the land in `data/world.txtpb` |
| An open land, while the guild of the player is at war | `war_songs` of the world |
| A dungeon or a battle, also during a war | `songs` of its land |
| The [lobbies](factions.md#campus-martius) of a battle | `lobby_songs` of its land, or its `songs` without them |
| A place whose songs have no file in the folder | all songs |

| Change | Time |
|---|---|
| Entering the world | the song fades in over 3 s (`kFadeIn`) |
| Another place | after 4 s in it (`kSettle`), the old song fades out over 5 s (`kCrossfade`) as the new one fades in over 3 s |
| Between two songs | 6 s of silence (`kRest`) |
| Leaving the world | the song fades out over 1.5 s (`kFadeOut`) |

A song that is on the list of both places keeps playing, and the 4 s keep a walk along the border of two
joined lands from changing the music back and forth. The names of the songs aren't part of the
[client hash](content.md#client-hash), which lets a server and its clients differ in them.

### Ducking

The songs are at -16 LUFS and the [violin](#the-violin) at -17, which makes two tunes at once hard to follow. `Ducking`
(`client/sound/ducking.h`) lowers the song near the violinist and the bard to let theirs be heard.

| Distance to the musician | Song |
|---|---|
| From 30 m on | full volume |
| 24 m | -2 dB |
| 18 m | -9 dB |
| Up to 12 m | -20 dB (`kLowest`) |

- The song takes up to 2 s to go down (`kDown`) and up to 5 s to come back (`kUp`), also as a musician rests between two
  tunes.
- The song goes down less when Effects, which has the tunes, is set lower than Music, and stays as it is with Effects at
  the bottom.
- In a browser and in the iOS app the musicians are silent, and the songs keep their volume.

## Sound effects

Steps, swings, impacts and gates have sounds synthesized in C++, and the skills of a player have
[recordings](#the-recordings-of-the-skills). `Soundboard` (`client/sound/soundboard.h`) turns the figures
and the hits of a frame into shots, and `Mixer` (`client/sound/mixer.h`) plays them on 28 voices in the
callback of the audio device.

<!-- diagram: sound -->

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
  stone, and on a [bridge](buildings.md#bridges) wood.

| Ground | Step |
|---|---|
| Grass | soft thud and a brush |
| Sand | hiss of grains |
| Snow | crunch |
| Ashlands ash | dry crack |
| Rock | knock and grit |
| Crypt stone, a castle's floor | low knock and a scuff, with a faint echo |
| Wood | low knock of the board with the hollow under it, and now and then a creak |
| Sea | splash and bubbles |

- The steps of a monster of `BONE` have a [rattle](#bones) of loose joints in the same take, about 5 dB under
  the step, and use a single voice as other steps do.

- `PickUp` (`client/sound/loot.h`) is loot that lands in a leather pouch. Each kind in the table plays once
  for all of it that is taken together, 80 ms after the one before, with four takes and up to 6% of pitch.

| Loot | Sound |
|---|---|
| Coins | Nine coins in 0.2 s, each struck twice, with the bending modes of a free disc from 5 to 7.6 kHz that fade by two thirds in about 25 ms |
| A potion or another flask | Two taps of a glass vial at about 2.5 kHz, and four bubbles that rise in pitch |
| Other items | Two pats on leather, the second 8 dB quieter |

- `RushOfAir` (`client/sound/swings.h`) is the air of a [dash](movement.md#dashing), 0.23 s of noise that
  peaks after 60 ms and is 12 dB lower 130 ms later. Its octaves from 2.5 to 10 kHz are level, and what is
  under 1 kHz is 12 dB lower in all. It has four takes, and those of other players get quieter with their
  number, as skills do.
- `Slide` is the leather of a weapon that goes onto a [back](figures.md#weapons-on-the-back), with a little steel
  when it's drawn. It plays at a quarter of a sound's volume.
- A skill without a recording takes its sound from its `fx` (see [Moves and fx](figures.md#moves-and-fx)), a
  layer per kind at the fx's `from_ms`, which gives new skills and designed ones sound without extra work.
  `TARGET` fx sound when a monster is picked. The fx color sets the pitch of what rings, two octaves from
  red up to blue, which makes frost ring higher than fire. [How a fight sounds](#how-a-fight-sounds) has the
  way the layers fit together.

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
- Sounds are panned relative to the camera and get quieter with the distance, as below.
- `./build/bin/nanommo_sounds`, from `tools/sounds`, plays the sounds outside the game. Up and down
  pick one, and Space plays and draws it. With a folder, as in `nanommo_sounds /tmp/sounds`, it
  writes them there as WAV files without opening a window or the speakers. There's a reel for each pair of
  weapon and hard material (`hit-sword-bone.wav`), for misses, for each skill and for a walk and a run on
  each ground. `combo-sword-armor.wav` has the basic attack on the Living Armor, and `fight-20s.wav` a
  scripted fight of six players in the Meadows, which run through the game's `Soundboard` and `Mixer`.
  `bones-grass-walk.wav` has a skeleton that walks past, and `bones-fall-skeleton.wav`, `bones-fall-hound.wav`
  and `bones-fall-colossus.wav` a combo that kills.

A sound is at full volume up to $d_\text{near}$ = 4 m from the player (`kNear`). Further away its amplitude falls as one over
the distance $d$, as it does in open air, times a factor that fades it to silence at $d_\text{far}$ = 40 m (`kFar`).
`Hear` (`client/sound/soundscape.cc`) computes it.

$$
v(d) = \min\left( 1, \frac{d_\text{near}}{d} \right) \min\left( 1, \frac{d_\text{far} - d}{d_\text{far} - d_\text{near}} \right)
$$

That is 0.44 at 8 m, which is 7 dB down, and 0.11 at 20 m, which is 19 dB down.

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
| `FLESH`, `SHELL` and players | the recording of the skill, or `HitSound` (`client/sound/strikes.cc`) from its fx with a layer for the material | the rush of air from its `TRAIL` |

- A swing without a target sounds as one at a hard material does, and louder, since a hit seldom follows.
- `Bladed` tells the skills that hit with the weapon, by a `SLASH`, or by a `TRAIL` in a skill with `blows`.
  The spells keep their blows in the sound of the cast.

#### The recordings of the skills

`client/assets/sounds/skills` has the sounds of 23 skills, made with an open sound model on our own machine
([client/assets/sounds/README.md](../client/assets/sounds/README.md#the-skills)). `SkillRecordings`
(`client/sound/recordings.h`) finds them by the name of the skill, and `Soundboard` plays a skill without a
file from its `fx`.

| File | Has | Plays |
|---|---|---|
| `phantom-rush.ogg` | the swings, the magic, and the ground or the spell that bursts | as the skill starts, with or without a target |
| `phantom-rush-hits.ogg` | the cuts and thuds on a target, on the same timeline | as a blow lands, from its `at_ms` up to the next blow |

- The second file is there for skills that hit with a blade or the body. A spell keeps its blows in the first.
- On a hard material the recorded hit plays with the `Impact` of the weapon under it, at half of its volume.
- A swing of the pickaxe plays its recording from the start of the swing, once per swing.
- A recording is decoded when it's first wanted, which takes about 3 ms on one core of an M-series Mac, and
  is kept in one take, or two with the duller copy for other players.
- The files hold 1 MB in all, which a browser downloads with the page.

#### Hits on hard materials

An impact is a `Boom` with a layer for the material over it, at half of its level and 0.85 of it for bone.
The layer is modal synthesis, which is a sum of decaying resonances set off by a contact force, with noise
in bands that decay at different rates (`client/sound/matter.h`).

| Material | Made of |
|---|---|
| `BONE` | short, stiff bars at 520 to 1,250 Hz that decay within a few milliseconds, splinters and a [clatter](#bones) of 4, 6 or 8 clacks by weight |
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

For the basic attack, designed skills and others without a recording, `client/sound/strikes.cc` puts a
skill's layers together in the style of sword fights in Korean action MMOs, where a swing is a short, bright
rush of air, a hit is several sounds at once, and a combo grows toward its last blow.

- `CastSound` has the layers of a skill without its hits, and `HitSound` one hit from its first cut on. Both
  take their gain from the skill as a whole.
- A hit starts its two layers on the same sample, which are a `Boom` as long as the weapon is heavy, and a
  tear of noise that sweeps down from 5,200 Hz to 1,100 Hz, fainter for a hammer or a staff.
- In a run of cuts the pitch climbs up to five semitones. The last cut is louder, lasts longer and sends
  more to the reverb. The three swings of a basic attack are a run too, from Strike to Overhead Cut.
- The blow at the first `SHAKE` of a skill is its main one, and the size of the shake sets how heavy it is. Up to 0.4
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
  thud for flesh. A spell adds a [clatter](#bones) on bone, a rattle on plate and grit on a tower's stone.
- A synthesized skill has two takes, a skill designed from parts one, and a duller copy for when others use
  it. Those play at 0.6 of your volume, and lower as more of them start within about a second (`Crowd`),
  which keeps a crowd of fighters about as loud as one of them.
- A skeleton's swing starts late enough for its rush of air to end as its blow lands.

### Bones

`client/sound/bones.h` has the sounds of bone on bone. All of them are made of one clack, which is noise in
four bands that is 20 dB down within about 10 ms, too soon for a pitch, and that repeats after 1.8 to 4.5 ms.

| Band, for a hollow at about 400 to 2,400 Hz | Level | Time constant |
|---|---|---|
| half of the hollow | -11 dB | 3.5 ms |
| the hollow | 0 dB | 3.2 ms |
| 3.4 times the hollow, up to 5.2 kHz | -4 to 0 dB | 1.7 ms |
| 6.5 times the hollow, up to 9.5 kHz | -9 dB | 0.9 ms |

| Sound | Made of | Plays |
|---|---|---|
| `Rattle` | 3 to 5 clacks, 12 to 38 ms apart | in the steps of a monster of `BONE` |
| `Clatter` | clacks about 20 to 28 ms apart at first and 18% farther apart from one to the next, with the first as the hardest | in hits on `BONE` |
| `Crumble` | a `Clatter`, loose pieces, joints and the bones of the body as they land | as a monster of `BONE` with a body that `falls_apart` dies |

```
 0 s            gives way, a Clatter of 5
 0.2 s - down   5 loose pieces land and bounce, and 10 joints a second knock closer and closer together
 down           13 bones land within 0.17 s, over a low thud
 down + 0.9 s   the last bounce, each of which keeps 28 to 46% of the speed
```

- `down` is the time of the first key of the [death move](characters.md) that reaches 90% of its lowest `lift`,
  1.4 s for a skeleton and 0.7 s for the Bone Hound. A bigger monster has lower clacks.
- `Soundboard::FallApart` plays one of three takes per kind for a monster that was alive in the frame before. It
  plays up to three in a frame, which leaves two of the five voices for the hits of others.
- A take of `Crumble` renders in about 4 ms on an M-series Mac, and is queued as the monster comes within 40 m.

### Fireworks

`Soundboard::Firework` plays the liftoff, the burst and the sparkles of a firework
(`client/sound/pyrotechnics.h`), late by the distance at 343 m/s. The burst has a crack, seven bands of
noise from 45 Hz to 3.2 kHz, a thump that falls to about 58 Hz, four echoes that are duller each time and
a roll of 3.8 s. A bigger shell plays lower.

### Collapsing towers

`Collapse` (`client/sound/collapse.h`) is the sound of a [tower](buildings.md#towers-of-campus-martius) that
falls, about 4 s long. `Renderer::toppled` lists the towers that start to fall in a frame, and
`Soundboard::Fall` plays one of three takes per tower.

```
 0 s        gives way, a Quake at 0.4 of its level
 0-1.1 s    noise in five bands from 70 Hz to 1.8 kHz that swells, with 7 stones closer and closer together
 1.1 s      the top lands (Topple::kDown), a Quake
 1.1-4 s    9 stones farther and farther apart, 160 grains and a low roll
```

- A stone is a `Boom` of 0.6 to 1.2 times the usual length.
- Its volume halves at 25 m, which carries it over most of the field, where a blow is silent from 40 m on.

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
- The steps of others get quieter as more of them are near (`Crowd`), by 3 dB with 4 of them within the last
  0.6 s and by 6 dB with 16, weighted by how loud they are at the camera.
- Impacts and the swings that go with them lose their highs with the distance, from 18 kHz near to 3.3 kHz
  at 40 m, and send to the echoes, which are five early reflections in the open and a short reverb on
  stone floors. The other sounds are `dry`, which plays them as rendered.
- A limiter that looks 2 ms ahead keeps the peaks under -1 dB.

## The weather's sounds

`Ambience` (`client/sound/ambience.h`) is the weather and time of day as sound, synthesised at startup
and played on a raylib audio stream filled 1/20 s at a time.
Loops are eight seconds, made slightly longer and crossfaded end into start.

| Loop | Made of |
|---|---|
| Rain | 420 splashes a second between 700 and 9,000 Hz, over a bed of two bands of noise for the drops farther away |
| Downpour | 1,800 splashes a second |
| Drops on water | 190 splashes a second between 450 and 2,400 Hz |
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

### Water

The rain, the drops on water and the fountain come from `client/sound/water.h`. They have no notes in them,
since a short sine is heard as a pitch however fast it dies away, and many of them ring like a glass.

- `AddSplashes` puts bursts of noise at random times, each in a band an octave wide around a frequency that is
  drawn log-uniformly. A splash fades by 1/e after 7 to 9 periods, which makes the low ones last longer.
- The sheets of a fountain are four bands of noise from 260 to 5,600 Hz, whose levels wander by a third to a
  half, 5 to 13 times a second.
- The rain follows a recording in its spectrum and in how far a 23 ms window repeats, the highest
  autocorrelation at lags of 220 Hz to 3.7 kHz. `client/sound/water_test.cc` keeps the median of that under 0.27.

| Sound | Repeats, median |
|---|---|
| A recording of rain | 0.17 |
| Rain, a downpour, drops on water | 0.18, 0.16, 0.21 |
| The fountain | 0.20 |
| Drops made of sines, for comparison | 0.29 to 0.54 |

### Loops at a place

`Loops` (`client/sound/loops.h`) plays loops that come from a place, such as a fountain, the violinist and the bard, into the
stream of the ambience.

- A loop is at full volume up to 5 m from the player, at half at 12 m and silent from 30 m on (`Carries`), and pans by the angle
  to the camera's right.
- `Renderer::playing` gives the position in a loop with each frame. A loop that is more than 0.15 s away from it, as after a
  stall, fades out for a moment and goes on from there, which keeps the violin in step with the bow.
- `Loops::Use` sets the samples of a name. `fountain` is synthesized at startup (`FountainSound`) as
  [water](#water).
- `Loops::Make` synthesizes a loop on a separate thread, as `violin` and `lute` need. The loop is silent until the first frame that finds it
  ready, where `Hear` takes the samples over. As the client quits, the synthesis stops early and the thread is joined.
- A loop has 16 bits a sample in memory, as the takes of the [sound effects](#sound-effects) do.
- A loop peaks at 0.8 and plays at half of that, which puts the violin at a median of -17 LUFS within 5 m, 4 dB above the
  fountain.

### The violin

`ViolinSound` (`client/sound/violin.h`) synthesizes the waltz that the violinist in the town square plays, by physical modeling.
`client/sound/tune.cc` has its notes, whose times the violinist's moves in `data/automatons.txtpb` follow.

<!-- diagram: violin -->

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

### The lute

`LuteSound` (`client/sound/lute.h`) synthesizes the lullaby that the bard in the castle of Candlemere plays, 24 bars of 6/8 in
D Dorian. `client/sound/tune.cc` has its notes in two voices, by the eighth that they are plucked at.

<!-- diagram: lute -->

| Part | Model |
|---|---|
| Plucks | The bass 22 ms ahead of the top note above it, up to 7 ms of unevenness, and a phrase of four bars that swells toward its middle. A note rings until its course is plucked again |
| String | The algorithm of Karplus and Strong, a delay line of one period with a low pass at 6.5 kHz in its loop. The quill plucks at 17% of the length, louder notes with a sharper edge. Five of the six courses have two strings, 1.3 cents apart |
| Body | Eight resonances from 118 Hz to 1.75 kHz with a Q of 3 to 9, which color the strings without a ring that lasts, and a rise of 6 ms at the start of a note |
| Echo | Seven reflections 71 to 367 ms late, each duller than the one before |
| Level | The gain follows the peaks within 30 ms to the power of -0.35, which brings the median from -23 to -19 LUFS at a peak of 0.8 |

- Plucks, body and echo go round the loop, and what still rings at its end sounds under its start. The loop is 2,032,128
  samples or 46.08 s long.
- The seed of the random numbers is fixed. On one core of an M4 Pro the loop takes 0.2 s, and it needs 4.1 MB from then on.
- The bard is silent in a browser and in the iOS app, as the violinist is.
