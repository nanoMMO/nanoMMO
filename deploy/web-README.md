# nanoMMO's client for a browser

This is the client of nanoMMO for a browser, built with Emscripten 7.0.0, which draws with WebGL 2
in a browser on a computer or on a phone.

For players across the Internet, the folder goes behind HTTPS, with a reverse proxy that holds a
certificate the browser trusts, such as Caddy with one from Let's Encrypt. The proxy serves the
folder and passes the page's WebSockets, at `/login` and under `/world/`, on to the gateway, which
keeps the players' passwords private on their way there, as `docs/web.md` in the repository
describes. From `https://play.example.com/`, `index.html` opens the game with the gateway at
`wss://play.example.com`, the page's host and port. With the folder in `/srv/nanommo-web` and
the gateway on the same machine, Caddy does it with this Caddyfile.

```
play.example.com {
	root * /srv/nanommo-web
	@gateway path /login /world/*
	reverse_proxy @gateway localhost:8090
	header Cache-Control no-cache
	file_server
}
```

With `no-cache` a browser asks for changes before it uses a file it has kept. Without it, a browser can
start a new version with a file of the version before, for hours after an update.

On a LAN, Python's web server can serve the folder, since a browser loads a page's files from a
web server and won't load them for a page opened as a file.

```bash
python3 -m http.server 8000
```

On the machine that runs the servers, `http://<the machine's address>:8000` opens `index.html`, which opens
the game with the gateway at port 8090 of the same address, where the release's `compose.yaml`
runs it, and the login screen's Server row starts with it. That address is `ws://`, which carries
the login, password included, as plain text, and the login screen says so while the gateway is on
another machine. A gateway elsewhere goes in the row, or in the address, as
`nanommo_client.html?gateway=ws://192.168.1.20:8090`. `nanommo_client.html` opened without a
gateway starts with nanoMMO's server. Play offline on the login screen, or `?offline=1` in the
address, plays the Meadows, a world the page holds alone.

| Path | What it holds |
|---|---|
| `index.html` | Opens the game with the gateway on the machine it comes from |
| `nanommo_client.html` | The page, with the game's canvas |
| `nanommo_client.js`, `nanommo_client.wasm` | The game, as JavaScript and WebAssembly |
| `nanommo_client.data` | The files the game reads, with the content, fonts, translations and figures |
| `music/` | The songs, which the page downloads one at a time during the game |

The page leaves out the weather's sound effects, which are licensed, and makes the weather's sounds
from numbers.
