# Cinema

`nanommo_cinema` renders the shots of a film a frame at a time through the client's renderer, and
encodes each as an MP4 with the game's sounds. A film is a text file in the format of `film.proto`, such
as `trailer.txtpb` and `weather.txtpb`. It needs `ffmpeg` on the path and an output folder that exists.

```bash
cmake --preset release && cmake --build --preset release --target nanommo_cinema
mkdir -p out
./build/bin/nanommo_cinema tools/cinema/trailer.txtpb out
./build/bin/nanommo_cinema tools/cinema/trailer.txtpb out shots=earthsplitter still=2.5
```

| Option | Default | Meaning |
|---|---|---|
| `shots` | all | Ids of the shots to render, separated by commas |
| `size` | `1920x1080` | Size of the frame |
| `fps` | 30 | Frames a second |
| `tall` | 0 | 1 renders a vertical frame, 1080x1920 without a `size` |
| `still` | | Seconds into each shot, for one frame as a PNG |

`check` prints the players and monsters of a film that stand in a building, a tree or a boulder, without
rendering it.

```bash
./build/bin/nanommo_cinema check tools/cinema/trailer.txtpb
```

[Cinema](../../docs/cinema.md) describes the fields of a shot.
