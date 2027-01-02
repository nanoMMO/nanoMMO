# Deployment

The game runs on a Linux server with Docker and Docker Compose, such as a VPS, from
`compose.prod.yaml` on top of `compose.yaml`. On the server, `.env` sets
`COMPOSE_FILE=compose.yaml:compose.prod.yaml`, which makes each `docker compose` command there read
both.

| Exposure | Services |
|---|---|
| Internet | Login server on TCP 7778, worlds on 7777 and 7787, their Campus Martius on 7779 and 7789, their next instances on 7877 and 7887 (all TCP and UDP), the gateway on 8090 (see [In a browser](#in-a-browser)), the website on 8080 |
| Server's localhost | Prometheus, Grafana, Loki, Tempo, Pyroscope, Alertmanager, Mailpit, ClickHouse, Consul |
| Compose's network | MySQL, Redis, the storyteller, the worlds' metrics |

- Docker publishes ports past a firewall such as ufw, which leaves the Compose file as the one place
  that keeps a port off the internet.
- The localhost services are reached through SSH, with
  `ssh -L 3000:localhost:3000 -L 9090:localhost:9090 -L 9093:localhost:9093 -L 8025:localhost:8025 -L 8500:localhost:8500 debian@203.0.113.7`
  and then http://localhost:3000, where Grafana reaches Loki and Tempo on Compose's network.
- `.env` on the server holds MySQL's password and the website's `APP_KEY`, both random, which
  `scripts/deploy.sh` makes on the first deploy, readable by the deploying user alone. Git and the
  Docker builds leave `.env` out. It also holds `NANOMMO_PUBLIC_HOST`, which `scripts/deploy.sh` adds
  from the address it deploys to when missing.
- Services restart after a crash or a reboot (`restart: unless-stopped`).

The certificates come from your authority, made on your machine with the server's address
on them. `scripts/deploy.sh` sends the servers their certificate and key, the authority's key stays
with you, and the clients and bots trust the authority's certificate.

```bash
scripts/certificates.sh tls/vps 203.0.113.7             # once
scripts/deploy.sh debian@203.0.113.7 tls/vps            # this commit, or name one: ... tls/vps ep019/end
NANOMMO_TLS_CA=tls/vps/ca.crt ./build/bin/nanommo_client 203.0.113.7
```

A downloaded client takes the address in the Server field and trusts the authority once the player has
compared the fingerprint it shows with the one `scripts/certificates.sh` printed
([decision 63](decisions/0063-a-downloaded-client-asks-for-its-server-and-trusts-a-servers-authority-once-its-player-has-compared-its-fingerprint.md)).

`scripts/deploy.sh` sends the commit with `git archive`, which spares the server git and repository
access, with the certificates added under `tls/`, over one SSH connection, since ufw's `limit` on SSH
refuses a sixth connection within 30 seconds. The server unpacks it into `nanommo.next` and
`scripts/release.sh` there starts it.

- `scripts/release.sh` keeps `.env` and builds the images first, with the tests as part of the build,
  which leaves the running release in place when a build or test fails.
- On success the previous release moves into `nanommo.previous`, the new one into `nanommo`, and
  `docker compose up -d --wait --force-recreate` recreates the containers from the new folder, as a
  running container keeps the folder it started from.
- It starts a release unpacked into `nanommo.next` beside `nanommo` from whatever put it there, which
  lets something on the server deploy too. A release without certificates keeps the running ones.
- The first release on a server comes from `scripts/deploy.sh`, which passes the server's address, and
  `scripts/release.sh` makes `.env` for it.
- The worlds restart through `scripts/handover.sh` (see
  [Deploying without downtime](#deploying-without-downtime)), which keeps their players playing.
- The images build on the server from source, protobuf included, in about fifteen minutes on 2 vCPUs
  the first time. After that Docker keeps ccache's cache mount (see
  [Checking the code](checks.md#checking-the-code)) and a deploy compiles what changed.

This goes back to the previous release, which builds the images again.

```bash
ssh debian@203.0.113.7 'rm -rf nanommo && mv nanommo.previous nanommo && cd nanommo && docker compose up -d --build --wait --force-recreate'
```

The volumes, with the accounts and players, belong to the Compose project, not to a release, and
survive deploys, and Flyway runs new migrations before the servers start. Going back leaves the
database as the newer release left it, since Flyway skips migrations it doesn't know, which means a
migration has to keep the release before it working. New certificates need the servers restarted, with
`ssh debian@203.0.113.7 'cd nanommo && docker compose restart login server frost'`.

The benchmark runs on the server with the bots there, which use the authority's certificate that
`scripts/deploy.sh` sends. It needs `jq` (`sudo apt install jq`) and `curl`, which Debian has.

```bash
ssh debian@203.0.113.7 'cd nanommo && tools/bench/load.sh 100 10' > tools/bench/results/vps.json
```

On a VPS with 2 vCPUs, shared between the bots and the servers, the game server keeps up 20 ticks a
second up to about 700 players (see [What each player gets](networking.md#what-each-player-gets)).

## Deploying without downtime

Restarting a world sends the players to the login screen, which a deploy would do. A world hands the
players over to the next instance instead.

<!-- diagram: handover -->

- The next instance starts beside it on a separate port and registers with Consul as the world's newest
  instance, which the login server lists.
- On `SIGTERM` a world leaves Consul and asks it for the world's newest instance, now the next one. If
  there is one and the world has players, it stops ticking and taking players, saves each into Redis
  for the next instance to load, hands each lease to the next instance, which turns away a player
  whose lease another instance holds (see [One instance at a time](saving.md#one-instance-at-a-time)),
  and sends each client a `Move` with the next instance's host and port and a token to say hello
  with. Tokens are one-time and the hello token is spent, which makes the world issue one per move, in
  Redis like the login server's. It then waits up to ten seconds for the clients to leave and stops.
- Without a next instance a world stops as before.
- The client connects to the next instance on another thread when it gets the `Move`, covers the
  world with the loading screen until the next instance sends one, then switches and closes the old
  connection, which lets the old instance stop (see
  [The loading screen](interface.md#the-loading-screen)). A next instance it can't reach, or one that
  drops it before sending the world, takes the player to the login screen under a panel saying the
  connection was lost.

In Compose each world has a next instance in the `next` profile, `server-next` on 7877 and
`frost-next` on 7887, which `docker compose up` leaves out. On Compose's network a next instance also
answers to the world's name, giving `server` two addresses while both run. A world's health check asks
Consul for that instance, which makes it healthy once Consul lists it, and `docker compose up --wait`
waits for that.

`scripts/handover.sh` restarts a world from the newest image while the players play on.

- It starts the next instance and waits until it is healthy, since a world hands over to the newest
  instance in Consul and one that stopped before the next had registered would send the players to
  the login screen.
- It stops the world, which hands the players over, starts the world again and waits for it, and stops
  the next instance, which hands them back.
- The world ends up on the usual port with the next instance stopped, because two instances of a world
  both taking players would split them.
- Leases name the instance by port, which makes the restarted world a new instance under the same
  name that takes over the handed-back leases.
- Alloy gives the next instances' log lines a level like the worlds', and the dashboard's log panels
  include them.

```bash
docker compose --profile next build
scripts/handover.sh server
```

Bots follow a move as clients do. A bot whose world hands it over closes the connection, and a new one
with the same number says hello to the next instance with the move's token. The bots play against a single
machine, which lets a bot keep the host and take the move's port. In Compose `server` names both
instances while both run, and asio's connect tries each address of a name, which reaches the one on
the move's port. Each swarm serves the count of connected bots as `nanommo_bots_connected`, where a handover
shows as a dip of a second at most, and the dashboard adds a world's players up across the
instances.

`scripts/deploy.sh` restarts everything else as before and each world through `scripts/handover.sh`.
Compose gives a world 15 seconds to stop before killing it, which covers the handover's ten. On a
server Compose publishes the next instances' ports like the worlds', TCP and UDP, which opens them to
the internet too.

## Campus Martius

Each world's Campus Martius is a separate service, `campus` for Ember on 7779 and `frost-campus` for
Frost on 7789, both the world's server with `NANOMMO_CAMPUS=1`, which `docker compose up` starts with
the rest ([Worlds](worlds.md#campus-martius)). It is open on the hours in the content, daily at
19:00 UTC with lobbies until 19:30 and the fight until 20:00. An admin on the machine the stack runs
on can open it for a number of minutes of fighting from now, without lobbies, or end that, and a
game master's `/battle 5 10` opens it with lobbies too ([Game masters](game-masters.md)).

```bash
scripts/campus.sh Ember 10    # open for ten minutes
scripts/campus.sh Ember 0     # back to the hours in the content
docker compose logs campus    # "Campus Martius is open until 19:40 UTC"
```

- The call is the Redis key `campus:Ember`, holding the end time in seconds since the epoch, and
  after a space the second the fight starts for a call with lobbies, which Redis expires as the call
  ends. Whoever can reach the servers' Redis can open it, as they can change
  the rest of Redis.
- The script takes the local clock, which has to match the servers'.
- A call can open it or extend it, while the hours stay as they are, and can't close it during them.
- Consul's UI shows each Campus Martius as `Ember-7779`, with `campus`, `closes` and `fights` in the
  Meta.

A deploy restarts each Campus Martius with everything else, before the worlds' handovers. That ends
the battle, since stopping it hands the players to their world by their herald as a close does, and
the kills are lost. A world's handover leaves Campus Martius alone. On a server Compose publishes
the Campus Martius ports as the worlds', TCP and UDP.

## Deploying on push

A runner on the server deploys each push to `main` once CI passes. It is GitHub Actions' self-hosted
runner, which connects out to GitHub and waits for jobs with the labels `self-hosted` and `nanommo`,
leaving the server's ports closed. The image in `tools/runner/` is GitHub's runner image plus
Docker Compose, and it reaches the server's Docker through the socket, owned by the server's `docker`
group, whose number `tools/runner/start.sh` passes to the container, which lacks the group.

The runner lives in a separate Compose project, `nanommo-runner`, which keeps a deploy that recreates
the game's containers away from the runner it runs on. On first start it registers with the repository
using a registration token that lasts an hour, and the container keeps the registration through
restarts and reboots. This starts it on a server the game runs on.

```bash
token=$(gh api -X POST repos/nanoMMO/nanoMMO/actions/runners/registration-token --jq .token)
ssh debian@203.0.113.7 "nanommo/tools/runner/start.sh https://github.com/nanoMMO/nanoMMO $token"
```

The repository settings list it under Actions, Runners. A change to the image or to
`tools/runner/compose.yaml` makes a new container, which registers again with a new token by the same
two commands. CI builds the runner image too.

The `deploy` job in `.github/workflows/ci.yml` runs on it for a push to `main` once the build,
clang-tidy, the sanitizers and the fuzzers pass. A job waits a day for a runner with matching labels, which
is why it runs in a repository whose `NANOMMO_DEPLOY` variable is `true`, leaving out forks without a
runner. This sets it.

```bash
gh variable set NANOMMO_DEPLOY --body true --repo nanoMMO/nanoMMO
```

The job unpacks the commit into `nanommo.next` as `scripts/deploy.sh` does and starts it with
`scripts/release.sh`, which keeps the running release's `.env` and certificates.

- The releases sit in the deploying user's home folder, not the runner container's. The runner mounts
  the home folder of the user who started it, which the job finds in `NANOMMO_HOME`.
- It is mounted at the same path as on the server, because Compose hands the server's Docker the paths
  of a container's mounts, such as Flyway's `./db`, relative to the folder Compose runs in, and Docker
  resolves them on the server.
- The runner works as that user, which lets it write there and leaves the files replaceable by
  `scripts/deploy.sh`. The container may lack a home folder for that user, which makes the runner's
  folder their home, where Docker and git keep their settings.
- Deploys run one at a time. A push during a deploy waits, and a newer push replaces one that is
  waiting, which deploys the newest commit without stopping a deploy halfway.

The runner can do on the server what Docker can, which is what root can, and runs our deploy alone.
The repository is public, and a pull request from a fork runs the workflow as the pull request has it,
which could add a job and send it to the runner by the labels, and is why GitHub recommends
self-hosted runners for private repositories. Before each job the runner therefore runs
`tools/runner/job-started.sh` from the image, out of reach of pull requests. It refuses jobs other
than pushes to `main`, and a refused job fails before the first step, which limits the runner to
people who can push to `main` and could change the game anyway. The repository settings, under
Actions, General, also hold workflows from forks for our approval ("Require approval for all external
contributors"), which lets us read a pull request before the code in it runs.

```bash
GITHUB_EVENT_NAME=pull_request GITHUB_REF=refs/pull/7/merge tools/runner/job-started.sh   # refused
GITHUB_EVENT_NAME=push GITHUB_REF=refs/heads/main tools/runner/job-started.sh             # taken
```

## From a release

A GitHub release runs on a Linux machine with Docker and Docker Compose from the release images, without the
repository or a build. The files include `compose.yaml` and `env.example`
([GitHub releases](releases.md#github-releases)), and `env.example` becomes `.env` beside the Compose
file.

```bash
mkdir nanommo && cd nanommo
curl -fLO https://github.com/nanoMMO/nanoMMO/releases/download/v0.116.0/compose.yaml
curl -fLO https://github.com/nanoMMO/nanoMMO/releases/download/v0.116.0/env.example
cp env.example .env
```

`.env` names the release and the images as `NANOMMO_VERSION` and `NANOMMO_IMAGES`, which the release's
`env.example` already holds, plus two settings that you fill in and Compose requires.

| Setting | What it is |
|---|---|
| `NANOMMO_PUBLIC_HOST` | The address players reach the machine at, such as `203.0.113.7`, which goes on the servers' certificate, and which the worlds hand to players |
| `NANOMMO_MYSQL_PASSWORD` | The game's password for MySQL, such as one from `openssl rand -hex 16` |

Two more settings are optional.

| Setting | What it is |
|---|---|
| `NANOMMO_GATEWAY_BIND` | The address the gateway listens on, all of them by default. The port has no TLS, and `127.0.0.1` keeps it to the machine when a reverse proxy with HTTPS stands in front of it ([The release zip](web.md#the-release-zip)) |
| `NANOMMO_GAME_MASTERS` | The characters with the commands of a [game master](game-masters.md), by name, with commas between them |

```bash
docker compose up -d --wait
```

Compose starts MySQL, Redis and Consul, migrates the database and makes the certificates, then starts
the login server, Ember and Frost with their Campus Martius, the saver and the gateway, all restarting
after a crash or a reboot. Players reach the login server on TCP 7778, the worlds on 7777 and 7787 and
their Campus Martius on 7779 and 7789 over TCP and UDP, and browser pages reach the gateway on 8090.
MySQL, Redis and Consul stay on Compose's network.

The `certificates` service makes an authority for the stack and a server certificate signed for
`NANOMMO_PUBLIC_HOST` in the `tls` volume, since a client checks that the certificate names the
address it dialled. A changed `NANOMMO_PUBLIC_HOST` gets a new certificate from the same authority at
the next start. `docker compose run --rm --no-deps certificates /tls play.example.com` adds a second name, such
as a domain beside the address, which the login server sends after a restart. The service log ends with the authority's SHA-256 fingerprint, which a client of the
release's version shows at the first login to `NANOMMO_PUBLIC_HOST`, and the player trusts the servers
once the two match
([decision 63](decisions/0063-a-downloaded-client-asks-for-its-server-and-trusts-a-servers-authority-once-its-player-has-compared-its-fingerprint.md)).

```bash
docker compose logs certificates
```

A careful player can install the authority's certificate in place of the comparison. The owner copies
it out of the volume with `docker compose cp`, and the player puts it in the client's authorities
folder beside the settings, named for the address, which the client then trusts for that address
without asking.

```bash
docker compose cp certificates:/tls/ca.crt nanommo-ca.crt
```

```bash
mkdir -p ~/.config/nanommo/authorities
cp nanommo-ca.crt ~/.config/nanommo/authorities/server-203.0.113.7_7778.pem
```

A stack made from scratch, as after `docker compose down -v`, has a new authority, which a client that
trusted the old one refuses, showing the trusted fingerprint beside the new one, until the player
compares and trusts the new one.

The storyteller, the website, ClickHouse with the recorder, and the monitoring stay in the
repository's `compose.yaml`, as the storyteller downloads a model and the rest are tools for whoever
runs the game. NPCs tell stories once `NANOMMO_STORYTELLER_HOST` in `.env` names a storyteller on the
same Docker network ([Turning it on](ai/storyteller.md#turning-it-on)).

A newer release runs once `.env` names the version, with the new `compose.yaml` replacing the old one. The
volumes keep the accounts and players, and migrations run before the servers start. The worlds
restart too, which sends their players to the login screen, since this file has no next instances.

```bash
docker compose pull && docker compose up -d --wait
```

## In a browser

The client runs in a page too ([The client in a browser](web.md)). The `web` preset builds it into a
few static files that a web server serves as they are, which is all a page needs offline. Online, a
page reaches the servers through the gateway, which a deploy starts with the rest, on port 8090 over
`ws://`. A page served over HTTPS may open `wss://` alone, with a certificate the browser trusts, which
your authority's isn't. The gateway therefore needs a reverse proxy with a public certificate in
front of it, such as Caddy, taking `wss://` on port 443 and passing it to 8090, and the page is built
for the proxy ([Online, through the gateway](web.md#online-through-the-gateway)) or names it in the
address as `?gateway=wss://` and the host. A deploy serves neither the page nor the
proxy.
