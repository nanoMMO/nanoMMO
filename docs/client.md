# The client

The client is a C++ program on raylib that plays the game in a window on a computer, in a browser as
WebAssembly with WebGL 2, and on Android and the iPhone, from the same code in `client/`. A frame
runs through the diagram from left to right, from the world that came over the link to the picture
the renderer puts on the screen, while the keys go back to the server once a tick.

<!-- diagram: client -->

| Part | What it does | Code |
|---|---|---|
| Session | Logs in through the login server, enters a world behind the loading screen, moves to the next instance a `Move` names and goes back to the login screen when the connection drops | `client/app/session.h` |
| Link | Brings the world in and sends the inputs out, from a world server over TLS with the worlds over UDP (`Connection`), through a WebSocket to the gateway in a browser (`WebSocketLink`), from a world the client runs offline with the world library of the servers (`LocalConnection`), or from the one creature or character of `--view` (`Viewer`) | `client/net/link.h` |
| Prediction | Moves you at once by your inputs, as the server will, then puts you where a world from the server has you after its last applied input and replays the inputs that came after it | `client/net/prediction.h` |
| Interpolation | Draws everyone else two server ticks in the past, between the worlds either side of that moment, which keeps them smooth when a world comes a tick late | `client/net/interpolation.h` |
| App | Runs a frame in the order its parts need one another, with the input, the hot reload, the connection, the world, the windows, the drawing and the sound | `client/app/app.h` |
| Hot reload | Reads the content folder of `--watch` or `--view` again once a file in it is saved, and loads a shader again once its file is saved | `client/app/hot_reload.h` |
| Platform | Gives the client its window, files, arguments, keys and touches, on a computer, in a browser or on a phone | `client/platform/` |
| Scenery | Builds the lands from the world file, from the ground and the sea to the towns and the weather, all drawn from code | `client/scenery/` |
| Figures | Poses the people, monsters and spiders on their rigs, with their moves, their hair and the fx over a fight | `client/figures/` |
| Interface | Draws the screens before the world and the HUD and windows in it with ImGui, in the theme of the game, over the finished frame | `client/ui/` |
| Sound | Makes the sound effects and the weather loops in code as the client starts, which it plays from where they happen, while the music streams from a file | `client/sound/` |
| Renderer | Draws the scene from the camera, with the shadow map of the sun, into an offscreen frame | `client/render/`, `client/shaders/` |
| Post-processing | Runs shaders over the whole frame before it goes to the screen | `client/render/postprocess.h` |
| Tips | Shows a tip on the game on the loading screen, and on staying alive on the death screen, the next in its list each time from a random start | `client/ui/tips.h` |
| Translations | Shows the words of the client in the language in use, from the PO files, with the servers' sentences translated as they arrive | `client/i18n/`, `client/assets/po/` |

AI shows in the client in two places. Its spiders walk with a body and a gait that came from
[reinforcement learning](ai/reinforcement-learning.md), on a controller written by hand
([Spiders](ai/spiders.md)), while the stories that an NPC tells are written on the servers
([The storyteller](ai/storyteller.md)). [Without a window](headless.md) has the ways to play, draw and test when
there's no screen.

The app is the library `nanommo_client_app`, which the client links on computers, in browsers and on
Android alike, while `client/main.cc` reads the arguments and the content, opens the window and makes
the `App` ([A frame of the client](frame.md#a-frame-of-the-client)). The website of the series draws
the whole game, from the clients to the storage and the monitoring, on
[its home page](https://nanommo.github.io).
