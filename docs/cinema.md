# Cinema

`nanommo_cinema` renders shots of the lands through the client's renderer a frame at a time, at a
chosen size and as slowly as a frame needs, with the game clock able to run slower than the film's.
It encodes the shots with the game's sounds, and made the trailer and the weather shots. The game plays the
same shots in the [cinematics](cinematics.md), with lines of text over them.

```sh
./build/bin/nanommo_cinema tools/cinema/trailer.txtpb out
./build/bin/nanommo_cinema tools/cinema/trailer.txtpb out shots=earthsplitter size=3840x2160
./build/bin/nanommo_cinema tools/cinema/trailer.txtpb out shots=earthsplitter tall=1   # 1080x1920
./build/bin/nanommo_cinema tools/cinema/trailer.txtpb out still=2.5                    # one frame, as a PNG
./build/bin/nanommo_cinema check tools/cinema/trailer.txtpb                             # people in walls
./build/bin/nanommo_cinema scout Meadows 9                                             # open ground
./build/bin/nanommo_cinema peaks Meadows                                               # high places
./build/bin/nanommo_cinema shores Ashlands                                             # by the sea
```

The name of a [cinematic](cinematics.md) in place of the file films the shots, without the lines of text.

The content comes from the folder beside the program, and the shaders are built in. `content=data` and
`shaders=client/shaders` read them from the repository, which shows a changed color or shader without a build. Two
folders of shaders give a picture of before and one of after from the same program.

`check` walks through the shots without drawing them and prints the first time a player or a living
monster stands in a building, a tree, a boulder or a terminal, such as the fountain in the square.

It needs ffmpeg on the path, which takes raw RGBA frames through a pipe and adds the sound.

## Shots

A film is a text file of shots (`common/content/film.proto`), in the content files' format. A shot has
a land, a length and a camera.

| Field | What it does |
|---|---|
| `camera` | keys at film times, each with an eye, a look point and a `fov`, joined by a Catmull-Rom curve |
| `orbit` | the camera circling a point, looking at it |
| `ease` | eases the camera in and out, from 0 to 1 |
| `up`, `sea`, `island` | a point's height above the ground under it, above the still sea, which keeps a camera over hills level, or above the top of a floating island. A player or a monster placed with `island` stands on that top |
| `tall`, `tall_orbit` | a separate camera for a vertical frame, such as a short's |
| `sky` | the shot's fog, sun direction, `cloudiness` and `light` |
| `touch` | a time and the number of a terminal in the land's list, which sets off the wireframe wave |
| `patches` | corrupted ground, with a place, a `radius`, `fog` for loose cubes over it, and the times `spreads_at` and `spread_at` between which it grows |
| `fireworks` | shells of a `kind` from `data/fireworks.txtpb`, by the game time at which they burst (`bursts`) and the place, with an optional launch place (`from`), `size`, `colors` by layer and `yaw` for the side a drawing shows, which is toward the camera without it |
| `battle` | players of different factions fight each other in the uniforms of Campus Martius, in a land of any kind |
| `lobby` | the hall in which a faction waits for a battle in Campus Martius, with the flags of `lobby_faction` |

- A `sky` can set a time of day and weather as the server sends them (see
  [Day and night](sky.md#day-and-night)). `day` is the start time and `days` the rate in days per
  film second (1/60 is a day a minute). `weather` is `RAIN`, `STORM`, `MIST`, `ASH` or `FIRE`, with
  `strength`, and `strength_to` for weather that comes or goes. `wetness` starts the ground wet. The
  shot's fog, sun, light and clouds apply over them each frame. Lightning is seeded from the shot's
  name, which repeats it between renders.
- A player whose `at` has `sea` flies level, with the heights of the legs above the sea as well. Less than 1.3 m over deep
  water, a mount with wings [trails the claws](pets-and-mounts.md#flying) in it.
- A player's `faction` picks the [uniform](factions.md#campus-martius) they wear in Campus Martius. In a `lobby`,
  it's that of `lobby_faction` without it.
- `follow` films a player with the camera of the game, at a distance and a tilt and with a turn from `yaw` to
  `yaw_end`, which gives way to houses and [opens up](buildings.md#the-camera-in-town) the one that the player is in.
- `shoulder` puts the camera behind a player, at a height and to one side, looking past them at a
  far point and drifting in from `back` to `back_end`, with the player turned to the look point.
  `nanommo_cinema peaks <land>` and `shores <land>` list a dozen high places and places by the sea,
  spread apart, to stand a player at. `tools/cinema/weather.txtpb` has the weather shots.

## Slow motion

`pace` sets the game speed from a film time, easing between values (0.2 is five times slower). The
game clock advances by the film frame time times the pace, in small steps since the pace can change
within a frame. The stage, animations, fx, sea and clouds follow the game clock, the camera the
film's.

## The stage

The stage (`client/cinematics/stage.h`) plays out the shot's players and monsters on the game clock and
hands the client's animator the world as the server would send it.

- Players walk or run at the server's speeds and cast skills at given times. A blow lands at the
  skill's `hit_ms` with the server's reach, arc and push, felling monsters in reach at their last hit
  and knocking them back.
- A cast with a `target_player` turns the player to that rival. In a `battle` the blow shows on the rival, who takes no
  damage from it. A player falls at the game time in `dies` and stays there, and later casts of theirs are left out.
- A leg with an `up` goes through the air, where a mount with wings opens them, and `speed` sets the m/s.
- `gestures` play emotes by their id in `emotes.txtpb`, for `lasts` seconds or until the next leg or gesture.
- `corrupted` gives a monster the cells and the glow of a [corrupted one](monsters.md#corrupted-monsters).
- `faction` gives a tower or a guardian the colors of a faction by the id in `factions.txtpb`.
- `npcs` stand, walk and play `gestures` as players do, without the lines and rounds of `npcs.txtpb`.
- Players dash at the times in their `dashes`, by the numbers of the land's `dash`, which moves what comes
  after in their `legs` along with them. A film doesn't stop them at obstacles.
- Monsters can charge a player and swing once in reach. A pack spreads many of a kind round a point
  in a sunflower-seed spiral.
- `nanommo_cinema scout <land> <radius>` lists the flattest places clear of trees and water within
  the radius, for staging a fight.

## Sound

A shot's sound runs through the client's `Soundboard` and `Mixer` during filming
([Sound effects](sound.md#sound-effects)), with the hits, swings, skills and steps that the client would
play, heard from the camera's look point. In slow motion a sound plays slower and lower, by less than the
picture slows.

A shot with a time of day or weather has the [weather's sounds](sound.md#the-weathers-sounds)
underneath at the look point, with thunder after each bolt. [Fireworks](sky.md#fireworks) are heard from the
camera, late by the distance. `music` lays one of the game's songs under
it all, from 0 to 1 of the game's full volume, starting `music_from` seconds into it and fading in and
out with the shot. `song` names it by the file, such as `old-europe`, or it's the first in name order.
