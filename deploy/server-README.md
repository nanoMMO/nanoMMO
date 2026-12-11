# nanoMMO's servers

These are the programs of nanoMMO's servers, built on Ubuntu 26.04 for a Linux machine that runs
them without Docker. The release's `compose.yaml` runs the same programs from its images, with
MySQL, Redis and Consul beside them, which is the easier way to run a server of your own.

The programs need Ubuntu 26.04's libraries, or those of a Linux as new, with `openssl` for the
certificates, and a MySQL, a Redis and a Consul of yours, which they look for at 127.0.0.1 unless
`NANOMMO_MYSQL_HOST`, `NANOMMO_REDIS_HOST` and `NANOMMO_CONSUL_HOST` name another host.

```bash
sudo apt install libmysqlclient24 libsodium23 libssl3t64 openssl
```

| Path | What it holds |
|---|---|
| `bin/nanommo_login` | The login server, on TCP port 7778 |
| `bin/nanommo_server` | A world, on port 7777 over TCP and UDP, or the port given after it |
| `bin/nanommo_saver` | Writes the players that the worlds keep in Redis to MySQL |
| `bin/nanommo_gateway` | Takes browsers' pages to the servers over WebSocket, on port 8090 |
| `content/` | The game's content, which a world reads from `content` in the folder it starts in, or from `NANOMMO_CONTENT` |
| `db/` | The database's migrations, for Flyway, into a database and a user both named `nanommo` |
| `scripts/certificates.sh` | Makes an authority of your own and the servers' certificate, for the address players reach them at |

From this folder, with the address players reach the machine at in place of 203.0.113.7, and the
password of MySQL's `nanommo` user in `NANOMMO_MYSQL_PASSWORD`, the servers start with

```bash
flyway -url=jdbc:mysql://127.0.0.1:3306/nanommo -user=nanommo -password="$NANOMMO_MYSQL_PASSWORD" \
  -locations=filesystem:db migrate
scripts/certificates.sh tls 203.0.113.7
bin/nanommo_login &
NANOMMO_PUBLIC_HOST=203.0.113.7 bin/nanommo_server &
bin/nanommo_saver &
```

The servers read their certificate and key from `tls/` in the folder they start in, and
`scripts/certificates.sh` ends with the SHA-256 fingerprint of the authority that signed them. A
client at the version of these programs shows the same fingerprint at its first login, and trusts
the servers once its player has compared the two, as `docs/deployment.md` in the repository
describes.
