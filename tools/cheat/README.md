# Cheat

`nanommo_cheat` is a modified client without a window, which breaks one rule at a time and prints what
the server lets it do. It logs in to Ember on `localhost` and creates the account if it's new. A trade
or a duel ends the run, while the other cheats go on until Ctrl-C.

```bash
docker compose up -d --build
cmake --preset release && cmake --build --preset release --target nanommo_cheat
./build/bin/nanommo_cheat <name> <password> speed
./build/bin/nanommo_cheat <name> <password> swap <partner>
```

| Cheat | What it sends |
|---|---|
| `speed` | Three running inputs a tick |
| `teleport` | A direction of 1000, then a NaN |
| `reach` | A swing at a monster 20 m away |
| `rapid` | The first skill ten times a tick |
| `cancel` | The weapon into the bag as a blow lands, and back two ticks later |
| `swap` | A trade in which it moves the offered sword to another slot |
| `run` | A trade that it logs out of as it completes |
| `twice` | A login to the world's second instance, on port 7877, while it trades on the first |
| `stale` | Blows in a duel aimed at where the opponent was a second ago |
| `farm` | Repeated kills of a friend in a guild war |

`walk`, `fight`, `swing`, `take`, `duel` and `feed` keep the rules, for comparison. The cheats from
`swap` down, along with `take`, `duel` and `feed`, take the name of a partner. The partner runs `take`
for a trade, `duel` for a duel and `feed` for a war.

A fresh `farm` or `feed` character needs the founding fee from `data/guilds.txtpb`. Before the run,
log into each test character in Ember with the game client and trade it the fee from a funded
character, then log out. Both test characters fight with ordinary player permissions. A character
already in the guild needs no further funding.

`nanommo_cheat_tests` has the tests.
[Anti-cheat](../../docs/anti-cheat.md#the-red-team-client) has the result of each cheat.
