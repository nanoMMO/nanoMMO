# 55. Towers fall to the faction that hurt them most, and the board ranks by a score

## Status

Accepted

## Context

Episode 104 gave Campus Martius four standards to fight over, which a faction takes by hurting a
standard's boss the most
([0054](0054-a-standard-goes-to-the-faction-that-hurt-its-boss-most-and-a-guardian-holds-it-for-them.md)).
The standards counted for nothing beside the kills, and the close still named the faction ahead on
kills alone. Adrian's plan for the field had towers at each faction's base to conquer, which
don't shoot, with no minions, and a score for the board that counts kills, standards and towers.
That left how many towers a base has and how strong they are, whether they heal, what taking a
base's last one does, how much each thing taken is worth, and what's kept between openings.

The field's units were already entities in EnTT, made of components, with the monsters' ids on the
wire
([0053](0053-campus-martiuss-standards-bosses-are-entt-entities-with-the-monsters-ids.md)).

## Decision

- Each base has three towers, 8 metres from it towards the field's middle and 50 degrees apart, in
  the campus file's `towers`, each a Tower, a kind of monster of 3,000 health whose look is a tower.
  A tower doesn't move, think or fight back, and players walk through it.
- A tower is a `Tower`, with a faction's `Side` and a `Contest`, and no `Monster`
  (`server/world/field.h`). Only another faction's players hurt it, by the same rule as a boss, and the players
  of that faction can't pick it. A minute after the last blow, `Mend` makes it whole and starts the
  contest again (`Field::kMends`), so blows struck far apart don't add up.
- A tower whose health runs out falls to the faction that took the most of it since it was last
  whole, with a standard's tie, which everyone there hears, and `Raze` marks it `Razed`, so it
  stays down until Campus Martius opens again. It goes to the clients as a dead monster of that kind,
  a stump.
- The last tower of a base breaks the base, which everyone there hears, and is worth 50 to the
  taker's score. Nothing else changes. The faction's players still come back at that base.
- Each faction's score is 1 a rival killed, 10 a standard taken, 25 a tower and 50 more for a base's
  last (`Field::kKillScore` and the rest). A guardian's kills count for nobody. The field keeps the
  score, the worlds send it in `Battle`'s `score`, with each faction's towers standing in `towers`,
  the board ranks the factions by it, and the close names the faction ahead by it.
- Nothing is kept between openings. The field starts again with every tower standing and no score,
  as it starts again with the wardens.

## Alternatives considered

- Campus Martius closing early once one base alone stands, with that faction the winner. It's the
  strongest ending, and it changes when Campus Martius closes, which decisions 48 and 49 have on the
  hours or an admin's call.
- A broken base's dead waiting 20 seconds to come back rather than 10, or the faction's players sent home for
  the rest of the opening. Either punishes the players who lost the base for the rest of the
  opening, and changes where and when the dead rise, which decision 50 has as it is.
- A point every 10 seconds for each standard held, rather than 10 for taking it. It rewards holding
  over taking, and makes the last minutes count for less, as whoever's held the most for longest
  can't be caught.
- Towers that shoot, and minions that march between the bases. Adrian turned both down. A tower
  that does nothing back makes it the players' fight.
- Solid towers. The terrain's walkable test would have to know them, which this arc leaves for
  later.
- Keeping the towers razed, or the score, from one opening to the next. Nothing is won with the
  score yet, and keeping it would need a rule for a crash, as the kills would
  ([0050](0050-factions-are-enemies-in-campus-martius-alone-and-its-kills-are-kept-in-memory.md)).

## Consequences

- A standard is worth ten kills, a tower twenty-five and a base's last seventy-five in all, so going
  for the field's objectives pays more than fighting in the middle, and the board's order changes as
  they're taken.
- The field has a second kind of entity, made of some of the same components as the bosses and one
  more, and the systems ask for what they use, so the bosses' and the towers' don't meet.
- Bots whose faction holds two standards storm the nearest rival tower, so a load test has crowds
  at the bases as well as at the standards.
- A deploy of Campus Martius, or a crash, loses the score and the towers taken, as it loses the
  kills.
