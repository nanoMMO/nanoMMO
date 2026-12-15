# 63. A downloaded client asks for its server, and trusts a server's authority once its player has compared its fingerprint

## Status

Accepted

## Context

[0014](0014-tls-with-an-authority-of-our-own.md) has the clients trust our own authority and no
other, from `tls/ca.crt` in the repository they were built from, or from the file
`NANOMMO_TLS_CA` names, and the client took its server's host from the command line. Episode 116
makes the client a download, built on Ubuntu 24.04, and there it fails both ways. Unpacked, it
stopped before its window opened, on `/src/tls/ca.crt`, the folder of the Docker build that made
it, and a server run from a release ([0062](0062-a-version-tag-builds-the-release-on-github-actions-with-the-servers-as-images-for-amd64-and-arm64.md))
makes an authority of its own the first time it starts, which no download can carry.

## Decision

- **The player types the server.** The login screen has a Server row above the name, which takes
  `host` or `host:port`, as an IPv4 address or a name (`client/net/server_address.h`), with 7778 when
  it gives no port. It starts with the host the command line gave, or Android's intent before a
  login has succeeded, since another app can start the game with one, then the last address a login
  succeeded at, which the settings keep, then `localhost`, or 10.0.2.2 on Android's emulator. The client makes the servers when a login first asks for them, and again for another
  address. Play offline under the login plays the client's own world, as `--offline` does.
- **The servers send their authority.** `scripts/certificates.sh` writes `server.crt` as the
  servers' certificate followed by the authority's, which the servers send as their chain, and adds
  the authority to a certificate made before once `openssl verify` says it signed it. It ends with
  the SHA-256 fingerprint of the authority at the end of `server.crt` in four lines, which `docker
  compose logs certificates` shows, and warns when `ca.crt` isn't that authority.
- **The client learns it, and the player compares it.** For an address without an authority,
  `LearnAuthority` (`protocol/tls.h`) makes a handshake that checks the server holds its
  certificate's key and closes before a login. The chain has to be two certificates, the servers',
  which names the address typed, and an authority's that signed its own and the servers', with the
  authority as the one issuer the check can find, which refuses one between them. The login screen
  shows the address and the fingerprint in the same four lines, with Cancel and Trust, and the login
  waits for the answer. The authority's name stays off the panel, as the server picks it.
- **The client keeps it.** Trust saves the authority as `authorities/server-<host>_<port>.pem`
  beside the settings, with the day (`client/net/authorities.h`), in a new file that the player alone
  can read, written to the disk before it takes the old one's place. The logins that follow and the
  worlds the login server lists check the servers with it, names and all, as they check them with
  ours. A host makes a file's name of letters, digits, dots and dashes, without a dot first, and
  `server-` before it keeps Windows' devices, such as `nul`, out. A world's host from the login
  server is checked as a typed address is, and the client refuses to check a certificate for a name
  that's empty or holds a NUL.
- **A changed authority is asked about again.** A server whose certificate comes from another
  authority than the one trusted for its address is refused, and the login screen shows the day it
  was trusted, the fingerprint trusted and the one sent now, with Cancel and Trust. Trust puts the
  new one in the old one's place in one rename, while Cancel, or a handshake that fails, leaves the
  old one where it is. A saved file that holds no certificate gets the same panel.
- **What the player trusted comes first.** The authority saved for the address, then the one in
  `NANOMMO_TLS_CA`, which the login screen names while it's set, then the question. A developer's
  build also finds `tls/ca.crt` in the folder it runs in or in the repository it was built from,
  which a download, built with `NANOMMO_PACKAGE`, leaves alone, since that folder could have come
  from anyone. The gateway and the bots check with `NANOMMO_TLS_CA` as before.

## Alternatives considered

- A file the player copies into the authorities folder as `server-<host>_<port>.pem`, which
  [Getting started](../getting-started.md) has a second computer do. It stays for the careful
  player, and takes a copy from the server's machine to each player's, which a stranger playing on
  a friend's server is unlikely to make. `NANOMMO_TLS_CA` would cover all addresses, which suits a
  developer and the bots more than a player.
- An authority that browsers trust, such as Let's Encrypt, read from the system's store. It suits a
  server with a domain, and a server at an address on a home network can't have one.
- Trusting the server's own certificate in place of its authority. The servers' certificate is
  signed again when a name is added or it expires, which would ask the player again, where the
  authority lasts ten years.

## Consequences

- Trust on first use, as SSH does with a host's key, holds as well as the player's comparison of
  the fingerprint. A player who trusts without comparing trusts whoever answered at that address
  the first time.
- A stack whose certificates are made from scratch, as after `docker compose down -v`, has a new
  authority, and its players see the changed authority's panel, with the fingerprint they trusted
  and the new one.
- An APK packed without `tls/ca.crt` plays online, as a download does, in place of playing offline
  ([0059](0059-the-android-client-is-the-desktop-client-built-with-the-ndk-in-an-apk-made-without-gradle.md)).
- A page's TLS is the browser's, and the Server row in a page opened with a gateway holds the
  gateway's address. A gateway at `ws://` on another machine gets the login as plain text, which the
  login screen says, and `wss://` behind a reverse proxy keeps it private.
