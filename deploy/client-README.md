# nanoMMO's client for Linux

This is the client of nanoMMO, built on Ubuntu 24.04 for a Linux desktop on the processor the name
ends with. It runs on Ubuntu 24.04 and newer, and on other Linux systems with glibc 2.38 or newer,
such as Debian 13.

It takes OpenGL, X11 and OpenSSL 3 from the system, which a desktop has already, and on a system
that lacks them, Ubuntu installs them with this command.

```bash
sudo apt install libgl1 libopengl0 libx11-6 libssl3t64
```

From this folder, `./nanommo_client` opens the login screen, whose Server row starts at our server,
`nanommo-live.nenuadrian.com`. It takes the address of other servers, such as `192.168.1.20`, or
`play.example.com:7800` with a port other than 7778. Play
offline, or `./nanommo_client --offline`, plays the Meadows, a world the client holds alone, which
starts afresh when you open it again.

The first login at another address shows the SHA-256 fingerprint of the authority that signed the
servers' certificate. Their owner reads the same fingerprint at the end of `docker compose logs
certificates`, or of what `scripts/certificates.sh` prints, and Trust keeps the authority once the
two match, in `authorities/` beside the settings. A server whose certificate comes from another
authority later is refused, and the login screen shows the fingerprint trusted beside the new one,
with Trust for the new one once the owner says it's theirs.

| Path | What it holds |
|---|---|
| `nanommo_client` | The game |
| `content/`, `fonts/`, `po/`, `music/` | What the worlds hold, the fonts, the translations and the songs |
| `authorities/` | The certificate that our server is checked with |

The settings go to `~/.config/nanommo`, or to `nanommo` in `XDG_CONFIG_HOME`, with the last address
a login succeeded at, which the Server row starts with. The
weather's sound effects are licensed and stay out of the download, which makes the weather's sounds
from numbers.
