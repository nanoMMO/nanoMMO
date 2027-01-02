# Guilds

G opens the Guild tab of the menu. A guild belongs to one world, as characters do,
and a character is in one guild at most.

Founding a guild costs 500 aurei, set by `founding_gold` in `data/guilds.txtpb`.
The guild page shows the price beside the founding button. The button requires enough aurei in
the character's bag. A failed founding costs nothing, including when the name is taken and the
character signs out before the request finishes. Town bots pay the same fee. Joining an
existing guild is free. If the world server stops after MySQL commits the guild but before the
founder's bag is saved, the guild survives and the founder can keep the fee.

| Who | Can |
|---|---|
| Anyone in no guild | Found one, with a name of 3 to 24 letters, one space between words, which nobody else in the world has, in upper or lower case |
| The leader | Make a member an officer, or an officer a member, remove anyone, take aurei out of the [bank](#the-bank), disband the guild, after a question, and take it to war with another, with `/war` (see [Guild wars](#guild-wars)) |
| Officers | Ask someone in, by the name of a character playing in the world, in upper or lower case, and remove members |
| Anyone in a guild | Talk to it, with `/g` and a space before the line, see the roster, put aurei in the bank, read the log of the bank, and leave it |

- The roster is sent again as a member joins or leaves the guild or the world.
- An invitation waits a minute. A player holds one at a time, and a second guild asking meanwhile is
  told so. Declining frees the player for another.
- When the leader leaves, the highest rank left leads, the earliest to join among them. The last
  member out ends the guild and frees the name. Deleting a character leaves the guild in the same
  transaction.
- While the guild is at war, it keeps all members and can't be disbanded until the war ends (see
  [Guild wars](#guild-wars)).
- The guild name comes with the player name, once a second, and shows under it in angle brackets.
- Guild lines (`[Guild]`, green) go to the members in the world at once, over TCP, under the limit
  and cleaning of chat. Members hear who joined and left.
- A member who logs in reads which of the guild's members on the instance are online, "Arthur,
  Morgan of your guild are online.", or that nobody else is, and the others read "Morgan came
  online." The others read "Morgan went offline." when they leave, but for a handover to the next
  instance, where they go on playing (`GuildService::Announce`). These lines go to the guild's channel,
  green under `[Guild]`, in the Guild tab and the Server tab.
- Each guild action is a MySQL transaction on the storage thread, where logins wait behind it. This
  limits a player to three at once, then one a second.

## The bank

A guild has a bank for aurei, on the Bank side of the guild page.

| | |
|---|---|
| Put in | All members, up to the aurei in their bag |
| Take out | The leader, up to the aurei in the bank and what still fits in a purse |
| Most aurei | 1,000,000,000 (`Inventory::kMostGold`), as in a bag |
| Log | The last 30 moves (`Guilds::kBankLog`), with who, how much and when, for all members |

- A deposit is on the way for up to about five seconds, until the saver has written the bag that it came
  from, and the log says that meanwhile. The leader can take it out from then on.
- What the leader takes out is announced in the guild chat.
- Disbanding pays the aurei in the bank out to the leader, and the question before it says how many those are.
  A last member who leaves gets them as well. When the leader leaves and others stay, the aurei stay in the
  bank.
- A deposit that reaches a guild that has just ended goes back to the player who made it.
- Aurei that don't fit in the purse wait, with a line in the chat, and arrive once there is room for all
  of it.

[Aurei in a guild's bank](saving.md#aurei-in-a-guilds-bank) has how they survive a server that stops
halfway.

## Guild wars

Two guilds in the same world go to war once both leaders agree, and for 30 minutes
(`Guilds::kWarLength`) their players can hurt each other in all lands without asking. A leader types
`/war` and a guild name, in upper or lower case, and the members in the world of the other guild get a
guild chat line telling their leader how to accept, and the leader a window with the question
(`GuildWindow::BuildWarQuestion`). An ask lasts a minute, and a guild can ask
another once in that time. The other leader asking back accepts, as in a duel, and both guilds are
told.

![Two guilds at war in the Meadows, with their kills on the board at the top](screens/guild-war.webp)

- The members online are in one party while the war lasts, and those who log in later join it
  ([Parties](parties.md#in-a-guild-war)).
- A guild is in one war at a time. A war ends when the time is up, with a line to both guilds, and
  neither side can give up.
- Ten to fifteen seconds after the end both guilds hear the result, "Victory", "Defeat" or "Draw" with the
  kills of both sides ([The HUD](interface.md#the-hud)). The wait (`Guilds::kWarSettles`) covers the kills that
  are still on their way to MySQL ([Saving players](saving.md#guild-wars)).
- Enemies have crossed swords over their heads up to 45 m off, with a red name and a meter of their
  health closer by, while the names of guildmates are blue ([The HUD](interface.md#the-hud)). A click
  picks an enemy as it picks a monster or a duel opponent. An area skill hits all enemies it reaches, as
  well as monsters, and spares guildmates and other players. Other players can't be hurt, apart from a
  duel opponent or a rival in Campus Martius.
- Blows on an enemy are checked where the attacker's screen drew them, up to a fifth of a second back,
  as in a duel ([Networking](networking.md#blows-where-the-attacker-saw-them)), and neither push nor
  throw.
- War blows kill. A dead enemy respawns in the middle of their land at full health after ten
  seconds. A kill gives no experience or drops and belongs to the player with the killing blow. A
  duellist killed by an enemy loses the duel.
- Each kill is a green `[Guild]` line in both guilds.
- A victim scores for the war once per five minutes at most (`Scoring::kOnceEvery`), whoever kills
  them. Killed again sooner, they die and both guilds hear it, but the score stays, which stops two
  friends on either side from farming kills (`farm` in [Anti-cheat](anti-cheat.md#the-red-team-client)).
- While the war lasts, members can't leave, nobody can be removed, the leader can't disband the
  guild, and the characters in it can't be deleted, which keeps a losing side from dodging the war or
  erasing the kills.
- The guild's page shows the enemy, kills both ways and the time left. The score comes from MySQL
  and lags the game by a few seconds, like the roster levels. Between wars it has the enemy, the result,
  the kills and the day of the last one.

The world rules are independent of MySQL. The server tells the worlds the guild of a player as it
changes, and the wars of the world as they change, and `World::Hostile` decides who may hurt whom, a
duel opponent or a player of the guild at war with theirs. A war is a row in `guild_wars`, from V14,
and an ask is a Redis key, `war_ask:<world>:<guild>:<enemy>`, for a minute, as an invitation is. The
acceptance is a transaction that locks both guild rows, the lower id first, before that of the leader.
The server reads the wars of the world again in the tick at five-second intervals, which picks up a war
accepted on the other instance during a handover, or one whose time is up, and lets a war run up to
five seconds past the half hour. Each scoring kill goes to the saver with the tick save, as a
row for the war score ([Saving players](saving.md#guild-wars)). Why wars take two guilds,
last half an hour and kill is
[decision 41](decisions/0041-guilds-at-war-hurt-each-other-anywhere.md), and why a kill counts once,
a victim scores once per five minutes, and nobody leaves a war is
[decision 42](decisions/0042-a-war-kill-counts-once-and-nobody-leaves-a-war.md).

## The guilds file

`data/guilds.txtpb` sets the price of founding a guild, shown whole here with the schema in
`common/content/guilds.proto`. The world servers and the client read it. It is part of
[the content pack](content.md#the-content-pack) and goes into the
[client hash](content.md#client-hash) in full.

??? note "common/content/guilds.proto"

    ```protobuf
    --8<-- "common/content/guilds.proto"
    ```

| Field | Unit | Meaning |
|---|---|---|
| `founding_gold` | aurei | Taken from the founder when the guild is founded; above 0 |

```protobuf
--8<-- "data/guilds.txtpb"
```
