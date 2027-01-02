# 49. Players go to Campus Martius by their herald, with a Move, are saved by them, and are sent home as it closes

## Status

Accepted

## Context

Episode 98 opened Campus Martius, each world's field for the factions, as another instance of the
world, on a separate server, open on a schedule
([0048](0048-campus-martius-is-its-worlds-instance-with-one-land-open-on-a-schedule.md)), with
nothing to send players there. Episode 99 sends them. It had to settle how a player goes in and
comes out, who may go, what's saved of them while they're there, and what happens to them as it
closes, or as the server stops or crashes. The factions still mean nothing in a fight there, as
anywhere ([0047](0047-a-faction-is-sworn-to-once-at-its-herald-and-means-nothing-in-a-fight-yet.md)).

The code already moved players between two instances of one world, in a handover
([0016](0016-deploy-with-compose-to-one-server.md)), saved into Redis, their leases passed on
([0031](0031-a-character-is-leased-to-one-instance-at-a-time.md)), and a `Move` with a token,
which the client and the bots follow, behind the loading screen. A dungeon already saved those in
it outside it, where they went in.

## Decision

- A sworn player goes there from their faction's herald, whose window has the way in while
  it's open with over a minute left, and says when it opens while it's closed (`Input`'s `march`,
  a herald's id). The world checks it as it checks an oath (`World::MayMarch`), for a herald in the
  player's land, within talking reach, and the player alive and sworn to the herald's faction.
- Each world finds the Campus Martius beside it in Consul every two seconds (`Consul::Campus`), and goes by
  when Consul says it closes, so nobody goes while it's closed, or with a minute or less left, and as
  it opens, each of the world's sworn players hears.
- The world calls off the player's trade and duel, saves them, issues their token, passes their
  lease to Campus Martius, and sends a `Move` (`Server::Move`, which a handover goes through too).
  A token comes before the lease goes, so a player whose token Redis couldn't issue stays, with
  their lease, and what a moved player sends before they've gone is dropped.
- Campus Martius takes only those sworn to a faction, at their faction's base, and turns anyone
  else away, with their lease released. The dead there come back at their base.
- It saves the players where they came from, by their herald, as a dungeon saves those in it
  outside it, so nothing in Redis or MySQL has anyone in Campus Martius.
- It finds the world's newest instance in Consul every two seconds (`Consul::Worlds`). A minute
  before it closes, everyone there hears, and once it's closed, each second, it sends everyone there
  back to that instance, the same way, by their herald, or, with none in Consul, closes their
  sessions, which saves them by their herald. Stopping it hands them over to it, as any instance's
  stopping does.
- While it's open, each world sent to a player has how long it has left (`World`'s `battle`, a
  `Battle` with `left`), as it has the sky, in the world and in Campus Martius.

## Alternatives considered

- A gate that opens with it, in the Meadows. A gate is a move within a process, and one that led to
  another server would be a `Move` dressed as a gate, with the gates' rule of a twin in the land it
  leads to broken. The herald is where a player's faction already is, and their window can say when
  it opens, while it's closed.
- Saving players in Campus Martius, where they are. A player who logs out there, or whose Campus
  Martius crashes, would log in to a land that's closed most of the day, on a server the login
  server never sends anyone to. Saving them where they came from is the dungeon's rule, and nothing
  of theirs is lost.
- Spectators, those sworn to none. They'd have no side on a field that's the factions', and they
  could scout for anyone. Those sworn to none don't go.
- Letting a player go with under a minute left. They'd sit through the loading screen there and
  back for a few seconds on the field, so the herald says it's closing instead.

## Consequences

- A deploy of Campus Martius sends those in it home early, by their herald, as they're handed over
  to their world, and a world's deploy leaves it alone. Sending players back to a world that's
  in the middle of a handover can drop them to the login screen, saved by their herald.
- A modified client that says hello to Campus Martius with a token from the login server is turned
  away unless it's sworn, and then it's at the base, as a march would have it, and saved by the
  herald.
- A crash of Campus Martius loses what an instance's crash loses elsewhere. The players' leases run
  out in ten seconds, and Redis has them by their herald, from the last tick.
