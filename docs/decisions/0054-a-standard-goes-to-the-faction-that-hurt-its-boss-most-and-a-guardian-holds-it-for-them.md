# 54. A standard goes to the faction that hurt the boss most, and a guardian holds it for them

## Status

Accepted

## Context

Episode 100 had the factions fight in Campus Martius, where their kills counted for nothing yet
([0050](0050-factions-are-enemies-in-campus-martius-alone-and-its-kills-are-kept-in-memory.md)).
Episode 104 gives them something to fight over, four standards on the field. Adrian set how a
standard is taken on 21 November. It starts with a boss that belongs to the field, beating that boss
takes it, and then a boss fights for the faction that took it, which another faction beats to take
it in turn. He turned down taking one by standing in a circle round it. That left who beats a boss,
as a boss takes a crowd, and the crowd round a standard is three factions' at once, and what happens
between one boss and the next, and to the standards between one opening and the next.

A boss's death was already everyone's who took 5% of the health, and it already kept a threat table
of what each player's blows had taken from it
([0036](0036-a-boss-fights-who-hurt-it-most-and-shares-its-death.md)).

## Decision

- A standard goes to the faction whose players took the most of the boss's health over the fight,
  the threat table summed for each faction as the blows land, and not to the faction of whoever
  landed the last blow (`Taker`, in `server/world/field.h`). A player who leaves in the middle of the fight
  still counts for their faction. On a tie, whichever of the tied factions struck last takes it, so
  the killing blow decides only what the damage can't.
- As Campus Martius opens, a Warden of Mars holds each standard, which belongs to the field and fights
  anyone. The faction that beats it takes the standard, which everyone there hears, and five seconds
  later, once the fall has played out, a Guardian rises there for that faction, at full health, with
  a new id. Another faction takes it by beating the guardian the same way, and a new
  guardian rises.
- A guardian fights the faction's rivals and spares the faction's players. The skills don't land on them, and
  their blows don't hurt it, nor count.
- A boss that goes home, as nobody who hurt it is left within the leash, starts the tally again, as
  it heals.
- The standards' bosses give nobody experience or loot, and the standards count for nothing yet.
  Campus Martius keeps who holds each in memory, sends it to the players for the board, in
  `Battle`'s `points`, and starts again from the wardens each time it opens.

## Alternatives considered

- The killing blow. A faction that did a sliver of the damage could take a standard from the one
  that did the rest, with a well-timed blow, and a crowd's fight would come down to whoever was
  quickest at the end.
- A share of the damage, as a boss's death is shared, with each faction past 5% holding the
  standard together. A standard is held by one faction or another, and the board shows whose.
- Holding a standard by standing in a circle round it. Adrian turned it down, as a boss to beat is
  the fight he wanted at each.
- The guardian rising at once, or hurt. At once, nobody would see the standard change hands, and
  hurt, it would fall to the crowd that had just taken it, as that crowd's still there.
- Keeping who holds each standard from one opening to the next, in Redis or MySQL. Nothing's won
  with the standards yet, and keeping them would need a rule for a crash, as the kills would
  ([0050](0050-factions-are-enemies-in-campus-martius-alone-and-its-kills-are-kept-in-memory.md)).

## Consequences

- A faction that brings more players, or better armed ones, takes the standards it fights for,
  whoever lands the last blow, and holding one means beating the next faction's crowd at the
  guardian.
- A deploy of Campus Martius, or a crash, loses who held each standard, as it loses the kills.
- What a standard is worth beside the kills isn't settled yet, and the close names the faction
  ahead on kills alone.
