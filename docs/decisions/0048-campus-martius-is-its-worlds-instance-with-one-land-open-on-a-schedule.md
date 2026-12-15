# 48. Campus Martius is its world's instance, with one land, open on a schedule

## Status

Accepted

## Context

Episode 97 gave the game three factions, which a player swears to once, at a herald, and which
meant nothing in a fight, as there was nowhere yet for them to fight
([0047](0047-a-faction-is-sworn-to-once-at-its-herald-and-means-nothing-in-a-fight-yet.md)).
Episode 98 adds that place, Campus Martius, a field for the factions, for half an hour a day. It
had to settle where it runs, as a battle of hundreds in one place is the heaviest load a world can
get and its players are the world's own characters, along with when it's open and who can open it. How
players go in and come out, and what's saved of them while they're there, wait for the episode
that sends them, and who may hurt whom there for the one in which the factions fight.

The code already ran two instances of one world at once, in a handover
([0016](0016-deploy-with-compose-to-one-server.md)), with the players saved into Redis, their leases
passed on ([0031](0031-a-character-is-leased-to-one-instance-at-a-time.md)), and a `Move` with a
token, which the client and the bots follow. Rows, Redis hashes and leases are all keyed by the
world's name, so a server with another name holds other characters.

## Decision

- Campus Martius is a fourth land in `terrain/lands.h`, with `battle` set, which makes it a field
  from the world's seed and 3000, with a clearing of 56 metres (`Land`'s `clearing`, which the `Terrain` takes), no
  gates, and a base for each faction forty metres out, a third of the way round from each other.
- It runs on a server of its own, which is another instance of its world, running the world's
  `nanommo_server` with its `NANOMMO_WORLD` and seed, on a port two above the world's, and
  `NANOMMO_CAMPUS=1`, which runs the battle land alone (`Copies`' `battle`), while the world's
  instances run every other land. Compose has `campus`, on 7779, and `frost-campus`, on 7789.
- It registers with Consul as an instance of its world, `Ember-7779`, with `campus` and `closes` in
  its Meta. `Consul::Worlds` leaves it out, so the login server, and a world that's handing its
  players over, find the world's own newest instance. `Consul::Campus` finds it by its world's
  name, for the world's instances, and the gateway's instances keep it.
- It's open on its hours, in the content, `content/campus.txtpb`, which are each day at 19:00 UTC,
  for 30 minutes. An admin opens it out of them, until a time, with a key in Redis, `campus:<world>`, set
  with `EXAT`, so that it runs out by itself (`server/world/battles.h`, `scripts/campus.sh`). It reads both
  once a second, in its tick (`ClosesAt`), and Consul carries when it closes to its world.
- Stopping it hands anyone in it over to the world's newest instance, as any instance's stopping
  does.
- Prometheus labels its metrics `campus`, and the alerts and the ticks' error budget keep it apart
  from its world.

## Alternatives considered

- Running it in the world's process, as a fourth open land, a trip from a herald or a gate within
  a tick, with no new server. It's the least code, but a battle of hundreds in one place is the most
  work a world can get, on the one thread that ticks every land
  ([0008](0008-one-thread-for-the-world.md)), so a battle would slow the Meadows and the Ashlands
  for everyone not in it, and a battle's load test would be the world's. A server for each land was
  the road not taken for every land; Campus Martius is the one land where it pays.
- A world of its own, with a name of its own, as Frost is. Each world's characters are its own, by
  its name, in the rows, the hashes and the leases, so a player would arrive there as a character
  they don't have, and taking theirs across would be a transfer between worlds, which nothing does.
  Another instance of the world is a handover, which the servers, the client and the bots already
  do.
- Its hours in an environment setting, or in code. They're the game's design, as the content is
  ([0019](0019-content-as-data.md)), and the content is checked as it's read, with the bases.
- An admin's command in the game, or an HTTP endpoint on the servers, to call it open. Nothing has
  admins or roles yet, and the servers listen to nothing but players and Prometheus. A key in Redis
  that runs out is what a guild war's ask is already, and whoever can reach the servers' Redis is an
  admin there anyway. A call can open it or keep it open for longer, and the hours can't be cut short.
- Prometheus labelling it as its world alone. Its ticks would add up with Ember's, as a handover's
  two instances' do, so Ember falling behind, with its Campus Martius ticking 20 times a second
  beside it, would still be 20 or more, and `WorldFallingBehind` wouldn't fire.

## Consequences

- Its load is its own server's, and everyone on the field is in one interest neighbourhood, so the
  field sends each player everyone there. Hundreds there is a load test's question.
- A deploy of Campus Martius hands anyone in it over to their world, and a world's own deploy
  leaves it alone.
- A world's chat and a guild's are each instance's own, so Campus Martius doesn't hear the world's,
  as during a handover.
- The hours are the servers' clock's, in UTC, and an admin's call is the clock of the machine that
  makes it, so the two have to agree.
- The dashboards add its players to its world's, which is where they are.
- Another battle land, or a second field, is another `battle` land and a server that runs it.
