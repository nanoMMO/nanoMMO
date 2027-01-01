# Combat rolls

The server rolls once per blow and target, which decides between a miss, a critical hit and a normal one (`RollBlow` in
`server/world/rolls.h`, called by `World::Land`). A skill with six blows rolls six times, and an area skill can miss one
monster and hit the one beside it.

```
 0%        chance to miss      + chance of a critical hit               100%
  |-- miss --|-- critical hit --|--------------- hit ----------------------|
```

| | Without items | Lowest | Highest | Effect |
|---|---|---|---|---|
| Miss | 5% | 0% | 40% | No damage, push, throw, burn or chill |
| Critical hit | 5% | 0% | 30% | 1.5 times the damage of the blow, rounded |

`RollBlow` draws one number $u$ evenly from 0 up to 1, and compares it with the two chances laid end to end.

$$
\text{outcome} = \begin{cases} \text{miss} & u < p_\text{miss} \\ \text{critical hit} & p_\text{miss} \le u < p_\text{miss} + p_\text{crit} \\ \text{hit} & \text{otherwise} \end{cases}
$$

A blow with a damage of $D$ therefore does this much on average, before rounding.

$$
\mathbb{E}[\text{damage}] = D \left( 1 - p_\text{miss} + 0.5\, p_\text{crit} \right)
$$

Without items that is $0.975\, D$. Critical hits add 2.5% of $D$ at a chance of 5%, and 15% at 30%.

## Stats

The stats are percentage points. They come from worn items, their rolls and potions, as damage, health and armor do, and
the Character page of the menu shows their sums.

| Stat | Changes | Items |
|---|---|---|
| `STAT_CRITICAL` | Adds to the chance of a critical hit | Sabre 5 |
| `STAT_ACCURACY` | Lowers the chance that the blows of the player miss | Spear 5 |
| `STAT_DODGE` | Raises the chance that blows at the player miss | Leather Boots 2, Black Hooded Jacket 3 |

A monster has `accuracy` and `dodge` in its `fight` ([The monsters file](monsters.md)). The Wildcat has 3 and 10, which
makes 15% of the blows at it miss, and the Mossback Tortoise a dodge of −5, which takes the 5% away. The rest have
0 and 0.

The stats go into the two chances, which `clamp` keeps between the lowest and the highest of the table above.

$$
p_\text{miss} = \text{clamp}(5\% + \text{dodge}_\text{target} - \text{accuracy}_\text{attacker},\; 0\%,\; 40\%)
$$

$$
p_\text{crit} = \text{clamp}(5\% + \text{critical}_\text{attacker},\; 0\%,\; 30\%)
$$

## Which blows roll

| Blow | Misses | Critical hits |
|---|---|---|
| Weapon or skill of a player at a monster, a boss or a player | Yes | Yes |
| The same at a barrier in Campus Martius | No | Yes |
| Plain blow of a monster | Yes | No |
| Skill of a monster or a boss, which a player can walk out of | No | No |
| Bolt of a stone tower or a barrier | No | No |
| Burn, second by second | No | No |

- Duels, guild wars and Campus Martius have both, with the dodge of the player who is struck.
- A monster that was missed turns to the attacker as after a hit, with a threat of 1.
- A miss doesn't interrupt the player it was aimed at, or take them off their mount.
- A world without combat rules, as in most tests, has chances of 0 and draws no random number.

## Recovery

Health comes back slowly outside of a fight (`World::Recover` in `server/world/world_combat.cc`), in all lands and in
offline play. `Player::calm` is the time since the last moment of a fight, and the healing starts once it passes
`after_s`, which is 10 seconds.

| Sets `calm` back to 0 | |
|---|---|
| A blow that the player lands or misses with | On a monster, a boss, a tower, a barrier or another player |
| A blow at the player | From a monster or a player, also when it misses |
| Damage without a blow | Fire, lava and corrupted ground |
| A monster that hunts the player | For as long as the player is its prey, however far away it is |
| A duel | From the end of its countdown until it is over |

From there, `Recovered` (`common/content/combat.h`) gives the same share of the full health each second, $M$ divided by
`full_s`, which is 90 seconds. After $t$ seconds without a fight, a player with a full health of $M$ has got this much
back.

$$
\text{healed}(t) = \left\lfloor \frac{\max(\lfloor t \rfloor - 10,\; 0) \cdot M}{90} \right\rfloor
$$

- The health changes once a second in place of at each of the 20 ticks, which keeps it out of most snapshots.
- It comes back without an event, a number over the head or a sound. A potion and a skill have all three.
- A player who changes servers or logs in starts at a `calm` of 0.

## In the client

The event of a blow carries the outcome (`Event.result`), with an amount of 0 for a miss. The numbers and the word are
described in [What happens near you](networking.md#what-happens-near-you).

The event of a blow at a monster, a boss or a barrier also carries what it was rolled with, for the player who struck
alone (`Event.roll`). [Stats for nerds](frame.md#stats-for-nerds) fills the formulas above in with it (`WorkOut`,
`client/ui/formulas.h`), as in `5% + 10% dodge - 5% accuracy = 10%`.

The client predicts whom a blow strikes for the hit stop, the flash and the sound. The event arrives
before the hit frame is drawn, by the delay of the
[interpolation](networking.md#everyone-else-a-moment-in-the-past), and `Misses` in
`client/figures/misses.h` keeps it for up to 0.5 s and takes the target out of the contact. A blow
without a target left sounds like a swing through the air.

## The combat file

`data/combat.txtpb` holds the numbers, with its schema in `common/content/combat.proto`. The world servers and the
client read it. It is part of [the content pack](content.md#the-content-pack) and goes into the
[client hash](content.md#client-hash) without its `recovery`, which can therefore change on the servers alone.

??? note "common/content/combat.proto"

    ```protobuf
    --8<-- "common/content/combat.proto"
    ```

```protobuf
--8<-- "data/combat.txtpb"
```

`ParseCombat` refuses chances outside of their limits, a highest chance of a miss and of a critical hit that add up to
more than 100, and a `damage` below 1.
