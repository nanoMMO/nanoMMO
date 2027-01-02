# Game masters

The game masters of a world are the characters named in `NANOMMO_GAME_MASTERS`, separated by commas
(`NANOMMO_GAME_MASTERS=Arthur,Morgan docker compose up -d server`). Their chat commands include
these.

| Command | Effect |
|---|---|
| `/tp x z` | Teleports them to x metres east and z south of the middle of their land, as the map corner shows. `World::Teleport` refuses an unwalkable place, such as lava or a tree, and a dead player, and cancels a walk under way |
| `/summon bob`, `/summon bob to carol` | Brings the player of that name to 1.5 m east of the game master, or of the player named after `to`, both playing on this instance. A player in another land goes there as through a gate (`Copies::Summon`), and lands on the spot of the other player when the place beside them is unwalkable. The server refuses a dead player, and tells the game master alone that it worked |
| `/side bob with carol` | Swears the player of that name to the faction of the player named after `with`, both playing on this instance, whether the first was sworn to another or not (`Townsfolk::Swear`). The first player hears that they joined it, and the server turns the command down when the second is sworn to no faction |
| `/restart bob` | Starts the quests of the player of that name, playing on this instance, over (`Quests::StartOver`). It forgets the quests under way and done with the flags they set, and gives the starting quest again. Prizes, experience and the cinematics already watched stay. Offline it starts the quests of the player over, whichever name is typed |
| `/invisible` | Toggles hiding from monsters and players until they leave. A monster fighting them forgets them, as `Spot` skips hidden players, and the server leaves them out of what other players get, though other game masters still see them |
| `/invincible` | Toggles invincibility, which is on as they join. `World::Hit` and `World::Hurt` skip an invincible player, whether a monster or a player struck |
| `/battle`, `/battle 10`, `/battle 5 10` | Opens the Campus Martius of the world with the same Redis call as `scripts/campus.sh`. `/battle` gives the usual 30 minutes of lobbies and 30 of fighting, one number sets the minutes of fighting after the usual lobbies, and two set the minutes of lobbies and then of fighting, up to a day each, which makes `/battle 0 10` ten minutes of fighting without lobbies. Sworn players hear it open within a few seconds |
| `/time noon`, `midnight`, `sunrise`, `sunset`, 0 to 24, `auto` | Pins the time of day over their land, or hands it back to the clock |
| `/weather rain 0.8`, `storm`, `mist`, `ash`, `auto` | Pins a weather kind and strength from 0 to 1 over their land, or hands weather and wind back to the forecast |
| `/wind 12 north` | Sets the wind over their land, up to 30 m/s, towards `north`, `east`, `south`, `west` or degrees from north |
| `/kick bob` | Closes the session of the player of that name on this instance, which saves them as leaving does. Their client shows the lost connection, and they can log in again |
| `/mute bob 30` | Keeps the player of that name, who has to be on this instance, from saying lines to the world, their guild or the players nearby, or whispering, for 1 to 1440 minutes, and each line they try gets the minutes left. The mute holds on the other instances of the world too, such as the Campus Martius ([Between instances](chat.md#between-instances)). The servers hold mutes in memory by character, which keeps them through a new login and loses them on a restart or a handover |
| `/ban bob` | Sets `banned` (V19) on the account of the character of that name in this world, whether it plays or not, and kicks the character when it plays on this instance. The login server then turns the account away, with the password or a session from before (see [Accounts](accounts.md)) |
| `/unban bob` | Clears `banned` on that account, which lets it log in again |

The server sends the client of a game master `World`'s `game_master` (34) in all datagrams, with
their invisible and invincible flags, and that client turns the commands into `Input`'s `teleport`,
`summon` (43), `side` (44), `start_over` (76), `vanish`, `invincible`, `battle` with `lobby` (42), `time`, `weather`,
`kick`, `mute`, `ban` and `unban`. For other players the same text goes out as a chat line, and the
server drops the fields from their clients ([Anti-cheat](anti-cheat.md#what-the-server-checks)). What a
game master pins over a land stays until a game master releases it or the server restarts. Offline, the
world belongs to the client, and the player is a game master who starts able to be hurt.

## Reports

All players can report another with `/report`, the name of their character and what they did, such
as `/report bob took my loot`, which the client sends as `Input`'s `report`.

- The server cleans the words as it cleans a chat line and asks for them when they're missing. One
  statement inserts a row into `reports` (V19) with both characters' ids, the words and the time,
  finding the reported character by name in the world, and the reporter hears that it went in, or
  that nobody in the world has that name.
- A player can make three reports at once, then one a minute, from a token bucket like chat's, which
  keeps a player from filling the table.
- The website lists them, newest first, for someone to handle (see [The website](website.md)).
