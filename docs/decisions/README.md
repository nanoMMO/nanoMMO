# Decisions

This folder keeps nanoMMO's decision records, a page for each choice that shaped the game, with
what forced it, what we picked, what else we weighed, and what it cost. They follow Michael
Nygard's architecture decision records, kept short.

## Why keep them

The code says what the game does, and a commit says what changed. Neither says why it's this way
and not another, and that's what gets lost first.

- The why survives the people who knew it. A choice made in episode 13 still shapes the game,
  and the record keeps the reasons and the numbers for whoever comes after the people who weighed
  it.
- Newcomers learn the shape of the code. Read top to bottom, the records are the game's
  architecture in the order it was built, each with the problem it answered.
- Settled questions stay settled. "Why not a JSON web token?" has an answer in
  [0011](0011-a-login-server-of-its-own.md), and asking again means saying what's changed since.
- Reversals are deliberate. Changing a decision takes a new record that says what's different
  now, as [0007](0007-draw-the-client-with-raylib-and-imgui.md) did for
  [0006](0006-draw-the-client-with-vulkan.md), so the game never drifts off one by accident.

## When to write one

Write a record for a choice that would be costly to reverse, such as a language, a database, the
wire format or how the servers find each other, or one that people will ask about. A change that
one commit could undo, or that the code makes plain, needs none.

## How

- One file for each decision, named with the next number and a short title, such as
  `0025-a-short-title.md`, from [template.md](template.md).
- The sections are the status, the context, with the episode it came up in, the decision, the
  alternatives considered, and the consequences. An alternative goes in only if it was weighed,
  or if it's the obvious one, and then it says it wasn't weighed. Name the files, the settings and
  the numbers, with where each number was measured.
- A record is accepted as it's merged, and never rewritten after, like a published step
  ([0005](0005-the-history-is-the-curriculum.md)) or a migration that has run
  ([0015](0015-migrations-with-flyway.md)). To change a decision, write a new record, and set the
  old one's status to `Superseded by` the new one. That line is the only edit an accepted record
  gets, apart from the wording, which 0.97.7 changed in the records up to 0047 without changing
  what they say.
- Add it to the index below, in the group it's about, or in a new group if none fits.

## Index

The records by what they're about, each group in the order they were written.

### Language, build and releases

| Number | Title | Status | Episode |
|---|---|---|---|
| [0001](0001-cpp-for-the-servers-and-the-client.md) | C++20 for the servers and the client | Superseded by [0026](0026-cpp23-for-the-servers-and-the-client.md) | 1 |
| [0004](0004-build-test-and-check-in-docker.md) | Build, test and check in Docker, on every push | Accepted | 1, 4, 28, 43 |
| [0005](0005-the-history-is-the-curriculum.md) | The repository's history is the curriculum | Accepted | 1 |
| [0020](0020-one-version-for-the-whole-game.md) | One version for the whole game, and the login server's rule | Accepted | 59 |
| [0026](0026-cpp23-for-the-servers-and-the-client.md) | C++23 for the servers and the client, with each build named in a preset | Accepted | 73 |
| [0056](0056-debug-with-gdb-in-linux-containers-on-a-debug-build-of-its-own.md) | Debug with gdb in Linux containers, on a separate debug build | Accepted | 107 |
| [0062](0062-a-version-tag-builds-the-release-on-github-actions-with-the-servers-as-images-for-amd64-and-arm64.md) | A version tag builds the release on GitHub Actions, with the servers as images for amd64 and arm64 | Accepted | 115 |
| [0065](0065-the-api-reference-is-made-from-the-headers-into-the-docs-site-by-a-generator-of-our-own.md) | The API reference is made from the headers into the docs site, by a custom generator | Accepted | 0.118.9 |

### The servers

