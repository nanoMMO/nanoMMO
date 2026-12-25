# The client in a browser

The client builds to WebAssembly with Emscripten and draws with WebGL 2 from the same C++. Browser
gaps sit behind a small seam, and a few settings differ. A page opens on the login screen, as the
desktop client does, and reaches the servers through the gateway. Play offline on that screen starts
a local world in the page.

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
a `file://` page from loading its neighbouring files.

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
| The Meadows, its monsters and NPCs, one player named Traveller | Other players and other lands (going through a gate tells the player so in chat) |
| Fighting, skills, levels, the bag and gold, NPC skills and quests, herald factions | Storyteller stories, guilds, trades, duels, and Campus Martius (the herald window tells the player) |
| All client drawing and sound | Saving, which makes a closed page start again |

## Online, through the gateway

A page can open WebSockets but not TCP or UDP sockets. The gateway, `nanommo_gateway` (`gateway/`,
port 8090 in Compose), accepts a page WebSocket, connects to a server over TLS as a desktop client
does, and relays game messages unchanged both ways, which leaves the servers as they are.

| The page opens | The gateway connects it to |
|---|---|
| `/login` | The login server, at `NANOMMO_LOGIN_HOST`, port 7778 |
| `/world/<host>/<port>` | The world Consul lists at that host and port (as the login server lists them), at its address on Consul's network, certificate checked against the host name |

- Other paths, and worlds Consul doesn't list, are refused, which confines the gateway to our
  servers.
- It polls Consul for worlds once a second on its own thread, and after ten seconds without an
  answer it refuses all worlds.
- World messages share the WebSocket, since a page has no UDP.
- Behind a reverse proxy the address of a page is the last one in `X-Forwarded-For`, which the
  gateway takes from private addresses alone. It tells the login server, which limits logins per
  address ([Accounts](accounts.md)).
- A page silent for a minute, or reading too slowly, is dropped.
- The log has a line per page on open (with the target), on close (with reason and duration), and
  per refusal.

The login screen starts with the gateway the page was built for, `NANOMMO_GATEWAY` in
`client/CMakeLists.txt`, which is our server at `wss://79.72.78.254`. A build for another server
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
`wss://`, used from the next login. The browser checks a `wss://` gateway certificate against its
own authorities, and the gateway checks the servers' against ours, which keeps the desktop trust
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
the release stack gateway (`deploy/compose.yaml`), the folder plays at `http://<its address>:8000`.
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
| Drawing | OpenGL 3.3, GLSL 3.30 | WebGL 2, GLSL ES 3.00, with `LoadGlsl` adding each shader's version line and precisions |
| The frame | Our loop, raylib waiting in `WindowShouldClose` | Asyncify turns that wait into a yield to the browser, which draws the page |
| Files | Beside the program | Fonts, translations and models preloaded into the page file system at the same paths, with the content sealed in `/content.pack` ([The content pack](content.md#the-content-pack)) |
| A texture read back | In its own format | As RGBA bytes, the sole WebGL 2 pixel read (`FBO_READ_TEXTURE_AS_RGBA`) |
| Bone matrices | Transposed by OpenGL, with its flag | Transposed on the CPU by our raylib patch, as raylib 6.2 does for one matrix there but not for an array |
| The music | Read from `music/` beside the program | The same songs, downloaded from `music/` beside the page as each is picked ([Music](sound.md#music)) |
| Weather sound effects | Rain, fire, gust and teleport in `client/assets/sounds`, when present | Left out for the same reason, with the sounds synthesised as anywhere without the files |
| The violin in the town square and the lute in the castle | Synthesized on a separate thread at startup ([The violin](sound.md#the-violin), [The lute](sound.md#the-lute)) | Silent, as the page has one thread |

The protocol's login and TLS code, the servers, the bots and the tools are left out of the web
build.

## When something goes wrong

| You see | Why | Do |
|---|---|---|
| `This build runs protoc from NANOMMO_HOST_PROTOC` | `build-protoc` has no `protoc` yet | Build the `protoc` preset first |
| A black page, and `Please compile your program with async support` | A build without `-sASYNCIFY` | Build with the preset, whose link options have it |
| `invalid version directive` for a shader | A shader loaded without `LoadGlsl` | Load it through `LoadGlsl` |
| The page doesn't load the client's files | It was opened as a file | Serve the folder, as above |
| `couldn't reach the gateway` on the login screen | The gateway is down, or the address is wrong | `docker compose up -d gateway`, and check the Server field |
| `A gateway's address starts with ws:// or wss://` | The Server field holds a desktop server address | Type the gateway's, such as `ws://192.168.1.20:8090` |
| The gateway log says it refused a page | An unknown path, or a world host and port Consul doesn't list | Check the world list's address |
| Tall spindles stand by each person | raylib without `tools/patches/raylib-webgl-bone-matrices.patch` | Delete `build-web/_deps/raylib-*` and configure again, which fetches and patches raylib |
