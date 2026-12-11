# nanoMMO's client for Linux

This is the client of nanoMMO, built on Ubuntu 24.04 for a Linux desktop on the processor its name
ends with. It runs on Ubuntu 24.04 and newer, and on other Linux systems with glibc 2.38 or newer,
such as Debian 13.

It takes OpenGL, X11 and OpenSSL 3 from the system, which a desktop has already, and on a system
that lacks them, Ubuntu installs them with this command.

```bash
sudo apt install libgl1 libx11-6 libssl3t64
```

From this folder, `./nanommo_client` opens the login screen, whose Server row takes the address of
the servers, such as `192.168.1.20`, or `play.example.com:7800` with a port other than 7778. Play
offline, or `./nanommo_client --offline`, plays the Meadows, a world the client holds alone, which
starts afresh when you open it again.

The first login at an address shows the SHA-256 fingerprint of the authority that signed the
servers' certificate. Its owner reads the same fingerprint at the end of `docker compose logs
certificates`, or of what `scripts/certificates.sh` prints, and Trust keeps the authority once the
two match, in `authorities/` beside the settings. A server whose certificate comes from another
authority later is refused, and the login screen shows the fingerprint trusted beside the new one,
with Trust for the new one once its owner says it's theirs.

| Path | What it holds |
|---|---|
| `nanommo_client` | The game |
| `content/`, `fonts/`, `po/` | What the worlds hold, the fonts and the translations |
| `monsters/`, `weapons/`, `trees/` | The figures it draws |

The settings go to `~/.config/nanommo`, or to `nanommo` in `XDG_CONFIG_HOME`, with the last address
a login succeeded at, which the Server row starts with. The music and the
weather's recordings are licensed, which leaves the download silent where they'd play, with the
weather's sounds made from numbers, and the client says at the start that it couldn't load the
music.
