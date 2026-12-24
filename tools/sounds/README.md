# Sounds

`nanommo_sounds` plays the sounds of a fight without the game. It has weapons that hit hard materials or
miss, the skills, a walk and a run on each ground, combos and a fight of 20 seconds.

```bash
cmake --preset release && cmake --build --preset release --target nanommo_sounds
./build/bin/nanommo_sounds              # a window, with Up and Down to pick, and Space to play
./build/bin/nanommo_sounds /tmp/sounds  # writes them all as WAV files, without a window
```

`reels.cc` lists the sounds and `stage.cc` scripts the scenes with several players.
[Sound effects](../../docs/graphics.md#sound-effects) describes how the client makes and mixes them.
