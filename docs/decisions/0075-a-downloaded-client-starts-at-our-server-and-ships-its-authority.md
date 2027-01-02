# 75. A downloaded client starts at our server and ships the server's authority

## Status

Accepted

## Context

A downloaded client started the Server field at `localhost`
([0063](0063-a-downloaded-client-asks-for-its-server-and-trusts-a-servers-authority-once-its-player-has-compared-its-fingerprint.md)),
where a player who downloads the game runs no servers. They had to find the address of the live server, type it,
and compare a fingerprint that the docs and the website don't show. The browser client already goes to that server, at
`nanommo-live.nenuadrian.com` ([0032](0032-the-browser-reaches-the-servers-through-a-gateway.md)).

## Decision

- **The address is a setting of the build.** `NANOMMO_SERVER` in `client/CMakeLists.txt` is where the Server
  field starts. It is `nanommo-live.nenuadrian.com` with `NANOMMO_PACKAGE`, the emulator's computer on Android and
  `localhost` in a build from source. A host on the command line and the last address that worked come first, as
  before.
- **The client ships the authority of that server.** `client/assets/authorities/` holds the public certificate as
  `server-<host>_<port>.pem`, the name that a trusted authority has beside the settings. It counts for that one
  address, and the first login there goes ahead without a question.
- **What the player chose comes first.** `AuthorityFor` takes the authority saved for the address, then
  `NANOMMO_TLS_CA`, then the shipped one, then `tls/ca.crt` in a build from source.
- **A changed authority is asked about.** A certificate from an authority other than the shipped one opens the panel
  with both fingerprints, as it does for one that the player trusted.

## Alternatives considered

- An authority that browsers trust, read from the store of the system. The website and the page use Let's Encrypt,
  while the login and world servers sign with our authority, and OpenSSL reads the stores of Windows and macOS
  through code that differs per system.
- The fingerprint on the website, for the player to compare. It keeps the question at the first login, which most
  players would answer without comparing.
- The address without the authority. The first login would show a fingerprint for a server that the client chose.

## Consequences

- The first login of a downloaded client is protected from a server in between, since the authority comes with the
  download.
- The certificate of the live servers has to name `nanommo-live.nenuadrian.com`, which `scripts/certificates.sh`
  adds. A client refuses a certificate without the name.
- An authority made anew on the live server shows the players the panel for a changed one until a release ships the
  new certificate. The present one ends on 21 December 2036.
- A fork that releases clients sets `NANOMMO_SERVER`, or the players start at our server.
