# The website

`web/` is the game's website, a [Laravel](https://laravel.com) app with player rankings by experience
and account creation, login and logout. It shares the servers' MySQL tables, which makes an account
from the website log into the game and the other way round. It hashes passwords with Argon2id using
the login server's settings (`web/config/hashing.php`), which lets each read the other's hashes, and
keeps its sessions in Redis.

It runs in Docker on [FrankenPHP](https://frankenphp.dev), a web server with PHP built in. This builds
and starts it, on http://localhost:8080.

```bash
docker compose up -d --build web
```

[Pico CSS](https://picocss.com), from a CDN, styles the plain HTML, which leaves the site without CSS
of its own or an npm build.

- The rankings list the hundred players with the most experience, from accounts that have played. The
  saver refreshes them at five-second intervals.
- `/reports` lists the hundred newest of the players' reports (see [Reports](gameplay.md#reports)),
  with a button that marks one handled. It's for an account logged in with `admin` set (V20), which
  the `admin` gate in `AppServiceProvider` checks, and the nav shows it a Reports link. An admin is
  set in MySQL, with `UPDATE accounts SET admin = TRUE WHERE username = 'alice'`.
- An address gets ten tries a minute at creating an account or logging in, since a try hashes a
  password, which takes 64 MiB and tens of milliseconds.
- The tables come from the Flyway migrations in `db/` (see [Migrations](saving.md#migrations)), and
  the website has none of its own, which keeps the tables described in one place.
- `APP_KEY` in `compose.yaml` encrypts the website's cookies and, like the MySQL password beside it,
  is for your own machine. On a server, `scripts/deploy.sh` makes a new one (see
  [Deployment](deployment.md)). To make one yourself, run
  `docker compose run --rm --no-deps web php artisan key:generate --show`, and keep it out of git.

The website's tests and Pint, Laravel's formatter, which fails on code it would change, run in Docker.

```bash
docker build --target test web
```
