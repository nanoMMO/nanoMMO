# Sounds

## The skills

`skills/` has the sounds of the 23 skills of a player, made for the game on our machine with
[MOSS-SoundEffect v2.0](https://huggingface.co/OpenMOSS-Team/MOSS-SoundEffect-v2.0), an open model for sound effects
under the Apache 2.0 license. They're ours, under the game's [license](../../../LICENSE), and need no credit.

The model made 43 sounds from descriptions, such as a sword that cuts through the air, a burst of fire and the
cry of a bird. Each skill puts a few of them together at the times of the effects and blows in
`data/skills.txtpb`, with changes of speed, filters and place between the ears.

| File | What it has |
|---|---|
| `<skill>.ogg` | All that sounds without a target, from the start of the skill |
| `<skill>-hits.ogg` | The blows on a target, at the same times, for the skills that hit with a blade or the body |

`<skill>` is the name of the skill in small letters with a hyphen for a space, as in `heart-of-stone.ogg`. The files
are in stereo at 44.1 kHz. The two of a skill together reach -9.7 LUFS over their loudest 0.4 seconds, and those of
fishing -14 to -15. A skill without a file has a sound made from the effects of the skill
([Sound effects](../../../docs/sound.md#sound-effects)). After a change to the times of a skill, the files need to be
made again, or removed.

## The weather and the gates

The rain, the fire, the gust and the teleport are sound effects from [Pixabay](https://pixabay.com/).

| File | Sound | By | Pixabay id |
|---|---|---|---|
| `rain.ogg` | "Relaxing Rain", a minute of it | [DRAGON-STUDIO](https://pixabay.com/users/dragon-studio-38165424/) | 444802 |
| `fire.ogg` | "Fire Crackling Sound", a minute of it | [Jurij](https://pixabay.com/users/soundreality-31074404/) | 499636 |
| `gust.ogg` | "Wind Gust" | [DRAGON-STUDIO](https://pixabay.com/users/dragon-studio-38165424/) | 386158 |
| `teleport.ogg` | "Transform" | [freesound_community](https://pixabay.com/users/freesound_community-46691455/) | 103819 |

Pixabay's licence lets us use them in the game, but not hand out the files separately, so they
stay out of git, and you make your copies. Find each on Pixabay by id, download it, and make
the file the game plays into this folder:

```sh
ffmpeg -ss 450 -t 61 -i dragon-studio-relaxing-rain-444802.mp3 -ac 2 -ar 44100 \
  -c:a libvorbis -q:a 5 client/assets/sounds/rain.ogg
ffmpeg -ss 10 -t 61 -i soundreality-fire-crackling-sound-499636.mp3 -ac 2 -ar 44100 \
  -c:a libvorbis -q:a 5 client/assets/sounds/fire.ogg
ffmpeg -i dragon-studio-wind-gust-386158.mp3 -ac 2 -ar 44100 \
  -c:a libvorbis -q:a 5 client/assets/sounds/gust.ogg
ffmpeg -i teleport-freesound_community-transform-103819.mp3 -ac 2 -ar 44100 \
  -c:a libvorbis -q:a 5 client/assets/sounds/teleport.ogg
```

The rain and the fire are a steady minute of each, from seven and a half minutes into the rain and
ten seconds into the fire, where it's started. The build copies this folder next to the client.
The client loops the rain while it rains and the fire while it falls in the Ashlands, blows the gust
now and then in the wind, and plays the teleport as you go through a gate. Without a file, as in a
browser, it makes that sound from numbers instead (`client/sound/ambience.h`, `client/sound/foley.h`).
