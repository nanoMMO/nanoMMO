# Parties

A party holds up to 40 players (`kMaxParty`), who see the name and health of the others in rows at the
left of the screen, and all of them with their levels on the Party tab of the menu (Y).
`/invite` and a name, in upper or lower case, asks a player on this instance,
who answers from a question, "Join a party?", with Join or Not now. `/leave` takes a player out.

- The leader is the first player of the party, and invites alone. A player in no party can invite
  too, which starts a party led by them once the other joins. The server refuses inviting yourself, a
  player already in a party and a full party, with a line from nobody.
- An invitation lasts a minute (`kPartyInvitation`). A player holds one at a time, and a newer one
  replaces it. Not now, or closing the question, tells the asker that the player said no.
- Joining and leaving are told to the party in the chat. When the leader leaves, the player who
  joined next leads, and a party ends once one player is left.
- A party shares one copy of a dungeon, with the same monsters for all the players in it (see
  [Worlds and lands](worlds.md#lands)).
- Players who share a copy of a dungeon without a party are put in one
  ([In a dungeon](#in-a-dungeon)), and the members of a guild at war in one of the guild
  ([In a guild war](#in-a-guild-war)).
- Parties live in the memory of the world server (`server/world/parties.h`) while their players stay
  logged in, which means a handover to the next instance or a march to Campus Martius drops them.
- A row has the colored cloak of the player, the name, with a crown for the leader and faint while
  dead, and a red bar of health, with the level and health in a tooltip. Past five the rows get
  smaller, and the last line counts the ones without a row. A phone shows four cloaks with a bar each.

![A party fights the Bell Ringer in the Crypt](screens/crypt.webp)

| Field | Message | What it holds |
|---|---|---|
| `party` (48) | `Input` | A `PartyAction`, either `invite` with a name, `accept`, `decline` or `leave`, sent once |
| `party` (37) | `World` | A `Party` with the members, leader first, each a `PartyMember` with id, name, level, health, most health and place, and `invited_by` while the player is in none and someone asked |

Party actions take from the bucket of duels, three at once and then one a second, since an invitation
puts a question on the screen of another player, as a duel does. After the tick,
`PartyService::SendNews` serializes a party once and sends it over TCP to the players in it when it changed,
and to a player new to it, on ticks with news and on one tick in four otherwise (`kPartyEvery`), which
sends health five times a second at most. The place of a member is their land and the whole meter they are
at, read once a second (`kPlacesEvery`), which the [maps](interface.md#the-map-and-the-minimap) of the
others show. A player who left, was asked or whose invitation ran out
gets a separate `Party`, empty apart from `invited_by`. Offline, a party action gets a notice that
a party takes another player.

## In a dungeon

`PartyService::ShareDungeons` puts the players of each dungeon copy who are in no party in one, five times a
second, which shows them the name and health of the others beside the time that is left.

| Case | What happens |
|---|---|
| One player is inside | They have no party |
| Nobody inside has a party | A new one starts, led by the player who made the copy |
| Somebody inside has a party | The others join it |
| The party has 40 players | The rest stay out |
| A player leaves the party inside | They stay out of it for as long as that copy is open |
| A player goes out by the gate | They keep the party, and find the same copy when they return |
| The copy closes or goes | The players it put in a party leave it, and a party from before the dungeon stays |
| An invisible game master is inside | They stay out |
| The party of a guild at war is inside | The others don't join it, and get one among themselves |

These joins and leaves aren't told in the chat, as a crowd would fill it. `Parties::Share`, `StayOut` and
`Finished` (`server/world/parties.h`) hold the rules.

## In a guild war

`PartyService::MusterGuilds` puts the members of a guild that is at war in one party, five times a second, whether
the war began in the game or was read from MySQL. They see the health of the others at the left and their places on
the [maps](interface.md#the-map-and-the-minimap).

![A member of a guild at war who has just logged in, in the party of the guild](screens/guild-party.webp)

| Case | What happens |
|---|---|
| One member is online | They have no party |
| Two or more are online | They get a party led by the highest rank among them, and a line tells each |
| A member is in another party | They leave that one, whose players read that they left, and don't return to it after the war |
| A member logs in during the war | They join |
| The guild has more than 40 members online | The highest ranks go first, and the rest join as places become free |
| A member leaves the party | They stay out of it until the war is over or they log in again |
| A member is in Campus Martius | They stay out, since players are anonymous there |
| The war is over | The members leave the party |

`Parties::Called`, `Muster`, `StayHome` and `Discharged` hold the rules.

## The party of a stream

`NANOMMO_LIVE_PARTY` names a character whose party the world server keeps for a stream. Players join
it quietly as they log in, the named character as the leader once they're in, and game masters stay out
unless they are that character. The kept party lasts while one player is left, and the joins and
leaves stay out of the chat, which keeps a town of viewers from filling it. A 41st player logs in
without a party.
