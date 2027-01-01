# Friends

A character keeps a list of up to 100 friends (`Friends::kMost`) of the same world, who can be offline when they
are added. The list belongs to that one character. Those on it aren't asked and aren't told, and don't have the
character on their lists for it.

| To | Do this |
|---|---|
| Add someone | Click them in the world or their name in the chat, and pick Add to friends, or open the Friends tab of the menu (L) and click them in the list of the [players nearby](interface.md#players-nearby) or type their name |
| See who plays | Open the tab, which has their level and the land they are in, those who play first |
| Ask a friend something | Click their row, which opens [the menu on a player](chat.md#the-menu-on-a-player). A friend who is offline can be whispered to, and reads it at the next login |
| Remove them | The same menu |

![The Friends tab, with three friends who play and two who are offline](screens/friends.webp)

- The chat says when a friend comes online or goes offline. A guild mate's line comes in the channel of the
  [guild](guilds.md) and isn't said twice.
- An invisible [game master](game-masters.md) is offline to those who have them on their list.
- Offline play has no friends list, because the servers keep it.

## Between instances

A world runs as several instances during a deploy, and Campus Martius has a dedicated server. A friend's
instance decides what the list can say about them.

| The friend | On the list | How fast it changes |
|---|---|---|
| On your instance | Their level and land | At once, with a line in the chat |
| On another instance | Playing, with the level that MySQL has, a few seconds behind | When the tab opens, and once in 10 s while it is open (`FriendsPage::kLooks`) |
| Offline | Offline, with the level they left at | As above |

An instance finds out who plays elsewhere from the [leases](saving.md#one-instance-at-a-time) in Redis, one
`MGET` for the whole list (`PlayerCache::Playing`). If Redis doesn't answer, the friends elsewhere show as
offline.

## From a click to the list

```
client                         FriendService                 storage thread
------                         -------------                 --------------
FriendAction{add} --- TLS ---> Act(), 3 at once,
                               then one a second ----------> Players::Named()
                                                             Friends::Add()  --> MySQL
                                                             Friends::Of()   --> MySQL
                                                             Playing()       --> Redis
                               lists_, a line in  <--------- the new list
                               the chat
Friends{...} <------- TLS ---- SendNews(), after the tick
```

`FriendService` (`server/net/friend_service.h`) keeps the lists of the players on its instance in memory, which
is how it knows whom to tell when someone logs in or out. It reads a list from MySQL at login and after each
change.

| Field | Message | What it holds |
|---|---|---|
| `friends` (74) | `Input` | A `FriendAction`, either `add` or `remove` with a name, or `look` to read the list again, sent once |
| `friends` (62) | `World` | `Friends`, by name, each with id, name, level, `online`, and `land` for one on this instance. Sent at login and as it changes |

A name can be in either case to `add`. The server refuses a name that nobody in the world has, the player's
name, a friend who is listed already and a list that is full, with a line in the chat. The table is on the page
about [saving](saving.md#friends).
