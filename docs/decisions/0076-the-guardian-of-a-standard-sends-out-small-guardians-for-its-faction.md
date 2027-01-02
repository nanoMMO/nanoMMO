# 76. The guardian of a standard sends out small guardians for the faction that holds it

## Status

Accepted

## Context

In Campus Martius a faction takes a standard by beating the boss, and a guardian then holds it for them
([0054](0054-a-standard-goes-to-the-faction-that-hurt-its-boss-most-and-a-guardian-holds-it-for-them.md)). A guardian
fights those who come to it. Away from the standards the canyons are empty unless players of two factions meet there,
and a held standard does nothing for the faction that holds it besides the score.

[0055](0055-towers-fall-to-the-faction-that-hurt-them-most-and-the-board-ranks-by-a-score.md) turned down minions that
march between the bases. Adrian has since asked for guardians that release smaller versions of themselves on a timer,
which attack the players of the other factions. This record takes the place of that one line.

## Decision

- **A guardian sends out a group of three every 30 s**, starting 30 s after the capture, with at most six of a standard
  alive. A warden fights for no faction and sends out none. The numbers are in `brood` in `data/campus.txtpb`.
- **They march to the nearest standard that their faction doesn't hold**, along a path over the canyons
  (`Paths::Route`), and wait there on the ring around the barrier. They attack rivals within 11 m on the way, and go on
  with the march after a fight.
- **They fall with their standard**, or after 75 s. Their guardian is the source of all of them, which gives a faction
  under pressure a target.
- **They fight players alone.** They do no damage to barriers, bosses and towers, and a kill gives no experience, loot
  or score, on either side.
- **A small guardian is a `Monster` with a `Side` in the `Field`**, as a boss is, with a `Spawned` in place of the
  boss's `Holds`. It thinks, fights and dies by the code of the monsters. `Broods` (`server/world/broods.cc`) has the
  timers, the goals and the paths.

## Alternatives considered

- Damage to barriers and bosses. A standard would fall to a faction that nobody is fighting for, and the score would
  measure timers.
- Groups from the bases, along fixed lanes. The field has no lanes, and the canyons join all standards. A group from a
  standard rewards holding it.
- The adds of a boss (`CallAdds`), which the raid bosses have. They are monsters of the world without a faction, stay
  with their boss, and come from the phases instead of a timer.
- A score for killing one. Players would wait at a standard for the next group.

## Consequences

- A faction that holds three standards has up to 18 of them on the field, which pushes the others toward the standards.
- The field searches for paths, one per tick at most.
- Bots fight those within 6 m, as they do rivals, and otherwise go on to the standards.
- `brood { }` without a kind turns them off.
