# nanoMMO's client for Linux

This is the client of nanoMMO, built on Ubuntu 24.04 for a Linux desktop on the processor its name
ends with. It runs on Ubuntu 24.04 and newer, and on other Linux systems with glibc 2.38 or newer,
such as Debian 13.

It takes OpenGL, X11 and OpenSSL 3 from the system, which a desktop has already, and on a system
that lacks them, Ubuntu installs them with this command.

```bash
sudo apt install libgl1 libx11-6 libssl3t64
```

From this folder, `./nanommo_client --offline` plays the Meadows, a world the client holds alone,
which starts afresh when you open it again.

| Path | What it holds |
|---|---|
| `nanommo_client` | The game |
| `content/`, `fonts/`, `po/` | What the worlds hold, the fonts and the translations |
| `monsters/`, `weapons/`, `trees/` | The figures it draws |

The settings go to `~/.config/nanommo`, or to `nanommo` in `XDG_CONFIG_HOME`. The music and the
weather's recordings are licensed, which leaves the download silent where they'd play, with the
weather's sounds made from numbers, and the client says at the start that it couldn't load the
music.
