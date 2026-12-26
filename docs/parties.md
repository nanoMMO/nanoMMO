# Parties

A party holds up to 40 players (`kMaxParty`), who see the name and health of the others in rows at the
left of the screen, and all of them with their levels on the Party and guild tab of the menu (Y).
`/invite` and a name, whatever its case, asks a player on this instance,
who answers from a question, "Join a party?", with Join or Not now. `/leave` takes a player out.

- The leader is the first player of the party, and invites alone. A player in no party can invite
  too, which starts a party led by them once the other joins. The server refuses inviting yourself, a
  player already in a party and a full party, with a line from nobody.
- An invitation lasts a minute (`kPartyInvitation`). A player holds one at a time, and a newer one
  replaces it. Not now, or closing the question, tells the asker that the player said no.
- Joining and leaving are told to the party in the chat. When the leader leaves, the player who
  joined next leads, and a party ends once one player is left.
- A party shares one copy of a dungeon, with the same monsters for all its players (see
  [Worlds and lands](worlds.md#lands)).
- Parties live in the memory of the world server (`server/world/parties.h`) while their players stay
  logged in, which means a handover to the next instance or a march to Campus Martius drops them.
- A row has the player's cloak in its color, the name, with a crown for the leader and faint while
  dead, and a red bar of health, with the level and health in a tooltip. Past five the rows get
  smaller, and the last line counts the ones without a row. A phone shows four cloaks with a bar each.

![A party fights a Plague Rat in the Crypt](screens/crypt.webp)

| Field | Message | What it holds |
|---|---|---|
| `party` (48) | `Input` | A `PartyAction`, either `invite` with a name, `accept`, `decline` or `leave`, sent once |
| `party` (37) | `World` | A `Party`, its members leader first, each a `PartyMember` with id, name, level, health, most health and place, and `invited_by` while the player is in none and someone asked |

Party actions take from the bucket of duels, three at once and then one a second, since an invitation
puts a question on the screen of another player, as a duel does. After the tick,
`PartyService::SendNews` serializes a party once and sends it over TCP to its players when it changed,
and to a player new to it, on ticks with news and on one tick in four otherwise (`kPartyEvery`), which
sends health five times a second at most. The place of a member is their land and the whole meter they are
at, read once a second (`kPlacesEvery`), which the [maps](interface.md#the-map-and-the-minimap) of the
others show. A player who left, was asked or whose invitation ran out
gets a separate `Party`, empty apart from `invited_by`. Offline, a party action gets a notice that
a party takes another player.

`NANOMMO_LIVE_PARTY` names a character whose party the world server keeps for a stream. Players join
it quietly as they log in, the named character at its head once they're in, and game masters stay out
unless they are that character. The kept party lasts while one player is left, and its joins and
leaves stay out of the chat, which keeps a town of viewers from filling it. A 41st player logs in
without a party.
