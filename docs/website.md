# The website

`web/` is the game's website, a [Laravel](https://laravel.com) app with player rankings by experience
and account creation, login and logout. It shares the servers' MySQL tables, which makes an account
from the website log into the game and the other way round. It hashes passwords with Argon2id using
the login server's settings (`web/config/hashing.php`), which lets each read the other's hashes, and
keeps the sessions in Redis.

It runs in Docker on [FrankenPHP](https://frankenphp.dev), a web server with PHP built in. This builds
and starts it, on http://localhost:8080.

```bash
docker compose up -d --build web
```

![The shop of the website, with the item pictures of the game](screens/website.webp)

## The look

The website has the look of [the interface](interface.md), with a menu at the top and a centered window
of charred wood over the town of the login screen. The CSS is plain, which leaves the site without an
npm build, and all files come from `web/public`, which lets it work without the internet.

| File | What it has | Where it comes from |
|---|---|---|
| `css/site.css` | The layout, the colors and the type | Written by hand, with the colors of `client/ui/looks/dark.h` |
| `css/drawn.css` | The cut edges, the strokes and the icons, as SVG in custom properties | `scripts/website.py`, which reads the icons from `client/ui/looks/icons.cc` |
| `images/wood.webp` | A tile of the wood, 1024 by 768 points | `scripts/website.py`, with the numbers of `client/shaders/slab.frag` |
| `images/town.webp`, `images/town-tall.webp` | The login scene, the tall one for phones | The renderer of the client, without the snow and the stars of the season |
| `images/items/<id>.webp` | The items of the shop, 192 pixels wide | `ItemPreviews` of the client (`client/ui/item_previews.h`) |
| `images/logo.svg` | [The logo](interface.md#the-logo) | `scripts/logo.py`, as `docs/assets/logo-letters.svg` |
| `fonts/` | Grenze Gotisch and Commissioner | `client/assets/fonts`, as WOFF2 |

- This draws the wood, the edges and the icons again after a change to the client.

    ```bash
    uv run --with numpy --with pillow scripts/website.py
    ```

- An item of the shop without a picture shows an empty place.
- Below 70 rem the menu goes under the logo, and wide tables scroll sideways.

## Pages

- The rankings list the hundred players with the most experience, from accounts that have played. The
  saver refreshes them at five-second intervals.
- `/guilds` lists up to a hundred guilds by combined member experience, including each
  guild's world, leader and member count.
- `/reports` lists the hundred newest of the players' reports (see [Reports](game-masters.md#reports)),
  with a button that marks one handled. It's for an account logged in with `admin` set (V20), which
  the `admin` gate in `AppServiceProvider` checks, and the nav shows it a Reports link. An admin is
  set in MySQL, with `UPDATE accounts SET admin = TRUE WHERE username = 'alice'`.
- `/shop` sells the items in `web/config/shop.php`, pets, cloaks, armor, a horse and a griffin among them, by their ids in `data/items.txtpb`, to a logged-in
  account for one of the characters on it. There are no real payments. A price is in aurei, which live in the
  bag that the world server holds and saves over MySQL's copy, where a value the website wrote would be
  lost. A purchase locks the character's row, checks the aurei in MySQL less what the waiting deliveries
  cost, and adds a row to `deliveries` (V22), in one transaction. The world server takes the aurei as it
  hands the item over (see [Deliveries from the shop](saving.md#deliveries-from-the-shop)). The page
  lists the ten newest deliveries of the account, waiting, delivered or refused.
- An address gets ten tries a minute at creating an account or logging in, since a try hashes a
  password, which takes 64 MiB and tens of milliseconds.
- The tables come from the Flyway migrations in `db/` (see [Migrations](saving.md#migrations)), and
  the website has none, which keeps the tables described in one place.
- `APP_KEY` in `compose.yaml` encrypts the website's cookies and, like the MySQL password beside it,
  is for your machine. On a server, `scripts/deploy.sh` makes a new one (see
  [Deployment](deployment.md)). To make one yourself, run
  `docker compose run --rm --no-deps web php artisan key:generate --show`, and keep it out of git.

## The live website

Our server has the website at [nanommo-live.nenuadrian.com](https://nanommo-live.nenuadrian.com/), with the
accounts and the rankings of the live game, and the [browser client](web.md) at
[/play/](https://nanommo-live.nenuadrian.com/play/). `PLAY_URL` in the website's environment is the address
of a browser client, which adds a Play link to the menu and a button over the rankings.

A reverse proxy holds the certificate and passes the requests on. The login form of the website and the
login WebSocket of the gateway share the path `/login`, which this Caddyfile tells apart by the upgrade
that a WebSocket asks for.

```
play.example.com {
	@gateway {
		path /login /world/*
		header Connection *Upgrade*
		header Upgrade websocket
	}
	handle @gateway {
		reverse_proxy gateway:8090
	}
	handle_path /play/* {
		root * /srv/web
		header Cache-Control no-cache
		file_server
	}
	handle {
		reverse_proxy web:8080
	}
}
```

The website takes a visitor's address and `https` from the headers of a proxy with a private address, as
the gateway does (`trustProxies` in `web/bootstrap/app.php`). The limit on logins counts by that address.
`SESSION_SECURE_COOKIE=true` keeps the session cookie to HTTPS.

## Tests

The website's tests and Pint, Laravel's formatter, which fails on code it would change, run in Docker.

```bash
docker build --target test web
```