| Number | Title | Status | Episode |
|---|---|---|---|
| [0002](0002-an-authoritative-server-at-a-fixed-tick.md) | An authoritative server, at a fixed tick | Accepted | 1, 3 |
| [0008](0008-one-thread-for-the-world.md) | One thread for the world, on Asio's event loop | Accepted | 3 |
| [0017](0017-send-each-player-what-is-near-them.md) | Send each player what's near them, by cells | Accepted | 20 |
| [0018](0018-find-the-worlds-through-consul.md) | Find the worlds through Consul | Accepted | 21 |
| [0031](0031-a-character-is-leased-to-one-instance-at-a-time.md) | A character is leased to one instance at a time | Accepted | 79 |
| [0037](0037-the-server-owns-the-sky.md) | The server owns the sky, and the time of day and the weather come from the clock | Accepted | 85 |
| [0051](0051-monsters-think-once-a-second-far-from-every-player-and-look-for-players-in-the-cells-round-them.md) | Monsters think once a second far from every player, and look for players in the cells round them | Accepted | 101 |
| [0053](0053-campus-martiuss-standards-bosses-are-entt-entities-with-the-monsters-ids.md) | Campus Martius's standards' bosses are EnTT entities, with the monsters' ids | Accepted | 104 |

### Networking

| Number | Title | Status | Episode |
|---|---|---|---|
| [0003](0003-protobuf-as-the-contract.md) | Protobuf as the contract between the client and the servers | Accepted | 1, 3 |
| [0012](0012-tcp-for-inputs-udp-for-worlds.md) | TCP for inputs and messages, UDP for the worlds | Accepted | 3, 9 |
| [0022](0022-numbered-inputs-and-client-side-prediction.md) | Numbered inputs, and client-side prediction | Accepted | 68 |
| [0023](0023-draw-everyone-else-in-the-past.md) | Draw everyone else 100 milliseconds in the past | Accepted, amended by [0066](0066-a-units-place-goes-apart-and-a-world-is-its-changes-alone.md) | 69 |
| [0024](0024-leave-out-what-has-not-changed.md) | Leave out of each world what hasn't changed, by the pieces' hashes | Accepted, amended by [0066](0066-a-units-place-goes-apart-and-a-world-is-its-changes-alone.md) | 70 |
| [0032](0032-the-browser-reaches-the-servers-through-a-gateway.md) | A browser reaches the servers through a WebSocket gateway | Accepted | 80 |
| [0046](0046-the-servers-send-their-sentences-as-their-english-and-args-for-the-client-to-translate.md) | The servers send their sentences as their English and args, which the client translates | Accepted | 96 |
| [0052](0052-each-clients-world-takes-its-nearest-first-under-a-budget-of-bytes-a-tick.md) | Each client's world takes the nearest first, under a budget of bytes a tick | Accepted, amended by [0066](0066-a-units-place-goes-apart-and-a-world-is-its-changes-alone.md) | 103 |
| [0066](0066-a-units-place-goes-apart-and-a-world-is-its-changes-alone.md) | A unit's place goes apart from the rest of it, and a world is the changes alone | Accepted | 0.118.63 |
| [0067](0067-a-place-has-a-storey-and-a-step-finds-the-floor-it-lands-on.md) | A place has a storey, and a step finds the floor it lands on | Accepted | 0.118.63 |
| [0069](0069-loot-lies-on-the-ground-in-the-worlds-memory-and-goes-to-clients-over-tls-when-it-changes.md) | Loot lies on the ground in the world's memory, and goes to clients over TLS when it changes | Accepted | 0.118.63 |
| [0070](0070-a-structure-brings-its-own-floors-and-a-land-holds-several.md) | A structure brings floors with it, and a land holds several | Accepted | 0.118.63 |
| [0073](0073-the-instances-of-a-world-share-their-chat-through-a-redis-stream.md) | The instances of a world share their chat through a Redis stream | Accepted | 0.118.70 |

### Saving

| Number | Title | Status | Episode |
|---|---|---|---|
| [0010](0010-mysql-as-the-source-of-truth.md) | MySQL as the source of truth | Accepted | 5 |
| [0013](0013-save-players-through-redis.md) | Save the players through Redis, and a saver that takes them to MySQL | Accepted | 13 |
| [0015](0015-migrations-with-flyway.md) | Change the tables with Flyway's migrations | Accepted | 18 |
| [0021](0021-guilds-in-mysql-transactions.md) | Guild changes as MySQL transactions, and invitations in Redis | Accepted, amended by [0071](0071-mysql-and-the-logins-on-a-thread-beside-the-tick.md) | 66, 67 |
| [0027](0027-gold-in-the-bag.md) | Gold in the bag's message, with the same revision | Accepted | 74 |
| [0028](0028-a-trade-is-checked-against-the-bags-and-saved-as-one.md) | A trade is checked against the bags, and saved as one | Accepted | 75 |
| [0071](0071-mysql-and-the-logins-on-a-thread-beside-the-tick.md) | MySQL and the logins run on a thread beside the tick | Accepted | 0.118.64 |
| [0074](0074-gold-for-a-guilds-bank-travels-in-the-bag-until-mysql-has-it.md) | Gold for a guild's bank travels in the bag until MySQL has it | Accepted | 0.118.77 |

