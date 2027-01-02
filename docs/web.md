# The client in a browser

The client builds to WebAssembly with Emscripten and draws with WebGL 2 from the same C++. Browser
gaps sit behind a small seam, and a few settings differ. A page opens on the login screen, or on
[the prologue](cinematics.md#the-prologue) at the first visit, as the desktop client does, and reaches
the servers through the gateway. Play offline on the login screen starts a local world in the page.

## Build it

It needs Emscripten (built with 7.0, `brew install emscripten` on macOS or the
[emsdk](https://emscripten.org/docs/getting_started/downloads.html) elsewhere) and protobuf's
compiler for the host, built first by the `protoc` preset in `build-protoc`, as for
[The client on Android](android.md).

```bash
cmake --preset protoc && cmake --build --preset protoc
emcmake cmake --preset web
cmake --build --preset web
cd build-web/bin && python3 -m http.server 8000
```

Open `http://localhost:8000/nanommo_client.html`. The page must be served, because a browser blocks
a `file://` page from loading the files beside it.

## Offline

`LocalConnection` (`client/net/local_connection.h`) is a `Link`, like `Connection`, backed by the
world library (`nanommo_world`, [Worlds](worlds.md#the-worlds-library)) in place of a socket. It
steps the world at the server tick, 20 times a second, and passes input and output through
`Inputs`, `DoItem` and `server/net/shown.h` as a world server does, which lets the client draw it
unchanged without copying server code. `LocalConnection` is an
[Adapter](https://www.geeksforgeeks.org/system-design/adapter-pattern/), which gives a `World` the
interface that the client expects of a server. `Send` turns an input into calls on the world, and the
state of the world comes back as the messages of the protocol.

Play offline on the login screen starts it. `nanommo_client.html?offline=1` skips that screen, as
`./build/bin/nanommo_client --offline` does on a computer, and both run without servers or a
certificate.

| Offline | Server-side, absent offline |
|---|---|
| The Meadows with the monsters and NPCs there, and one player named Traveller, who has the first of the `presets` in `data/figures.txtpb`. On a computer `NANOMMO_JOINED=1` adds the lands around them ([Joined lands](worlds.md#joined-lands)) | Other players and other lands (going through a gate tells the player so in chat) |
| Fighting, skills, levels, the bag and aurei, NPC skills and quests, herald factions | Storyteller stories, guilds, trades, duels, and Campus Martius (the herald window tells the player) |
| All client drawing and sound | Saving, which makes a closed page start again |

## Online, through the gateway

A page can open WebSockets but not TCP or UDP sockets. The gateway, `nanommo_gateway` (`gateway/`,
port 8090 in Compose), accepts a page WebSocket, connects to a server over TLS as a desktop client
does, and relays game messages unchanged both ways, which leaves the servers as they are.

| The page opens | The gateway connects it to |
|---|---|
| `/login` | The login server, at `NANOMMO_LOGIN_HOST`, port 7778 |
| `/world/<host>/<port>` | The world Consul lists at that host and port (as the login server lists them), at the address on Consul's network, certificate checked against the host name |

- Other paths, and worlds Consul doesn't list, are refused, which confines the gateway to our
  servers.
- It polls Consul for worlds once a second on a separate thread, and after ten seconds without an
  answer it refuses all worlds.
- World messages share the WebSocket, since a page has no UDP.
- Behind a reverse proxy the address of a page is the last one in `X-Forwarded-For`, which the
  gateway takes from private addresses alone. It tells the login server, which limits logins per
  address ([Accounts](accounts.md)).
- A page silent for a minute, or reading too slowly, is dropped.
- The log has a line per page on open (with the target), on close (with reason and duration), and
  per refusal.

The login screen starts with the gateway the page was built for, `NANOMMO_GATEWAY` in
`client/CMakeLists.txt`, which is our server at
`wss://nanommo-live.nenuadrian.com`. A build for another server
changes it.

```bash
emcmake cmake --preset web -DNANOMMO_GATEWAY=wss://play.example.com
```

`?gateway=` in the address of the page takes priority. With the stack up (`docker compose up -d`),
open the following and log in.

```
http://localhost:8000/nanommo_client.html?gateway=ws://localhost:8090
```

A page from `http://localhost` may open `ws://localhost`. An HTTPS page may open `wss://` alone,
with a certificate the browser trusts, which our authority's isn't (decision 14). A deployment puts
a reverse proxy with a public certificate (Caddy, Let's Encrypt) on 443 for `wss://`, passing to the
gateway.

The login screen's Server field starts with the page gateway and accepts another starting `ws://` or
`wss://`, used from the next login. The browser checks a `wss://` gateway certificate against the
authorities it trusts, and the gateway checks the servers' against ours, which keeps the desktop trust
panel ([decision 63](decisions/0063-a-downloaded-client-asks-for-its-server-and-trusts-a-servers-authority-once-its-player-has-compared-its-fingerprint.md))
out of the page.

## The release zip

Releases include `nanommo-0.116.0-web.zip`, built by the Dockerfile `web-package` stage with
Emscripten 7.0.0 in the `emscripten/emsdk` image ([GitHub releases](releases.md#github-releases)).

```bash
docker build --target web-package --output dist/web .
```

The zip holds the page, module and data, a README, and `index.html` (`client/ports/web/index.html`),
which opens the page with the gateway on the serving machine, `ws://` at port 8090 for an `http://`
page and `wss://` at the same host and port for an `https://` page. Served from the machine running
the release stack gateway (`deploy/compose.yaml`), the folder plays at `http://<that machine's address>:8000`.
That page uses `ws://`, which sends the login and password in plain text, and the login screen
warns of it while the gateway is on another machine. For players across the Internet, an HTTPS
reverse proxy serves the folder and forwards WebSockets at `/login` and under `/world/` to the
gateway, as the README's Caddyfile shows. `NANOMMO_GATEWAY_BIND=127.0.0.1` in the `.env` beside
`compose.yaml` then keeps port 8090, which is without TLS, to that machine.

```bash
unzip nanommo-0.116.0-web.zip && cd nanommo-0.116.0-web
python3 -m http.server 8000 --bind 0.0.0.0
```

## What's different in a browser

| | On a computer | In a browser |
|---|---|---|
| The servers | `Servers` and `Connection`, over TLS, TCP and UDP | `WebSocketLink` through the gateway, worlds on the same stream, or offline with `LocalConnection` |
| The page | A window | `client/ports/web/shell.html` in place of Emscripten's, a canvas filling the window, scrolling off, which lets Space and the arrows reach the game |
| Input | Keys and mouse | Those, and on touch screens fingers, touch controls, a phone layout and a page text bar in `client/ports/web/library_nanommo.js` ([Phones](phones.md)) |
| A screen reader | Through [Read aloud](accessibility.md#read-aloud) | Two live regions in `shell.html`, which `client/platform/voice.cc` writes to, and Read aloud on top |
| Shortcuts in a text field | ImGui's, with Cmd on a Mac and Ctrl elsewhere | The same, picked from `navigator.platform`. `$nanommoKeys` in `library_nanommo.js` takes over the key handlers of Emscripten's GLFW ([Keys and the clipboard](#keys-and-the-clipboard)) |
| Drawing | OpenGL 3.3, GLSL 3.30 | WebGL 2, GLSL ES 3.00, with `LoadGlsl` adding each shader's version line and precisions |
| Pixels per point | Those of the screen, with the window at `FLAG_WINDOW_HIGHDPI` | Those of the screen up to two, in a canvas with a CSS size of the window. `raylib-web-density.patch` and `rlimgui-web-density.patch` in `tools/patches/` size the canvas and the interface, and `watchDensity` in `library_nanommo.js` resizes it when the window moves to another screen ([Quality](art-styles.md#quality)) |
| Letters that the fonts of the game lack | Shown as `?` | Drawn by the browser from the fonts of the computer ([Letters of the browser](#letters-of-the-browser)) |
| The frame | Our loop, waiting for the display in `EndDrawing` | Our loop, waiting for `requestAnimationFrame` in `Window::EndFrame` ([Frames](#frames)) |
| The login request | On a second thread | A WebSocket that `MainLoopQueue` polls once a frame, which keeps the screen moving during a request |
| Full screen | On from the start if it was on before | Off until a click turns it on, as browsers ask for one. In Chrome and Edge a press of Escape still opens the menu (`navigator.keyboard.lock`), and holding it leaves full screen, while other browsers leave it at the first press |
| The settings | `settings.txtpb` in the folder of the user | The same file, kept in `localStorage` between visits by `client/platform/page_storage.h` |
| The graphics picked at first | From the name of the GPU | Medium, or lower by the name of the GPU, the memory and the cores that the browser tells ([Quality](art-styles.md#quality)) |
| Files | Beside the program | Fonts, translations, models and the sounds of the skills preloaded into the page file system at the same paths, with the content sealed in `/content.pack` ([The content pack](content.md#the-content-pack)) |
| A texture read back | In the format it has | As RGBA bytes, the sole WebGL 2 pixel read (`FBO_READ_TEXTURE_AS_RGBA`) |
| Bone matrices | Transposed by OpenGL, with a flag | Transposed on the CPU by our raylib patch, as raylib 6.2 does for one matrix there but not for an array |
| The music | Read from `music/` beside the program | The same songs, downloaded from `music/` beside the page as each is picked ([Music](sound.md#music)) |
| The start of the sound | With the window | At the first key or click, since browsers keep a page silent until then |
| A drag that ends outside the window | Followed by the system | Followed by `setPointerCapture` on the canvas, without which the page misses the release |
| Weather sound effects | Rain, fire, gust and teleport in `client/assets/sounds`, when present | Left out for the same reason, with the sounds synthesised as anywhere without the files |
| The violin in the town square and the lute in the castle | Synthesized on a separate thread at startup ([The violin](sound.md#the-violin), [The lute](sound.md#the-lute)) | Silent, as the page has one thread |

The protocol's login and TLS code, the servers, the bots and the tools are left out of the web
build.

## The banner

A bar of 36 points above the game says that the browser build has limited functionality, with links to the
desktop client on the latest [GitHub release](releases.md#github-releases), our
[website](website.md) with the rankings and the shop, the repository and these docs.

![The town square in a browser below a dark bar with a Download the desktop client button and links to GitHub and the docs](screens/web-banner.webp)

| Case | The banner |
|---|---|
| Closed with the × | Stays closed in that browser, by `nanommo:banner` in `localStorage` |
| Full screen | Hidden until the game leaves it |
| A phone or a tablet (`pointer: coarse`), and the iPhone app | Hidden |
| A window of 800 points or less | Shows the links without the sentence |

The page moves the body below the banner with a transform, which carries the fixed elements along with the
canvas. raylib sizes the canvas by `window.innerHeight`, which `shell.html` defines as the height of the window
less the banner.

## Keys and the clipboard

`PageKeys` (`client/platform/page_keys.h`) and `$nanommoKeys` in `client/ports/web/library_nanommo.js` stand between
the browser and ImGui.

| Case | What the page does |
|---|---|
| Paste | The text comes with the `paste` event, which needs no permission, and `PressPaste` then presses the shortcut in ImGui. raylib's `GetClipboardText` waits for the browser inside a callback of ImGui, which stops the page ([Frames](#frames)) |
| Copy and cut | `navigator.clipboard.writeText`, or `execCommand('copy')` on an `http://` page and in a frame without the permission |
| A key pressed with Cmd | Released a frame later, since macOS sends no `keyup` for it |
| A shortcut with Cmd outside a text field | Left to the browser, and the game sees no key |
| Cmd or Ctrl with A, Y, Z or an arrow in a text field | Kept from the browser, where Cmd+Left leaves the page |
| `/` and `'` | Kept from Firefox, which searches the page on them |
| A press and a release between two frames | The release waits for the next frame, which lets the game see the press |
| Another keyboard layout | The game gets the place of a letter or digit (`event.code`), as GLFW reports it on a computer, and a text field gets the letter |
| The focus goes to another window | All keys are released |
| Keys in the text bar of a touch screen | Left to the bar ([Phones](phones.md#typing)) |

### A gamepad

The page gets a gamepad from the browser with the first press of a button, and raylib reads it with the names of an
Xbox controller ([A gamepad](accessibility.md#a-gamepad)). `node tools/accessibility/play.mjs build-web/bin` plays the
client offline in Chrome with a pretend one. It opens the bag and the menu, turns the camera, walks and takes the
gamepad out, and it reads the two live regions to check what a screen reader would say.

### Input methods

An input method, a dead key and the character panel of the system write into an element of the page that takes
text. `$nanommoKeys` adds an `<input>` with the id `composer`, which has the focus while a text field of the game
does.

```
ImGui ── Platform_SetImeDataFn ──► nanommo_compose_at ──► #composer moves to the cursor
key, composition, panel ──► #composer ──► nanommo_take_composed ──► AddInputCharactersUTF8
```

- The `<input>` shows while a composition is under way, over the cursor of the field, and the list of the input
  method opens under it. The game gets the text at `compositionend`.
- A letter that comes with a `keypress` goes to GLFW as before, and `preventDefault` keeps it out of the `<input>`.
- A password field leaves the focus with the canvas, since an input method would show the password.
- A touch screen has the text bar for this ([Phones](phones.md#typing)).

### Letters of the browser

`AddPageLetters` (`client/ui/page_letters.h`) merges an `ImFontLoader` into each font of the interface, after the
files. ImGui asks for a letter the first time it's shown, and the loader draws it on a 2D canvas with `system-ui`
and copies the coverage into the atlas. Chinese, Japanese and Korean chat lines show with the fonts of the computer,
which keeps their megabytes out of the download. ImGui is built with letters of 16 bits, which leaves out those above
U+FFFF, most emoji among them, and they show as `?`.

The desktop client has the files of the game alone, and shows `?` for all of these.

![The chat in a browser, with a line in Chinese, one in Japanese, one in Korean, and Japanese in the text field](screens/web-letters.webp)

## Frames

The game loop of the page is the one of the desktop client, and it hands the page back to the browser
at the end of a frame.

```
main() ── App::Frame() ── ... ── Window::EndFrame()
                                     │  NextRefresh()
                     Asyncify unwinds the stack to the browser
                                     │  requestAnimationFrame
                     RefreshPicker takes or skips the refresh
                                     │
main() ── App::Frame() ◄─────────────┘
```

`RefreshPicker` (`client/platform/frame_clock.h`) takes the refreshes that come closest to the frame
rate in the settings, 60 or 30 a second, which spaces the frames evenly on displays from 50 to
240 Hz. A hidden tab gets a frame once a second, which keeps the connection alive.

A browser paints after the callbacks of a refresh. The first frame is drawn as the client starts, outside of them, and
shows after the first callback. `NextRefresh` (`client/platform/window.cc`) therefore waits for two refreshes the first
time, or the page would say "Starting…" until the first land is built.

Asyncify makes a function that can wait larger and slower, since it has to save and restore the
place. By default it takes each call through a pointer for one that can wait, which covered most of
the client. The build passes `-sASYNCIFY_IGNORE_INDIRECT`, and the two places that wait are direct
calls from `main()`, the end of a frame and the Web Crypto call that opens the content pack. A wait
behind a virtual function, a `std::function` or a callback stops the page with
`unreachable` or `invalid state`, and work that takes several frames goes through
`MainLoopQueue::Start`, which polls it.

## Memory

A page has less memory than the program on the same computer, and a browser on a small one, such as a
Raspberry Pi, reloads or closes a tab that asks for too much. The WebAssembly heap grows to the most
that was in use at once and keeps that size, which makes the peak while a land loads the number to
watch.

- The meshes of a land take 36 bytes a corner (`Triangles::UploadStill`), and their copies in RAM go
  as soon as they're on the GPU.
- The houses come right after the ground, and the faces of a house go once they're in the squares of the
  land (`LoadChunks`). The parts of a castle give back the spare room of their lists (`AddPart`) and go one by
  one as they reach the GPU.
- Pets, mounts, clothes and the creatures of other lands are built when they're first seen, and the loop of a
  weather sound when it's first heard. The hairstyles and the creatures of the land are built behind the
  [loading screen](interface.md#the-loading-screen).
- The pictures of the items are drawn as a window shows them, at 256 pixels a side in place of 512,
  and the map is 2048 pixels a side in place of 3072.

`CrashedLastTime()` (`client/platform/page_storage.h`) leaves a mark in `localStorage` while the page
is in sight, and takes it away as the page closes. A visit that finds the mark opens the graphics on
the login screen and starts with lower ones.

## When something goes wrong

The page says why it stopped, over the last picture, with a button that reloads it.

![The login screen under a dark veil, with a line that says why the game stopped and a Reload button](screens/web-stopped.webp)

| You see | Why | Do |
|---|---|---|
| `This build runs protoc from NANOMMO_HOST_PROTOC` | `build-protoc` has no `protoc` yet | Build the `protoc` preset first |
| `The game stopped because of an error` | `abort()`, a trap of WebAssembly or an uncaught error of JavaScript, which end the game while the last picture stays | Read the console of the browser, then reload |
| `The game couldn't be loaded` | A file of the page didn't arrive, or the start failed | Check that the script, the module and the data are beside the page |
| `The game needs WebGL 2` | The browser has it turned off, or lacks it | Turn on hardware acceleration in the settings of the browser |
| An error right after an update of the page | The browser kept a file of the build before | Serve the folder with `Cache-Control: no-cache`, as in `deploy/web-README.md`, which makes the browser ask for changes |
| A black page, and `Please compile your program with async support` | A build without `-sASYNCIFY` | Build with the preset, whose link options have it |
| `unreachable` or `invalid state` in the console after a change | A wait behind a call through a pointer, which `-sASYNCIFY_IGNORE_INDIRECT` leaves out | Poll the work with `MainLoopQueue::Start` ([Frames](#frames)) |
| The browser ran out of graphics memory | It took the WebGL context back | Reload the page, which starts with lower graphics |
| `invalid version directive` for a shader | A shader loaded without `LoadGlsl` | Load it through `LoadGlsl` |
| The page doesn't load the client's files | It was opened as a file | Serve the folder, as above |
| `couldn't reach the gateway` on the login screen | The gateway is down, or the address is wrong | `docker compose up -d gateway`, and check the Server field |
| `A gateway's address starts with ws:// or wss://` | The Server field holds a desktop server address | Type the gateway's, such as `ws://192.168.1.20:8090` |
| The gateway log says it refused a page | An unknown path, or a world host and port Consul doesn't list | Check the world list's address |
| The game fills a quarter of the canvas, or is blurry on a dense screen | raylib or rlImGui without the `web-density` patches of `tools/patches/` | Delete `build-web/_deps/raylib-*` and `build-web/_deps/rlimgui-*`, then configure again |
| Tall spindles stand by each person | raylib without `tools/patches/raylib-webgl-bone-matrices.patch` | Delete `build-web/_deps/raylib-*` and configure again, which fetches and patches raylib |
