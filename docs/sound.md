# Sound

The client makes its sound effects from code as it starts, and streams its music from files.

## Music

In the world the client plays the songs in `client/assets/music`, which are the game's own
([client/assets/music/README.md](../client/assets/music/README.md)). The build copies the folder next to
the client, and a download has it, while the APK leaves it out for its size. A page downloads the songs
from `music/` beside it, a song at a time as `Playlist` picks it, since together they are larger than
the game (`Fetch` in `client/sound/audio.h`). It keeps the songs it has until it is closed.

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
  stone, and on a [bridge](buildings.md#bridges) wood.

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
- `Slide` is the leather of a weapon that goes onto a [back](figures.md#weapons-on-the-back), with a little steel
  when it's drawn. It plays at a quarter of a sound's volume.
- A skill's sound comes from its `fx` (see [Moves and fx](figures.md#moves-and-fx)), a layer per kind at the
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

### Fireworks

`Soundboard::Firework` plays the liftoff, the burst and the sparkles of a firework
(`client/sound/pyrotechnics.h`), late by the distance at 343 m/s. The burst has a crack, seven bands of
noise from 45 Hz to 3.2 kHz, a thump that falls to about 58 Hz, four echoes that are duller each time and
a roll of 3.8 s. A bigger shell plays lower.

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

`Loops` (`client/sound/loops.h`) plays loops that come from a place, such as a fountain, the violinist and the bard, into the
stream of the ambience.

- A loop is at full volume up to 5 m from the player, at half at 12 m and silent from 30 m on (`Carries`), and pans by the angle
  to the camera's right.
- `Renderer::playing` gives the position in a loop with each frame. A loop that is more than 0.15 s away from it, as after a
  stall, fades out for a moment and goes on from there, which keeps the violin in step with the bow.
- `Loops::Use` sets the samples of a name. `fountain` is synthesized at startup (`FountainSound`) from two bands of noise for the
  sheets of water and about 230 bubbles a second that ring with a rising pitch.
- `Loops::Make` synthesizes a loop on a separate thread, as `violin` and `lute` need. The loop is silent until the first frame that finds it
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

### The lute

`LuteSound` (`client/sound/lute.h`) synthesizes the lullaby that the bard in the castle of Candlemere plays, 24 bars of 6/8 in
D Dorian. `client/sound/tune.cc` has its notes in two voices, by the eighth that they are plucked at.

```text
tune --> plucks --> string: +--> delay of a period --> low pass --+--> body --> echo --> level --> loop
                            |                                     |
                            +-------------- loss <----------------+
```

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
