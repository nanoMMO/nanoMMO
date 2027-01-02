# Chat

Enter opens the chat field and sends the line to the whole world, in all lands, under the player's
name. While the field is open the game keys are off.

- A line goes to the server with the input, as `say`. The server sends the lines of a tick to each
  player when the tick ends, in one message holding chat alone.
- Chat goes over TCP, even to a client that gets the world over UDP, as lines have to arrive, while
  a lost world is replaced by the next.
- The server cleans all lines (`common/protocol/chat.h`). Control characters, such as a new line,
  become spaces, which stops a line from faking another player's, and spaces at either end go. An
  empty line, or one over 200 bytes, is dropped. Protobuf refuses a line that isn't UTF-8.
- A player can say five lines at once, then one per two seconds, from a token bucket
  (`server/net/token_bucket.h`). A line over the limit is dropped, and the server sends a warning line
  without a name, shown in yellow.
- Server lines without a name, such as that warning, a refusal or guild news, are sentences the
  client translates into the player's language, with names as players gave them (see
  [Translations](translations.md#the-servers-sentences)). Player lines stay as typed.
- A refusal of what the player asked for, such as a purchase with a full bag, has `refused` (11) set on the
  `Chat`. The chat shows it in red in the All and Server tabs for ten seconds (`Lapsed`), and the events
  window shows it instead while the chat is closed. The full-screen menu covers both and has the newest
  refusal under the page, such as one for the name of a player who doesn't exist. Loot and what a full bag
  left behind go to the events window while that is open. The client drops a refusal that repeats one of the
  last ten seconds, unless another kind of line has come between them (`RepeatsRefusal`), since a key held at
  a rock without a pickaxe asks again and again.
- The client keeps the last hundred lines. The server prints the lines and counts them, said,
  whispered, nearby, rolled and refused, in `nanommo_chat_lines_total`, which the dashboard shows per minute.

A line goes to all players in the world, which with a thousand players means a thousand sends per
line. Guild lines go to the [guild](guilds.md) alone, whispers to one player, and nearby lines to the
players around the speaker.

![The chat with the commands of a game master, and a line that came after them](screens/chat.webp)

`/help` lists the slash commands, with the game master commands for a game master. The client
answers it and sends no line. The list goes below the lines that are there at that moment, and later
lines go below it (`HelpSpot`).

Tabs in the top row of the chat, beside the close button and in place of a title, show all the
lines, the guild's, whispers, or the server's sentences with the game events (`InTab`). A tab
out of view has the count of lines that came into it since it was shown. A line from another player
with the player's name in it as a word, in any case, lights up in gold, chimes two soft bell notes a
fifth apart (`Mention` in `client/sound/foley.cc`), and marks the tabs it's in with a dot while
they're out of view (`Mentions`). The lines that are there as the chat first draws don't chime.

The chat can be dragged larger from the corner, up to two and a half times the usual size, and
`settings.txtpb` keeps the size in points (`chat_width` and `chat_height`), so that it starts at
that size on the next run. "Show when chat lines were said" in the menu puts the hour and minute
before each line (`chat_times`), from `at` (9) of `Chat`, which the client stamps on a line as it
arrives.

#### The menu on a player

A click on another player opens a menu on them (`PersonMenu`), in the world, on their name in the chat and on
their row in the [friends list](friends.md). On a whisper the player sent, the menu is on who it went to.

| Line | What it does |
|---|---|
| Whisper, Report | Fills the field of the chat with `/w Name ` or `/report Name ` for the rest of the line (`PersonMenu::Begun`) |
| Trade, Ask to duel, Invite to the party | Sends the request at once (`PersonMenu::Ask`) |
| Invite to the guild | The same, for officers and the leader of a guild |
| Add to friends, Remove from friends | The one that applies, by the list (`PersonMenu::Standing`) |

| Where | What opens it |
|---|---|
| In the world | A left click with nothing targeted, a right click that didn't turn the camera, or a tap, up to 30 m away (`PickPlayer`) |
| In the chat | A click, a right click, or a long press on a touch screen |
| In the friends list | A click or a right click. Trades, duels and invitations are left out for a friend who is offline |

Enemies in a guild war are targets in the world, and their menu opens from the chat. In Campus Martius, where
players are anonymous, a click on one opens no menu.

![The menu on Ada in Kindlewick, with lines to whisper, trade, duel, invite to the party or the guild, add to friends, and report](screens/person-menu.webp)

Up and Down in the field bring back the last 20 lines sent, as a shell does, and Down past the
newest returns what was being typed (`FieldHistory`). Tab finishes the last word, a command or an
emote after a slash at the start, with the game master commands for a game master, and otherwise
the name of a player nearby, in the guild or among the friends, in either case (`Completed`). A word that one of them
starts with gets a space after it, and with several Tab goes as far as they agree.

## Whispers

`/w Morgan meet at the gate` whispers the line to the player of that name, in whichever land of the
world they play, whatever the case of the name. The sender reads it in pink as "To Morgan", and Morgan as
"From" and the name of the sender. `/r` and a line answer whoever whispered last, which the client
remembers after the line has gone off the top.

- A whisper goes to the server as `whisper` in the input, a name and a line (`protocol::Whisper`), and
  takes a token from the same bucket as other lines, goes through the mutes and is cleaned as they
  are (`ChatService::Whisper`).
- The server sends the line to that player alone on `CHANNEL_WHISPER` at once, and a copy back to the
  sender with `to` set to the name it went to, which is how the client tells "To" from "From".
- For a character who isn't on this instance, `Players::Named` finds the name in MySQL, whatever the
  case, and the line goes into a Redis list (`whispers:<world>:<name>`, in lower case, 50 at most) that
  expires a day after the last whisper into it. The instance that has the character takes the list at
  once ([Between instances](#between-instances)). `ChatLog::TakeWaiting` empties the list in one
  command, which hands a whisper over once, as a pink "From" line.
- A character who is offline gets the whispers when they next log in, within a day, and the sender
  reads a notice that says so. The lease of the character ([One instance at a
  time](saving.md#one-instance-at-a-time)) tells the server whether they are playing elsewhere or are
  offline. A name nobody in the world has gets the sender a notice in pink, "Nobody of that name is
  playing in" the world "now", and counts as refused.
- The log has the two names of a whisper and leaves the text out, since a whisper is private.
- Offline there's nobody to whisper to, and `/w` gets a notice that says so.

## Earlier lines

The server keeps the last 50 lines said to the world, and to each guild, in Redis lists
(`chat:<world>` and `chat:<world>:guild:<id>`), `LPUSH` with `LTRIM` in one transaction
(`server/storage/chat_log.h`). As a player logs in, `ChatService::SendEarlier` sends them the world's and
their guild's, in the order they were said by `at` (9), with `earlier` (10) set, and the whispers
that waited for them after those. The chat draws the earlier lines faded, under a rule that says
"Earlier", with a plain rule after them, and their names don't chime. All of the world's instances
share the lists, which outlast a restart of the world server. Nearby lines and whispers that were
delivered stay out of them, since those were said to a few.

## Between instances

A world runs on more than one instance while [Campus Martius](worlds.md#campus-martius) is up and
during a deploy, and the players share the world chat, the guild chat and the whispers across them. An
instance tells the others through a Redis stream, `chat:<world>:live`, which holds about the last
thousand entries.

<!-- diagram: relay -->

| Entry | Fields | What the other instances do |
|---|---|---|
| A line to the world or a guild | `line`, `guild` | Send it to their players, or to the members of the guild |
| A whisper that waits | `whisper`, the name | The one with the character takes the whispers from the list |
| A mute | `mute`, `until` | Keep the character muted until then |

- An entry has the instance that wrote it in `from`, and an instance leaves out those it wrote.
- The entry goes to Redis in the transaction that adds the line to the list, which keeps it at one round
  trip for the tick.
- `ChatFeed` (`server/net/chat_feed.h`) waits for entries on a thread and a Redis connection used for this
  alone. An entry arrives as it is written, and `nanommo_chat_relay_duration_seconds` has the time it
  took.
- A server that loses Redis for a while goes on from the last entry it read. The players on it read each
  other all the while.
- The text of a whisper stays in the list of the character and out of the stream.
- Nearby lines, emotes, rolls and parties stay on one instance, as the players around the speaker do.

[Decision 73](decisions/0073-the-instances-of-a-world-share-their-chat-through-a-redis-stream.md) has the
reasons for a stream in Redis, with the brokers that were considered.

## Nearby chat

`/s hello` says the line to the players around the speaker, who read it in white under the name of
the speaker, the speaker among them. A plain Enter stays world chat.

- A nearby line goes to the server as `nearby` (46) in the input, takes a token from the same bucket
  as other lines, goes through the mutes and is cleaned as they are (`ChatService::SayNearby`).
- The server sends it at once, over TCP, on `CHANNEL_NEARBY` (4) to the players of the land, or of
  the copy of a land, whose 32 m cells lie within two cells of the cell of the speaker (`Near` in
  `server/world/cells.h`), the test that decides who sees a hit or a kill. It reaches all players
  within 64 m and some up to 96 m away along an axis, serialized once for all of them, as a guild
  line is.
- The log prints it as `(nearby) Adrian: hello`, and it counts as `nearby` in
  `nanommo_chat_lines_total`.
- Offline the player is the one player nearby, and their line comes back to them in white.

## Speech bubbles

A line said nearby also shows in a bubble over the head of the speaker, on a dark strip,
for 4 s and a quarter of a second more per word after the first, fading over the
last second. A player shows their two newest lines at most, the newest pointing down at the head with
the older one over it, and a third line pushes the oldest out. The speaker sees their bubble too.

- `BubbleRows` (`client/ui/bubbles.h`) wraps a line at the spaces into rows of up to 30 bytes,
  cutting a longer word where a UTF-8 character starts, and ends the third row in "…" when more would
  follow. Rows count bytes, which makes a row of Romanian with diacritics a few letters shorter.
- Bubbles hide past 40 m from the camera and behind it. They keep their full size up to 12 m away and
  shrink past that, to 60% from 20 m.
- The tip sits 3.4 lines of text over the foot of the nameplate, clear of the name and the guild.
  Bubbles are drawn after the nameplates and before the combat text, which keeps the numbers of a fight
  on top. They keep off the frame of the target and off each other, for which older ones go without.
- `Bubbles::Hear` turns the nearby lines that arrived since the newest line it saw into bubbles, finds
  the speaker among the players by name, and skips lines from nobody, such as emote sentences.
- "Show speech bubbles over heads" on the Interface page hides them, saved as `bubbles` (8) under `ui`
  in `settings.txtpb`. The client keeps hearing lines while it's off, which brings back the bubbles
  still within their time once it's on again.

## Emotes

`/wave`, `/bow`, `/cheer`, `/dance`, `/sit` and `/pet` strike a pose, which the players nearby see, and they
read a sentence such as "Adrian waves." in gray in the chat. The Skills tab lists them under the
skills, each with an icon, and they go on the hotbar as skills do, by a drag, a double click or a
tap, to be struck with a number key, a click or a finger anywhere.

| Command | Sentence | Move | Ends |
|---|---|---|---|
| `/wave` | `$0 waves.` | 2 s | With the move |
| `/bow` | `$0 bows.` | 2.1 s | With the move |
| `/cheer` | `$0 cheers!` | 1.8 s, with a jump and both arms up | With the move |
| `/dance` | `$0 dances.` | 1.6 s, played round again (`LOOP`) | When the player moves |
| `/sit` | `$0 sits down.` | Down over a second, then held (`HOLD`) | When the player moves |
| `/pet` | `$0 pets their $1.` | 3.4 s on one knee, with a hand on the pet's head | With the move |

- The emotes are entries in `data/emotes.txtpb`, whose schema is `Emotes` in `skills.proto`. An
  entry has an id, the command without the slash as `name`, the English sentence as `says` with `$0`
  for the name, a `move` with keys over the stance of the human rig as a skill has, and an `ending` of
  `ONCE`, `HOLD` or `LOOP`. `ParseEmotes` refuses a missing or shared name, an empty `says`, and a move
  without keys or going back in time. A new emote needs no code.
- An emote with `seated` is the pose on a kind of seat ([Sitting down](movement.md#sitting-down)). It has no command, and
  `World::Emote` refuses it.
- An emote with `needs_pet` takes a worn pet, whose name is `$1` in the sentence, or an
  [animal of a town](npcs.md#petting-an-animal) in reach. `World::Emote` refuses it without either and on
  a mount.
- The client finds the command among the emotes and sends the id as `emote` (47) in the input, once.
  `World::Emote` refuses a dead player and a player using a skill, stops crafting or fishing, clears a
  walk, and raises `casts`, which starts the same emote again on the clients, as a skill does. Players
  carry it as `emote` (22) while they strike it.
- On the hotbar and on the Skills tab an emote is a skill the client makes from it
  (`Hotbar::emotes`), with the id `EmoteSkill(id)`, the emote's id with bit 30 set (`kEmoteSkill`),
  which keeps it clear of the skills in the file and the designed ones, `/` and the command as the
  name, and the Font Awesome code point of the `icon` (6). Each player knows them, they need no
  target and they have no cooldown. The bar's order in `settings.txtpb` keeps them by those ids,
  and a slot used with one sends `emote` in place of `skill` (`EmoteOf`).
- A walk, a skill or a blow ends an emote, and `ONCE` also ends with the move.
- An emote takes a token from the chat bucket. The server sends the sentence as a line from nobody on
  `CHANNEL_NEARBY`, to the players a nearby line reaches, and prints it as `(nearby) Adrian waves.` A
  muted player can still emote, since the sentences come from the data.
- `scripts/po.py extract` takes the sentences from `says` into the template, and the client
  translates them as it does other server sentences.
- The emotes are part of the content pack and of `ClientHash`. Offline, `World::Emote` runs in the
  client, which puts the sentence into the chat.

## Item links

Shift and a click on an item in the bag puts the name in brackets at the end of the chat field,
opening the chat with the cursor after it. Readers see the name in their language, in the colour
of the rarity, and hovering it shows the tooltip of the bag, with the turning item, the stats and
what it rolled. Links work in world, nearby and guild lines and in whispers.

- The line goes to the server with the stack as `link` (49) in the input, and `[]` where the name
  was, which readers fill with the name of the item from the id. A line whose bracketed name was
  taken out of the field before Enter goes out as plain text.
- `ChatService::Linked` looks through the bag and what's worn for a stack of the same item and serial, and
  puts that stack on the line as `item` (7) of `Chat`, with the count cleared, which keeps a client
  from linking rolls it made up. A player who holds none gets "You don't have that item, so nobody
  heard that." and the line counts as refused. The check comes after the bucket and the cleaning,
  which makes a refused line cost a token.
- `RarityOf` (`common/content/items.h`) finds the rarity from the rolls, since the items file has
  none. An item without rolls, or one that rolled the least, is common, in cream. Below half way up the
  range it's uncommon, in green, from half way rare, in blue, and at the top epic, in purple. An item
  the client doesn't know draws in gray.
- A line holds one link. A second click with Shift replaces it and leaves the first name in the
  field as plain text. A linked line is drawn a word at a time, wrapping before a word that would
  cross the edge.
- Offline, a world or nearby line with a link gets the stack unchecked, since the bag belongs to the
  client.
- A speech bubble names the item in brackets where the line has `[]`, as the chat does
  (`LinkedText`).

## Map marks

`/loc` puts the land and place in brackets at the end
of the field, "[Meadows 12, -40]", as an item link does. Readers see it in sky blue, and a click on
it pins the place on the map and the minimap and opens the map, while the compass points at the pin,
held at the ends while the pin is behind you. The pin goes once the player comes within 4 m of it or
clicks the mark again, and it shows in the marked land alone.

- The line goes with `[]` turned into `{}` where the bracketed place was, and `mark` (51) set in
  the input. The server fills `mark` (8) of `Chat`, a `Mark` with the land by the place in the
  world's list and `x` and `z` in metres, from where the player stands (`ChatService::Compose`), which keeps
  a client from marking a place it made up. A line whose bracketed place was taken out of the field
  goes out unmarked.
- World, nearby and guild lines and whispers take marks, and a line can hold an item link and a mark
  together. Offline, the client marks the place of the player.
- The client names the land in the player's language and rounds the place to whole metres
  (`MarkName`). A speech bubble shows the mark in brackets as well (`MarkedText`).

## Dice

`/roll` rolls from 1 to 100, and `/roll 20` from 1 to 20. The client sends the most as `roll` (50)
in the input, and `World::Roll` rolls it with the world's generator and returns "Arthur rolls 42
(1 to 100).", which `ChatService::Roll` sends to the players nearby in grey, as an emote's line. A client
can't fake a roll, since the number comes from the server.

- The most goes from 2 to a million (`World::kMostRolled`), and another number gets a refusal that
  says so. `/roll 0` sends a one, which the server refuses.
- A roll comes out of the chat's bucket, a muted player can't roll, and the server counts it as
  `rolled` in `nanommo_chat_lines_total`.
- Offline the world rolls as well, and the player alone reads the line.
