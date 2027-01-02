# Accounts, logins and TLS

<!-- diagram: login -->

| Step | Server | What happens |
|---|---|---|
| Account | `nanommo_login`, TCP 7778 | Creates accounts and checks passwords against the `accounts` table. Passwords are hashed with Argon2id through libsodium, and the database holds the hashes alone |
| Login | `nanommo_login` | Opens a Redis session, `session:<hex>`, which lasts 30 minutes after the last request (`kSessionLifetime`), and sends it with the account's characters and the worlds that are up. The client uses the session in place of the password from then on and drops the password |
| Pick | `nanommo_login` | With the session, makes and deletes characters (see [Characters](#characters)) and checks the picked one is the account's. It puts a single-use token in Redis, valid for 30 seconds (`kLifetime`), and sends it to the client |
| Enter | `nanommo_server` | Takes the token out of Redis and loads the character when it belongs to this world, with the name, looks and position from the `players` table and the newer Redis state on top |

- A client gives up on a login request after five seconds (`kLoginDeadline` in
  `common/protocol/login_client.h`), which covers connecting, the handshake and the reply once it has
  the server's address, and tells the player.
- The login server counts the requests it answers, with their duration, by outcome, on port 9467 (see
  [Reliability](reliability.md)).
- When Consul doesn't answer, the login server sends the worlds it listed in the last 30 seconds,
  since those keep playing without Consul.
- A request that logs in or makes an account with a password takes a token from two network token
  buckets, one for the address it comes from, holding 20 and refilling one each 2 s, and one for the
  account's name, holding 5 and refilling one a minute. An empty bucket answers "That's too many
  tries. Try again in a minute." and counts the refusal in `nanommo_login_limited_total` by `per`
  (see [Monitoring](monitoring.md)). A request with a session takes none, and loopback and private
  addresses skip the bucket per address, since the bots log in from the Compose network at up to
  five a second.
- A browser reaches the login server through the gateway, which has a private address. The gateway
  therefore sends a `LoginRequest` with `forwarded_for` ahead of the messages of a page, and the
  login server counts the page under that address. It takes the field from private addresses alone,
  and once, which keeps players from choosing the address they are counted under.
- A game master's `/ban` sets `accounts.banned` (V19, see [Game masters](game-masters.md)).
  The login server reads it once it knows the account, from the password or the session, and
  answers "This account is banned." without a session, which takes the client back to the login. A
  session from before the ban gets the same answer, which keeps the account from picking a character
  again after the kick.

## Logging in from the client

The client makes the calls to the servers on a separate thread, which keeps the login screen
drawing while a server takes time to answer, up to the five seconds of `kLoginDeadline`. The answers come
back to the main loop through `MainLoopQueue` (`client/platform/main_loop_queue.h`), which the loop
empties once a frame before it draws, since the login screen and the game state belong to the
main loop's thread. A queue that some threads add to and another empties later is the
[Event Queue](https://gameprogrammingpatterns.com/event-queue.html) pattern of Game Programming
Patterns, and ours holds functions to call in place of events.

| Call | Thread | What it does |
|---|---|---|
| `Servers::Create` | A separate one | Makes the servers for the address in the Server field, when the address changed or the last attempt failed |
| `LearnServerAuthority` | A separate one | Fetches the authority of a server the player hasn't met, or of one with a changed authority, for the player to compare |
| `Servers::Ask` | A separate one | Sends the login request and waits for the reply |
| `Servers::Enter` | The main loop's, behind the loading screen | Connects to the world with the token |
| `Servers::Move` | A separate one | Connects to the next instance a `Move` names (see [Deploying without downtime](deployment.md#deploying-without-downtime)) |

- `MainLoopQueue::Start` counts a call as out from when it starts until the result has run on the
  main loop, and `Run` joins the threads once none of their calls is out. As the client quits, the
  queue waits for the calls still out to return.
- The list of worlds is asked for again each 5 s while it's on screen (`kRelist` in
  `client/ui/login_screen.cc`), and the world picked stays picked as others come and go. A world with
  a character of the account in it that isn't listed is shown as offline.
- While a call is out, the login screen's buttons are off, which keeps the client to one call at a
  time. The main button reads Connecting… for that time, except while the list of worlds is asked for
  again automatically.
- An error stands under the field it's about (`LoginScreen::About`), which `AboutOf` works out from
  the English text of the server's refusal, and under the main button where it's about none of them.
  After a refused password the keyboard is in that field again, and an address that can't be reached
  opens the Server field.
- After a login, `LoginScreen::Choose` picks the step to go on with, as in the table. The client
  keeps the last address, username, world and character in the `servers` of the settings file, and
  writes the last two once the login server accepts that character.
- Escape, or Back on a phone, goes one step back (`LoginScreen::GoBack`), from a new character to the
  characters and from them to the login. While a field has the keyboard, the first press leaves the
  field.
- The browser build runs on one thread, where `Start` makes the call at once, and the answer
  reaches the login screen on the next `Run`.
- A lost connection, to the world or to the next instance of a move, brings the login screen back
  with "Lost the connection to the server." and a Continue button in place of the step, which stays as
  the player left it and comes back with Continue.
- From there the client asks for the list of worlds each 2 s (`LoginScreen::ShowLost`). Once the world is
  missing from it, or the login server doesn't answer, the screen says that the world is restarting, and the
  client goes back in with the same character as soon as the world is listed again. A world that stayed on
  the list has dropped this player alone, who goes on with Continue. This keeps two clients of one character
  from throwing each other out in turns.
- A client that can't play with the servers says so and offers the newest one, which is a reload of the page
  in a browser and the downloads elsewhere (`LoginScreen::outdated`). It tells by the `version` in
  `LoginReply`, which has to agree in major and minor, and by the content of the worlds, if none of them has
  the client's. The list goes on being asked for, and the notice goes once a world fits.

| After a login, with | The next step is |
|---|---|
| Characters in the world played last | Those characters, with the one played last picked |
| Characters in one open world | Those characters |
| Characters in several open worlds, none of them played last on this computer | The list of worlds |
| An account without characters | A new character, in the open world with the most players |
| Characters in worlds that are down, or a server without open worlds | The list of worlds, which goes on automatically once the first world is up |

## Characters

An account has up to four characters per world (`kCharactersPerWorld` in `common/protocol/limits.h`),
each a row in `players` with an id and a name other players see.

- A name is unique within a world and follows the account name rules, 3 to 16 letters, digits and
  underscores. `players` has a unique key on world and name, and character creation counts and
  inserts in one statement, which stops two concurrent requests from taking one name or the last
  slot between them.
- The login server refuses a fifth, and the client reads the same limit.
- A new character has an empty bag and gets the starting kit as it first enters the world, while the
  client preview dresses it in that kit before then.
- Deleting a character deletes the skills and bag too, and deleting an account deletes the characters in it.

A new character keeps the looks chosen for it (`LoginRequest`'s `looks`, see
[Making a character](gameplay.md#making-a-character)), written in the creating statement.

| Look | Places in | Column | From |
|---|---|---|---|
| Build | the rig's builds | `build` | V16 |
| Skin | the figures file's skins | `skin` | V16 |
| Hair color | the figures file's hair colours | `hair_color` | V16 |
| Hair | the figures file's hair styles | `hair` | V16 |
| Shape of the eyes | the figures file's `eyes` | `eyes` | V24 |
| Lines round the eyes | the figures file's `eye_lines` | `eye_lines` | V24 |
| Mouth | the figures file's `mouths` | `mouth` | V24 |

- The login server reads no content, which leaves it unable to count those lists. It keeps a place
  that fits the column, up to 255 (`Characters::kMostLook`), and refuses one past that.
- Clients wrap each place round to the length of their lists. Clients in a world share the same
  lists, since the figures and the rig are in `ClientHash` (see [Content](content.md)), which makes an
  out-of-range place draw as a real look, identical on all screens
  ([decision 44](decisions/0044-looks-are-chosen-once-and-names-show-over-whoever-is-pointed-at-or-picked.md)).
- The character listing carries each character's looks (`CharacterListing`'s `looks`) for the client
  preview.
- A character made without looks (by the bots or the red-team client), and all characters from before
  0.94.0, have NULL in all seven columns and no looks in the listing, and the character id picks how
  they look. The eyes and the mouth of characters from before V24 come from it too.
- The column `shirt` from V17 is unused, since clothes are items.
- Looks are fixed once the character is made.
- A new character's `faction` is NULL (from V18) until it swears to a faction in the world (see
  [Factions](factions.md#factions)).

The world plays a character by id, which makes the Redis key `player:<world>:<id>`, and the skills
and bag are keyed by that id (see [Saving players](saving.md)). V10 made characters from the existing
players, one per account and world, named after the account. Ember's kept their account's id, which
their looks come from, and the others' ids came after the largest account id.

The password, the session and the token travel over TLS (see [TLS](#tls)).

| Service | Host variable | Default |
|---|---|---|
| MySQL | `NANOMMO_MYSQL_HOST` | `127.0.0.1` |
| Redis | `NANOMMO_REDIS_HOST` | `127.0.0.1` |
| Consul | `NANOMMO_CONSUL_HOST` | `127.0.0.1` |

The tests that need these services skip themselves unless the variables are set. Run them with the
variables set, or all in Docker. The tests take MySQL and Redis at another port as `host:port`, such
as `127.0.0.1:13306`, for a second set of services beside one already on the default ports.

```bash
NANOMMO_MYSQL_HOST=127.0.0.1 NANOMMO_REDIS_HOST=127.0.0.1 NANOMMO_CONSUL_HOST=127.0.0.1 \
  ./build/bin/nanommo_server_tests
# Or all in Docker, next to MySQL and Redis.
docker compose run --rm tests
```

The world server test starts a server inside the test on a system-chosen port and joins players to it
over TLS with the protocol tests' certificates. It checks the players see each other until one leaves
and that a character can't play twice at once. Server and players run on the test thread, one handler
at a time, until the awaited event happens or for five seconds at most.

MySQL data lives in the `mysql` volume and Redis data in the `redis` volume, which both survive
`docker compose down`. Flyway creates and migrates the tables before other services use MySQL (see
[Migrations](saving.md#migrations)). `docker compose down -v` deletes the volumes, and with them all
accounts and players.

## TLS

All TCP traffic between clients and servers goes through TLS 1.3 with OpenSSL, through Asio's
`ssl::stream`. That covers logins on port 7778 and the game connection on port 7777, with the token,
the input and, over TCP, the world. Both ends are ours, which lets them require TLS 1.3 and refuse
older versions.

The certificates come from our certificate authority, made by `scripts/certificates.sh`.

| File | What |
|---|---|
| `tls/ca.key` | The authority's key |
| `tls/ca.crt` | The authority's certificate |
| `tls/server.key` | The servers' key |
| `tls/server.crt` | The servers' certificate, signed by the authority, for `localhost`, `127.0.0.1`, `login` and `server` (their Docker Compose names), followed by `ca.crt`, which the servers send as their chain |

The keys are ECDSA on P-256. Arguments after the folder add names to the certificate, such as a
server's domain, or the address, which goes on as an IP name. This adds a domain and an address.

```bash
scripts/certificates.sh tls play.example.com 203.0.113.7
```

- Run again, the script keeps what exists. Given a name the certificate lacks, or once it has expired,
  it signs a new server certificate with all names from the same authority, which the clients'
  `ca.crt` still trusts, and the servers use it after a restart.
- A `server.crt` from before 0.116.0 gets the authority's certificate appended, once `openssl verify`
  confirms the authority signed it.
- The script ends by printing the SHA-256 fingerprint of the authority at the end of `server.crt`,
  which players compare with the one their client shows before trusting it.
- Deleting `tls/*.crt` and `tls/*.key` makes a new authority. Git ignores them, which gives each copy
  of the repo a separate authority.
- The first argument is the folder, and the script refuses an address or a domain there, which would
  have made a folder of that name.

| Who | Trusts or loads | Default |
|---|---|---|
| Servers | certificate and key from `NANOMMO_TLS_CERTIFICATE` and `NANOMMO_TLS_KEY` | `tls/server.crt` and `tls/server.key` in the repository they were built from, or else in the folder they run in, as in Docker |
| Bots | certificates signed by the authority in `NANOMMO_TLS_CA`, checking the server's name is on the certificate, as the client does | `tls/ca.crt` |
| Client | the authority the player trusted for the server's address after comparing the fingerprint, kept in `authorities/` beside the settings, otherwise `NANOMMO_TLS_CA`, otherwise the one in the `authorities/` that the client ships ([decision 63](decisions/0063-a-downloaded-client-asks-for-its-server-and-trusts-a-servers-authority-once-its-player-has-compared-its-fingerprint.md), [decision 75](decisions/0075-a-downloaded-client-starts-at-our-server-and-ships-its-authority.md)) | `tls/ca.crt` in a developer's build |

OpenSSL checks the name, and a refused handshake gives the reason, such as a name the certificate
lacks, an authority from another copy of the repo, or an expired certificate. In Docker Compose the
`certificates` service makes them the first time, before the servers start, and the servers and bots
mount `tls/` read-only.

The authority's key alone can sign certificates the clients trust, which is why a real server's
belongs elsewhere, since the servers need `server.crt` and `server.key`, and the players' clients
need `ca.crt` or the fingerprint.

The world over UDP is unencrypted, as it holds what players see in the game. The first datagram, the
hello, carries the login token, which the game server has already taken out of Redis by then, which
makes it useless for logging in. Someone who can see your traffic could use it to redirect your world
updates, which someone in that position could also stop by dropping them.

This shows the handshake and the certificate, with the login server running.

```bash
openssl s_client -connect localhost:7778 -CAfile tls/ca.crt < /dev/null
```