### Accounts and security

| Number | Title | Status | Episode |
|---|---|---|---|
| [0011](0011-a-login-server-of-its-own.md) | A separate login server, with Argon2id and one-time tokens | Accepted | 5, 6 |
| [0014](0014-tls-with-an-authority-of-our-own.md) | TLS 1.3 between the clients and the servers, with a private certificate authority | Accepted, amended by [0063](0063-a-downloaded-client-asks-for-its-server-and-trusts-a-servers-authority-once-its-player-has-compared-its-fingerprint.md) | 14 |
| [0025](0025-the-server-checks-what-a-client-asks-for.md) | The server checks what a client asks for, and a red-team client tries it | Accepted | 72 |
| [0063](0063-a-downloaded-client-asks-for-its-server-and-trusts-a-servers-authority-once-its-player-has-compared-its-fingerprint.md) | A downloaded client asks for a server, and trusts the server's authority once the player has compared the fingerprint | Accepted, amended by [0075](0075-a-downloaded-client-starts-at-our-server-and-ships-its-authority.md) | 116 |
| [0075](0075-a-downloaded-client-starts-at-our-server-and-ships-its-authority.md) | A downloaded client starts at our server and ships the server's authority | Accepted | 0.118.79 |

### The client

| Number | Title | Status | Episode |
|---|---|---|---|
| [0006](0006-draw-the-client-with-vulkan.md) | Draw the client with Vulkan | Superseded by [0007](0007-draw-the-client-with-raylib-and-imgui.md) | 2, as first written |
| [0007](0007-draw-the-client-with-raylib-and-imgui.md) | Draw the client with raylib, and the interface with Dear ImGui | Accepted | 2 |
| [0029](0029-the-client-in-a-browser-with-emscripten.md) | The client in a browser, with Emscripten and WebGL 2 | Accepted | 76 |
| [0030](0030-offline-the-client-runs-the-worlds-rules.md) | Offline, the client runs the world's rules | Accepted | 78 |
| [0044](0044-looks-are-chosen-once-and-names-show-over-whoever-is-pointed-at-or-picked.md) | Looks are chosen once, as places in the content's lists, and names show over whoever's pointed at or picked | Accepted | 94 |
| [0045](0045-translate-the-client-with-gettext-po-files-at-display-and-keep-the-content-english.md) | The client translates with gettext's PO files, as it shows each string, and the content stays English | Accepted | 95 |
| [0057](0057-phones-play-the-browsers-client-with-a-floating-stick-taps-and-an-attack-button.md) | Phones play the browser's client with a floating stick, taps and an attack button | Accepted | 110 |
| [0058](0058-phones-lay-the-hud-out-in-landscape-and-type-through-the-pages-own-text-field.md) | Phones lay the HUD out in landscape, and type through the page's text field | Accepted | 111 |
| [0059](0059-the-android-client-is-the-desktop-client-built-with-the-ndk-in-an-apk-made-without-gradle.md) | The Android client is the desktop client built with the NDK, in an APK made without Gradle | Accepted | 112 |
| [0060](0060-on-android-text-fields-type-through-a-bar-the-client-draws-with-the-keyboard-asked-for-over-jni.md) | On Android, text fields type through a bar the client draws, with the keyboard asked for over JNI | Accepted | 113 |
| [0061](0061-the-iphone-app-is-the-browsers-client-in-a-wkwebview-from-a-scheme-of-the-apps-own.md) | The iPhone app is the browser's client in a WKWebView, from a custom URL scheme | Accepted | 114 |
| [0064](0064-the-spider-walks-with-a-policy-trained-by-ppo-in-mujoco-with-hne-and-run-without-libtorch.md) | The spider walks with a policy trained by PPO in MuJoCo, with HNE, and run without LibTorch | Accepted | 117 |
| [0068](0068-pieces-that-fall-off-monsters-are-rigid-bodies-in-jolt-physics-which-the-client-runs-for-show.md) | Pieces that fall off monsters are rigid bodies in Jolt Physics, which the client runs for show | Accepted | 0.118.63 |

