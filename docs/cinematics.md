# Cinematics

A cinematic is a scene that takes the whole screen in place of the game, with a camera, figures, music and
lines of text. A quest or a new character starts it, and the player can skip it. The scenes are entries in
`data/cinematics.txtpb`, made of the same shots as [the films](cinema.md#shots), and a new one needs no code.

![A farmer in a field of flowers between two black bars, with his name over two lines of text](screens/cinematic.webp)

| Cinematic | Land | Starts |
|---|---|---|
| The Furrow | Meadows | Before the first login, and with a new character ([The prologue](#the-prologue)) |
| Wenfold | Meadows | At the second of the two places in the quest The Road to Wenfold |
| The Standing Glass | Ashlands | At the glass, in the quest of that name |
| The Green Door | Meadows | At the second of the two stops in the quest Forty Stops |

## A first scene

An entry with one shot and two lines is a complete cinematic. The length of the shot comes from the lines, and the
lines take theirs from the time that it takes to read them.

```protobuf
cinematics {
  id: 9
  name: "The Lighthouse"
  land: "Meadows"
  done: 1
  song: "rain-on-the-boulevard"
  shots {
    id: "coast"
    orbit { center { x: 155 z: 42 up: 8 } radius: 40 up: 14 from: 20 to: 60 }
    fade_in: 1
    lines { text: "The lamp has been burning since the autumn." }
    lines { npc: 1 text: "I went up there last week, and there was nobody home." }
  }
}
```

The client plays it as the files are saved, in an endless repeat.

```sh
./build/bin/nanommo_client --view data "The Lighthouse"
```

`nanommo_cinema` checks the shots for figures that stand in a wall or a tree, and draws a frame of one without the
text.

```sh
./build/bin/nanommo_cinema check "The Lighthouse"
./build/bin/nanommo_cinema "The Lighthouse" out shots=coast still=2
```

## What starts it

| Field | The cinematic starts |
|---|---|
| `new_character` | For a character of level 1 that hasn't finished a quest |
| `taken` | Once the player has taken the quest with this id |
| `reached` | Once the goal of the quest is reached, such as at the last of the [places to visit](quests.md#places-to-visit) |
| `done` | Once the quest is turned in |

- It plays in the `land` of the entry alone. A player who turns the quest in elsewhere sees the scene on the way back
  through that land.
- A character sees it once. The world sets the flag `watched_<id>` on the player as it starts, which is saved
  with the flags of the quests.
- The client waits until the player has stood in peace for 0.8 s (`App::Quiet`, `client/app/cinematics.cc`),
  which means without an open window or a loading screen, out of deep water and with the monsters within 14 m at
  rest.
- A cinematic that is due as the player arrives in the land starts out of the loading screen. The screen lifts on
  the first shot (`Loading::lifts`), and the game appears once the scene is over.
- The log of a finished quest has a button to watch the cinematic again, in the land that the scene is set in.
- A client with `--watch` skips those of `new_character`, since each start of it is a new character.

## The prologue

The cinematic of `new_character` plays in two parts, split at the first shot that has a player with `you`
(`client/cinematics/prologue.h`). The shots before it need no character.

```
 first start --> loading --> PrologueOf --> login --> loading --> ArrivalOf --> game
                             5 shots                              2 shots
```

- The prologue plays at the first start of the client on a computer, in place of the login screen, over the land
  that the [login scene](interface.md#the-login-scene) uses. Escape goes to the login.
- The settings keep `prologue_seen` once it is over or skipped. A new character on that computer gets the arrival
  alone.
- Both parts play with the new character where the prologue hasn't been shown.

| Start of the client | Prologue before the login |
|---|---|
| With a login in the settings, from an earlier version | No |
| On low graphics, or on a page that crashed at the last visit | No, since the login has no land behind it there |
| With `--offline`, `--watch` or `--view` | No, since these have no login |
| With a cinematic in another land than the Meadows | No |

## The shots

A shot has the fields of [a film](cinema.md#shots), with the camera, players, NPCs, monsters, sky, corrupted
ground and fireworks. A cinematic adds the fields below.

| Field | What it does |
|---|---|
| `lines` | The text, see [Lines](#lines) |
| `portrait` | The camera in front of a face, see [Portraits](#portraits) |
| `fade_in`, `fade_out` | Seconds from black at the start of the shot, and to black at the end |
| `seconds` | The length, which follows from the lines if unset |
| `you` of a player | Puts the character of the player in this place, with their name, looks, clothes and weapon |
| `gestures` of an NPC | Emotes by their id in `emotes.txtpb`, as for a player |

Places are in meters from the middle of the land, with +x to the east and +z to the south. The map of the menu
and `nanommo_cinema scout <land> <radius>` help to find them ([The stage](cinema.md#the-stage)).

### Lines

| Field of `lines` | What it does |
|---|---|
| `text` | The words, typed at 42 letters a second |
| `npc` | The speaker, by the id in `npcs.txtpb`, whose translated name stands over the words |
| `who` | The name of a speaker who isn't an NPC. A line without a speaker belongs to the narrator |
| `title` | Shows the words in large letters, as for the name of a place |
| `at` | Seconds from the start of the shot. Unset, 0.4 s after the line before |
| `lasts` | Seconds on the screen. Unset, 1.2 s and another second for each 14 letters |

One line is on the screen at a time, and the content checks refuse lines that overlap. The words are English and
get their translations as `cinematic <id>` ([Translations](translations.md)).

### Portraits

`portrait` films the player or the NPC who speaks, and goes along with them when they walk.

| Field of `portrait` | What it does |
|---|---|
| `player`, `npc` | The figure, by the id in the shot for a player or by the place in the list of NPCs, from 1 |
| `back` | Meters from the face, 2.2 if unset. A wave needs 3.3 or more, or the bars cut off the raised hand |
| `drift` | Meters that the camera comes closer during the shot |
| `turn` | Degrees around the figure, from in front of it toward the figure's left |
| `side` | Meters that the face is to the right of the middle of the picture |
| `fov` | Degrees of the picture from top to bottom, 32 if unset |

```protobuf
shots {
  npcs { kind: 3 at { x: 12.8 z: 0.7 } yaw: 240 gestures { at: 1 emote: 1 } }
  portrait { npc: 1 turn: 18 side: 0.45 drift: 0.2 back: 3.4 }
  lines { npc: 3 text: "It let go of the shepherd by morning." }
}
```

### Music

`song` is the name of a file in `client/assets/music` without the `.ogg`, `song_from` the seconds into it at which
it starts, and `volume` a factor on the volume of the music from 0 to 1. The music of the game fades out for the
song and comes back after it, within 1.4 s (`Score`, `client/sound/score.h`). Sounds of the scene, such as steps,
fires and weather, are heard from the place of the camera. The lines aren't spoken.

## While it plays

| Key | Does |
|---|---|
| Enter, Space, a click or a tap | Shows the rest of the line, or goes on to the next one at eight times the speed |
| Escape, or a click on Skip | Goes back to the game |

A line that nobody answers gives way to the next once the time for it is up, and the scene ends with the last shot. This
suits a stream, where a scene plays through without a hand on the keys.

The game goes on behind the scene. The client keeps receiving and sending, and holds the movement and the attack
of the player still. A player who loses health is back in the game at once.

The client tells the server with `watch` in the `Input`, the id at the start and 0 at the end. The world checks
that the cinematic starts for this character in this land (`Audience`, `server/world/audience.h`), and shelters
the player from harm for the length of it and 3 s more.

| Rule | Reason |
|---|---|
| Monsters don't notice a sheltered player, and nothing hurts them | The player can't see what comes |
| A step, a jump or an attack after the first 0.8 s ends the shelter | It can't be used in play |
| A player in a fight, a duel or hunted by a monster gets no shelter | It is no way out of a fight |
| Each cinematic gives it once per character | Asking again changes nothing |

## The parts

```
 quests, flags --> DueCinematic --> Cinema::Start
                                      |
                Reel   fades, shots, lines --> CinemaScreen   bars, words, keys
                  |                        \-> Sounds         the song
                  v
              ShotView   Clock --> Stage --> Animator --> Renderer
```

| Class | File | Does |
|---|---|---|
| `Reel` | `client/cinematics/reel.h` | Keeps the times of the scene, without a renderer |
| `ShotView` | `client/cinematics/shot_view.h` | Draws a shot, also for `nanommo_cinema` |
| `Stage` | `client/cinematics/stage.h` | Moves the figures of a shot |
| `PrologueOf`, `ArrivalOf` | `client/cinematics/prologue.h` | Split the cinematic of a new character at the login |
| `Cinema` | `client/cinematics/cinema.h` | Puts the shots in place of the game and takes them back |
| `CinemaScreen` | `client/ui/cinema_screen.h` | Draws the bars and the words |

## The cinematics file

??? note "common/content/cinematics.proto"

    ```protobuf
    --8<-- "common/content/cinematics.proto"
    ```

| Field | Holds |
|---|---|
| `id` | From 1, kept for good, as the flag of the players who have watched it has the number |
| `name` | The name in the content viewer |
| `land` | The land of the shots, by the name in the world file |
| `new_character`, `taken`, `reached`, `done` | One of them, for [what starts it](#what-starts-it) |
| `song`, `song_from`, `volume` | [The music](#music) |
| `shots` | The shots in their order, up to 120 s together |

The content checks refuse an entry without a start, a quest, an NPC, a monster, an item or an emote that doesn't
exist, a shot without a camera and a scene of more than 120 s. The client checks the weather, the fireworks and the
terminals of a scene as it starts, and stays in the game if one is missing.

The shots, the song and the volume are for the client alone and aren't part of the
[client hash](content.md#client-hash). A new cinematic, or a change to what starts one, needs the servers and the
clients updated together.
