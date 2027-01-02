# Without a window

The client always opens a window, since raylib draws through one. The bots, the cinema and the tests cover
what a client without a window would be for, as they share the messages to the servers or the renderer with the client.

| You want | Use | Window |
|---|---|---|
| Players in a world, for load or for company | `nanommo_bot`, which logs in, fights and quests over the same messages as the client | None, and it runs without a graphics card |
| A picture or a film of a land | `nanommo_cinema`, which draws through the client's renderer ([Cinema](cinema.md)) | Hidden |
| To test something that draws | A test with a hidden window and an `Offscreen` picture (`client/render/offscreen.h`) | Hidden |
| To measure the client's frames | `nanommo_client_bench` ([Benchmarking and profiling](benchmarking.md#frames-of-the-client)) | Hidden |
| To measure what a land costs the client | `nanommo_client_bench lands` ([Benchmarking and profiling](benchmarking.md#what-a-land-costs-the-client)) | Hidden |

## Players without a picture

`nanommo_bot` runs hundreds of players in one process. This has fifty of them log in over five seconds.

```sh
./build/bin/nanommo_bot localhost localhost 50 5
```

[The README of the bots](../tools/bot/README.md) has the arguments, and [Monitoring](monitoring.md) what the bots do in each
mode.

## Pictures without a window

`nanommo_cinema` draws a shot into a picture in memory. With `still` it writes a single frame as a PNG, at
the time given in seconds.

```sh
./build/bin/nanommo_cinema tools/cinema/trailer.txtpb out shots=earthsplitter still=2.5
```

In a test, `Window::Create` takes `Visibility::kHidden`, and `Offscreen` renders into a picture whose pixels
the test can read.

```cpp
const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
    nanommo::Window::Create("test", 64, 64,
                            nanommo::Window::Visibility::kHidden);
nanommo::Offscreen target(64, 64);
target.Render(renderer);
const nanommo::Pixel middle = target.ReadPixel(32, 32);
```

## On a machine without a screen

A hidden window still asks the system for OpenGL, which Linux gives through a display. Over SSH, in Docker
and on CI, `xvfb-run` starts a display in memory, where Mesa draws on the processor.

```sh
sudo apt install xvfb libgl1-mesa-dri
xvfb-run -a ctest --preset release
xvfb-run -a ./build/bin/nanommo_client_bench 40
```

The Dockerfile runs the client's tests this way. The client starts under `xvfb-run` as well, which is how
`compose.debug.yaml` runs it for gdb ([Debugging with gdb](debugging.md)), although nobody can see it or press
keys there.

## A client that plays by a script

This isn't built yet. It would test the whole way from a key to a pixel, with the login, the prediction and
the windows of the real client. `App::Frame` already runs one frame at a time and `LocalConnection` runs a
world inside the client, while the keys still come straight from raylib and would have to come from a script.
