# Bot

`nanommo_bot` runs a swarm of players in one process, without a window. They log in as bot1, bot2 and
up, creating their accounts the first time, then fight and quest over the same protocol as the client.
It serves Prometheus metrics on port 9465.

```bash
BOTS=300 RAMP=120 docker compose up -d bots
```

Outside Docker, it reads the certificate authority from `tls/ca.crt` (`NANOMMO_TLS_CA`) and the content
from `data` (`NANOMMO_CONTENT`). `NANOMMO_BOT_PASSWORD` is the password of the bots' accounts. The one
in the code is public, and a server on the internet needs another, above all when the keeper of a town is
a game master.

```bash
cmake --preset release && cmake --build --preset release --target nanommo_bot
./build/bin/nanommo_bot localhost localhost 100 10
```

| Argument | Default | Meaning |
|---|---|---|
| 1 | `localhost` | Login server |
| 2 | `localhost` | Game server |
| 3 | 100 | Number of bots |
| 4 | 10 | Seconds to spread their logins over |
| 5 | 1 | Number of the first bot, for several swarms on one server |
| 6 | `udp` | Transport of the worlds, `udp` or `tcp` |
| 7 | | `war` for a guild war, `campus` for Campus Martius, or `town` for named bots round the town |
| 8 | | File of names, for `town` |

`nanommo_bot_tests` has the tests. [Monitoring](../../docs/monitoring.md) describes how the bots behave
in each mode.
