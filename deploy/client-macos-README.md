# nanoMMO's client for macOS

This is the client of nanoMMO for macOS 15 and newer. The download whose name ends in `arm64` is for
Macs with Apple silicon, and the one that ends in `amd64` is for Macs with an Intel processor.

The app isn't notarized by Apple, which makes macOS refuse it the first time. Open it once, then go to
System Settings, Privacy & Security, and choose Open Anyway beside the app's name. This command does the
same from a terminal, in the folder of the app.

```bash
xattr -dr com.apple.quarantine nanoMMO.app
```

`nanoMMO.app` opens the login screen, whose Server row starts at our server,
`nanommo-live.nenuadrian.com`. It takes the address of other servers, such as `192.168.1.20`, or
`play.example.com:7800` with a port other than 7778. Play offline, or
`nanoMMO.app/Contents/MacOS/nanommo_client --offline` in a terminal, plays the Meadows, a world the
client holds alone, which starts afresh when you open it again.

The first login at another address shows the SHA-256 fingerprint of the authority that signed the
servers' certificate. Their owner reads the same fingerprint at the end of `docker compose logs
certificates`, or of what `scripts/certificates.sh` prints, and Trust keeps the authority once the
two match, in `authorities/` beside the settings. A server whose certificate comes from another
authority later is refused, and the login screen shows the fingerprint trusted beside the new one,
with Trust for the new one once the owner says it's theirs.

The settings go to `~/Library/Application Support/nanoMMO`, with the last address a login succeeded
at, which the Server row starts with. The weather's sound effects are licensed and stay out of the
download, which makes the weather's sounds from numbers.
