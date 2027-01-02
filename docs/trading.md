# Trading

Two players in the same land trade items and aurei. `/trade` and a name, in upper or lower case, asks that
player within talking reach, four metres (`Trading::kReach`), and so does Trade in the
[menu on a player](chat.md#the-menu-on-a-player). The other one gets a question for 30 seconds (`TradeAsk`) and
a chat line with the `/trade` that accepts. Once each has asked the other, the trade window and the bag open on
both screens.

- Offers hold whole stacks and aurei. Ready accepts both offers, and a change to either clears both
  readies.
- With both ready, within four metres, the trade completes in full or not at all. If a bag lacks
  room, neither changes, both readies clear, and a chat line says why.
- Closing the window cancels, as does either player leaving the land or the game. A player trades
  with one other at a time.

Both players are in the same copy of a land, which lets each world keep the trades in it
(`server/world/trades.h`). The client sends each action in `Input`'s `trade` once, and the world applies it
on arrival or refuses with a chat line from nobody. An offer names bag slots, and the world copies
each stack as it is then, which the other side sees. After the tick, players whose trade opened,
changed or ended get it in a separate message, over TCP, as `World`'s `trade`, empty once it's over. A trade
moves things between bags, which puts it under the bag limit, and trades are refused while the world
hands the players to the next instance, where an open trade is lost.

The server checks all trade actions against the bags it holds.

- A slot offered from is locked until the trade ends, and the world refuses to move, use, wear or
  destroy what is there, or to put something there.
- Each change to either offer moves the trade to the next revision, which comes with the trade. A
  ready names the revision, and one for an earlier revision is ignored with a request to look again.
- Before giving, the trade checks each offered slot still holds the same item, with the same rolls
  and at least the offered count. A kill can add to an offered stack, and the extra stays with the
  owner. A failed check gives no items, clears both readies, and says so in the chat.
- After the trade, both players are saved together, with a record of the trade, in one Redis script
  before either is told, and a player who leaves is saved as they go (see [Saving](saving.md)).
