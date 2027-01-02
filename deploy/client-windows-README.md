# nanoMMO's client for Windows

This is the client of nanoMMO for Windows 10 and 11 on a 64-bit Intel or AMD processor, with a
graphics driver that has OpenGL 3.3. Unzip the whole folder before you start it, since the game reads
the files beside it.

The program isn't signed, which makes SmartScreen stop it the first time. More info, then Run anyway,
starts it.

`nanommo_client.exe` opens the login screen, whose Server row starts at our server,
`nanommo-live.nenuadrian.com`. It takes the address of other servers, such as `192.168.1.20`, or
`play.example.com:7800` with a port other than 7778. Play offline, or
`nanommo_client.exe --offline`, plays the Meadows, a world the client holds alone, which starts
afresh when you open it again.

The first login at another address shows the SHA-256 fingerprint of the authority that signed the
servers' certificate. Their owner reads the same fingerprint at the end of `docker compose logs
certificates`, or of what `scripts/certificates.sh` prints, and Trust keeps the authority once the
two match, in `authorities\` beside the settings. A server whose certificate comes from another
authority later is refused, and the login screen shows the fingerprint trusted beside the new one,
with Trust for the new one once the owner says it's theirs.

| Path | What it holds |
|---|---|
| `nanommo_client.exe` | The game |
| `content.pack`, `fonts\`, `images\`, `po\`, `music\` | What the worlds hold, the fonts, the pictures, the translations and the songs |
| `authorities\` | The certificate that our server is checked with |
| `*.dll` | OpenSSL and Microsoft's C++ runtime |

The settings go to `%APPDATA%\nanoMMO`, with the last address a login succeeded at, which the Server
row starts with. The weather's sound effects are licensed and stay out of the download, which makes
the weather's sounds from numbers.
