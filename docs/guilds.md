# Guilds

G opens the Party and guild tab of the menu. A guild belongs to one world, like its characters,
and a character is in one guild at most.

| Who | Can |
|---|---|
| Anyone in no guild | Found one, with a name of 3 to 24 letters, one space between words, which nobody else in the world has, whatever its case |
| The leader | Make a member an officer, or an officer a member, remove anyone, disband the guild, after a question, and take it to war with another, with `/war` (see [Guild wars](#guild-wars)) |
| Officers | Ask someone in, by the name of a character playing in the world, whatever its case, and remove members |
| Anyone in a guild | Talk to it, with `/g` and a space before the line, see its roster, and leave it |

- The roster is sent again as a member joins or leaves the guild or the world.
- An invitation waits a minute. A player holds one at a time, and a second guild asking meanwhile is
  told so. Declining frees the player for another.
- When the leader leaves, the highest rank left leads, the earliest to join among them. The last
  member out ends the guild and frees its name. Deleting a character leaves its guild in the same
  transaction.
- While the guild is at war, it keeps all members and can't be disbanded until the war ends (see
  [Guild wars](#guild-wars)).
- The guild name comes with the player name, once a second, and shows under it in angle brackets.
- Guild lines (`[Guild]`, green) go to its members in the world at once, over TCP, under the limit
  and cleaning of chat. Members hear who joined and left.
- A member who logs in reads which of the guild's members on the instance are online, "Arthur,
  Morgan of your guild are online.", or that nobody else is, and the others read "Morgan came
  online." The others read "Morgan went offline." when they leave, but for a handover to the next
  instance, where they go on playing (`GuildService::Announce`). These lines go to the guild's channel,
  green under `[Guild]`, in the Guild tab and the Server tab.
- Each guild action is a MySQL transaction on the storage thread, where logins wait behind it. This
  limits a player to three at once, then one a second.

## Guild wars

Two guilds in the same world go to war once both leaders agree, and for 30 minutes
(`Guilds::kWarLength`) their players can hurt each other in all lands without asking. A leader types
`/war` and a guild name, whatever its case, and the members in the world of the other guild get a
guild chat line telling their leader how to accept, and the leader a window with the question
(`GuildWindow::BuildWarQuestion`). An ask lasts a minute, and a guild can ask
another once in that time. The other leader asking back accepts, as in a duel, and both guilds are
told.

![Two guilds at war in the Meadows, with their kills on the board at the top](screens/guild-war.webp)

- A guild is in one war at a time. A war ends when its time is up, with a line to both guilds, and
  neither side can give up.
- Enemy names are red, and a click picks an enemy as it picks a monster or a duel opponent. An area
  skill hits all enemies it reaches, as well as monsters,
  and spares guildmates and other players. Other players can't be hurt, apart from a duel opponent or
  a rival in Campus Martius.
- Blows on an enemy are checked where the attacker's screen drew them, up to a fifth of a second back,
  as in a duel ([Networking](networking.md#blows-where-the-attacker-saw-them)), and neither push nor
  throw.
- War blows kill. A dead enemy respawns in the middle of their land at full health after ten
  seconds. A kill gives no experience or drops and belongs to the player with the killing blow. A
  duellist killed by an enemy loses the duel.
- Each kill is a green `[Guild]` line in both guilds.
- A victim scores for the war once per five minutes at most (`Scoring::kOnceEvery`), whoever kills
  them. Killed again sooner, they die and both guilds hear it, but the score stays, which stops two
  friends on either side from farming kills.
- While the war lasts, members can't leave, nobody can be removed, the leader can't disband the
  guild, and its characters can't be deleted, which keeps a losing side from dodging the war or
  erasing its kills.
- The guild's page shows the enemy, kills both ways and the time left. The score comes from MySQL
  and lags the game by a few seconds, like the roster levels.

The world rules are independent of MySQL. The server tells the worlds the guild of a player as it
changes, and the wars of the world as they change, and `World::Hostile` decides who may hurt whom, a
duel opponent or a player of the guild at war with theirs. A war is a row in `guild_wars`, from V14,
and an ask is a Redis key, `war_ask:<world>:<guild>:<enemy>`, for a minute, as an invitation is. The
acceptance is a transaction that locks both guild rows, the lower id first, before the leader's own.
The server reads the wars of the world again in the tick at five-second intervals, which picks up a war
accepted on the other instance during a handover, or one whose time is up, and lets a war run up to
five seconds past its half hour. Each scoring kill goes to the saver with the tick save, as a
row for the war score ([Saving players](saving.md#guild-wars)). Why wars take two guilds,
last half an hour and kill is
[decision 41](decisions/0041-guilds-at-war-hurt-each-other-anywhere.md), and why a kill counts once,
a victim scores once per five minutes, and nobody leaves a war is
[decision 42](decisions/0042-a-war-kill-counts-once-and-nobody-leaves-a-war.md).