### Gameplay and content

| Number | Title | Status | Episode |
|---|---|---|---|
| [0019](0019-content-as-data.md) | Content as data, in protobuf's text format | Accepted | 26, 27 |
| [0033](0033-players-fight-each-other-in-duels-that-end-at-one-health.md) | Players fight each other in duels, which end at one health | Accepted | 81 |
| [0034](0034-duel-blows-are-checked-where-the-attacker-saw-the-target.md) | Duel blows are checked where the attacker saw the target, up to 200 milliseconds back | Accepted | 82 |
| [0035](0035-a-monsters-skill-lands-where-it-was-aimed.md) | A monster's skill lands where it was aimed, after a telegraph players can step out of | Accepted | 83 |
| [0036](0036-a-boss-fights-who-hurt-it-most-and-shares-its-death.md) | A boss fights whoever's hurt it most, and the death is everyone's who took 5% of the boss's health | Accepted | 84 |
| [0040](0040-check-the-content-as-a-graph-with-smollergraph.md) | Check the content as a graph, with smollerGraph, in the tests | Accepted | 90 |
| [0041](0041-guilds-at-war-hurt-each-other-anywhere.md) | Guilds at war hurt each other anywhere, for half an hour, and count their kills | Accepted | 91 |
| [0042](0042-a-war-kill-counts-once-and-nobody-leaves-a-war.md) | A war kill counts once, a victim scores once every five minutes, and nobody leaves a war | Accepted | 92 |
| [0043](0043-craft-from-the-bag-without-a-station-and-a-recipe-needs-all-it-takes.md) | Craft from the bag, without a station, and a recipe needs all it takes | Accepted | 93 |
| [0047](0047-a-faction-is-sworn-to-once-at-its-herald-and-means-nothing-in-a-fight-yet.md) | A faction is sworn to once, at the herald, guilds have none, and it means nothing in a fight yet | Accepted | 97 |
| [0048](0048-campus-martius-is-its-worlds-instance-with-one-land-open-on-a-schedule.md) | Campus Martius is an instance of the world, with one land, open on a schedule | Accepted | 98 |
| [0049](0049-players-go-to-campus-martius-by-their-herald-are-saved-by-them-and-sent-home-as-it-closes.md) | Players go to Campus Martius by their herald, with a Move, are saved by them, and are sent home as it closes | Accepted | 99 |
| [0050](0050-factions-are-enemies-in-campus-martius-alone-and-its-kills-are-kept-in-memory.md) | Factions are enemies in Campus Martius alone, and the kills there are kept in memory | Accepted | 100 |
| [0054](0054-a-standard-goes-to-the-faction-that-hurt-its-boss-most-and-a-guardian-holds-it-for-them.md) | A standard goes to the faction that hurt the boss most, and a guardian holds it for them | Accepted | 104 |
| [0055](0055-towers-fall-to-the-faction-that-hurt-them-most-and-the-board-ranks-by-a-score.md) | Towers fall to the faction that hurt them most, and the board ranks by a score | Accepted | 106 |
| [0072](0072-resource-nodes-come-from-the-seed-and-the-server-sends-those-that-are-gone.md) | Resource nodes come from the seed of the land, and the server sends those that are gone | Accepted | 0.118.69 |
| [0076](0076-the-guardian-of-a-standard-sends-out-small-guardians-for-its-faction.md) | The guardian of a standard sends out small guardians for the faction that holds it | Accepted | 0.118.80 |

### Deployment and monitoring

| Number | Title | Status | Episode |
|---|---|---|---|
| [0009](0009-prometheus-grafana-and-loki.md) | Metrics, logs and alerts with Prometheus, Grafana and Loki | Accepted | 4, 30, 35 |
| [0016](0016-deploy-with-compose-to-one-server.md) | Deploy with Compose to one server, and hand the players over | Accepted | 19, 36, 37 |
| [0038](0038-trace-requests-with-a-tracer-of-our-own.md) | Trace requests with a custom tracer, which speaks OpenTelemetry | Accepted | 87 |
| [0039](0039-objectives-with-error-budgets-and-chaos-in-staging.md) | Objectives with error budgets, and chaos experiments in staging, never in production | Accepted | 88 |
