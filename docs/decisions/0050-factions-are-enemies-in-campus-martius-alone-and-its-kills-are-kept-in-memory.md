# 50. Factions are enemies in Campus Martius alone, and its kills are kept in memory

## Status

Accepted

## Context

Episode 98 opened Campus Martius, each world's field for the factions, on a server of its own, for
half an hour a day
([0048](0048-campus-martius-is-its-worlds-instance-with-one-land-open-on-a-schedule.md)), and
episode 99 sent the sworn there by their heralds
([0049](0049-players-go-to-campus-martius-by-their-herald-are-saved-by-them-and-sent-home-as-it-closes.md)),
where the three met and meant nothing in a fight, as everywhere
([0047](0047-a-faction-is-sworn-to-once-at-its-herald-and-means-nothing-in-a-fight-yet.md)).
Episode 100 has them fight there. It had to settle who may hurt whom there, and whether anywhere
else, and what a kill there is worth.

Two kinds of players could already hurt each other, a duel's opponents, whose blows leave the loser
one health ([0033](0033-players-fight-each-other-in-duels-that-end-at-one-health.md)), and enemies
at war, whose blows kill, and whose kills score for their guilds, as rows in MySQL
([0041](0041-guilds-at-war-hurt-each-other-anywhere.md),
[0042](0042-a-war-kill-counts-once-and-nobody-leaves-a-war.md)). `World::Hostile` says who may hurt
whom, for the server, and the client's `Enemy` for its picking and its red names.

## Decision

- In Campus Martius, two players sworn to different factions are rivals (`Rivals`, in
  `server/world/world.h`), whom `World::Hostile` lets hurt each other, as it does a duel's opponents and
  enemies at war. A rival's blow kills, as a war's does, with no experience or loot, and the dead
  come back at their base. The client's `Enemy` takes the player's faction while they're there, for
  picking and red names.
- Each kill there counts for the killer's faction (`BattleKill`), which everyone there hears.
  Campus Martius keeps the counts in memory while it's open, sends them to its players for the
  board, names the faction ahead as it closes, and starts from none as it opens. Nothing is won yet.

## Alternatives considered

- Factions hostile to each other everywhere, now that they fight.
  [Decision 47](0047-a-faction-is-sworn-to-once-at-its-herald-and-means-nothing-in-a-fight-yet.md)
  turned it down, as open player against player in every land, without rules to stop a player
  hunting the newest, who'd have joined a side on their first day. Campus Martius is where the sides
  fight, on a schedule, with everyone there come to fight.
- Counting the kills in MySQL now, as a war's are ([0042](0042-a-war-kill-counts-once-and-nobody-leaves-a-war.md)).
  Nothing is won yet, so there's nothing to keep, and the episode with rankings adds rows, with ids and
  a rule against farming, and a war's rule, a victim scoring once every five minutes, would make a
  three-way brawl count almost nothing.

## Consequences

- Outside Campus Martius, factions are friends, as
  [decision 47](0047-a-faction-is-sworn-to-once-at-its-herald-and-means-nothing-in-a-fight-yet.md)
  had them everywhere.
- A deploy of Campus Martius ends the battle for those in it, as they're handed over to their world
  and its kills are gone, and a crash loses them too.
