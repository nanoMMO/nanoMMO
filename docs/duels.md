# Duels

Two players in the same land duel once both accept, and outside a [guild war](guilds.md#guild-wars) or
[Campus Martius](factions.md#campus-martius) players can't hurt each other otherwise. `/duel` and a name,
in upper or lower case, or the [menu on a player](chat.md#the-menu-on-a-player) asks somebody within ten metres
(`Duels::kReach`), who answers from a question, `/duel yes` or `/duel no`, or by asking back. An ask expires
after thirty seconds.

- Acceptance plants a flag where the asker stands, with a ring at 25 m (`Duels::kFlagReach`), and
  starts a three-second countdown.
- Each can then pick the other as they would a monster and hit them with a swing or skill, which runs
  them in range first. The other has crossed swords over the head, as an enemy in a guild war. An area
  skill hits the opponent too. Nobody else can be picked, which keeps
  third parties out, except an enemy at war. Monsters fight on as before.
- The client draws the opponent slightly in the past, as all other players, and blows are checked
  against where the attacker's screen had them, up to a fifth of a second back
  ([Networking](networking.md#blows-where-the-attacker-saw-them)).
- The blow that would take a duellist to zero leaves them at one and loses them the duel, which means
  nobody dies in a duel. Going more than 25 m from the flag, dying to a monster or typing
  `/duel yield` also loses. Both players get a chat line naming the winner.
- Health comes back after a duel as after other fights, from a potion, a skill, a new level or slowly with time
  ([Recovery](combat.md#recovery)). A duel right after another starts from what the last left.
- A player is in one duel at a time, from ask to end. `/duel yield` before the fight cancels it, as
  does either player leaving the land or the game, or the world handing the players to the next
  instance.
- A blow on a player neither pushes nor throws, as their keys move them, and a duel gives no
  experience or drops.

Both players are in the same copy of a land, which lets each world keep the duels in it (`server/world/duels.h`).
The client sends each action in `Input`'s `duel` once, and the world applies it on arrival or refuses
with a chat line from nobody. A player has three actions at once, then one a second. After the tick,
players whose duel was asked for, counted down a second, started or ended get it in a separate message, over
TCP, as `World`'s `duel`, empty once it's over. The picked player comes with each input as `Input`'s
`target_player`, beside the monster `target`, and the world keeps it for an opponent in a started duel
or an enemy at war, in place of a monster, and clears it for others. Why a duel ends at one health,
and the opponent is picked beside the monster, is
[decision 33](decisions/0033-players-fight-each-other-in-duels-that-end-at-one-health.md).
