# Pets and mounts

Pets and mounts are [items](items.md) with a slot apiece, which the Merchant and the website shop sell for
gold. A pet follows its player, while a mount carries them.

## Pets

A pet is an item worn in the pet slot, which follows its player and adds nothing to a fight. The
Merchant sells pets for gold, in the Meadows behind the market stall and in the Ashlands, and the
website shop sells them at the same prices.

![Three players cross the square with their pets, a Kitten, a Drakeling and a Bone Pup](screens/pets.webp)

| Pet | Body | Height | Price |
|---|---|---|---|
| Kitten | Wildcat | 0.55 m | 150 gold |
| Bone Pup | Bone Hound | 0.7 m | 250 gold |
| Drakeling | Ash Drake | 0.8 m | 500 gold |

- A click on the Merchant lists what it sells. The client sends `Input`'s `buy` with the NPC id and the
  item id, and `Townsfolk::Buy` checks that the player is in reach, takes the gold and puts one in the bag.
  Too little gold or a full bag greys the Buy button, whose tooltip gives the reason. `Townsfolk::Buy`
  refuses such a purchase with a chat line, and leaves the gold where it was.
- Pets move between players through trades, as other items do, once they're out of the slot.
- The server sends the pet among what its player is `wearing`, and each client moves the pet
  (`Heel`, `client/figures/animator.cc`), which costs a byte a player and puts it in slightly
  different places on two screens.
- A pet keeps 1.1 m behind its player and matches their speed, with 1.5 m/s more for each meter that it
  has fallen behind, up to 8 m/s. It sets off once a player who stands still is 2.1 m away, and is back
  behind them at once from more than 15 m, as after a teleport. Behind a rider it keeps 0.9 m more, clear
  of the mount's hind legs.
- `/pet` ([Emotes](chat.md#emotes)) calls the pet to 0.95 m from its player, who turns to it (`TurnToPet`),
  kneels and strokes its head. The pet plays the idle of its rig of the kind `PETTED`
  ([Idles](characters.md#idles)), and up to nine hearts of about 25 cm pop up over it and rise by a meter.
  The server knows the emote alone. The way of the pet and the turn of the player are up to the clients,
  which show the player at the server's yaw again afterwards.

  ![Two players kneel beside a kitten and a drakeling, with red hearts rising over the pets](screens/petting.webp)

- It trots with diagonal pairs of legs, and gallops from 2.7 m/s. Its rig is made for the slow walk of a
  monster, which would have the legs of a kitten at six times their pace beside a walking player.
  `KeepingUp` (`client/figures/strides.cc`) gives it longer strides in place of faster ones, by the
  [Froude number](https://en.wikipedia.org/wiki/Froude_number#Walking_Froude_number) of its hip height and
  its speed, and its steps run on the clock of the distance that it covers, which keeps the feet planted.
- A pet can't fly or swim. When its player takes off, it crumbles into petals where it stands, and it forms
  again beside them after the landing. It leaves in the same way at the water's edge, once the water at its
  player or at the pet is 25 cm deep, and comes back where it is less than 10 cm (`PetWades`). Putting it on
  and taking it off looks the same, in the times of a mount (`MovePets`, `client/render/renderer.cc`).

![A Drakeling turns to petals on the grass as its owner takes off](screens/pet-petals.webp)

- It walks in a straight line, through trees and walls, and stands on the ground or on the floor its
  player stands on.

## Mounts

A mount is an item worn in the mount slot, and X gets on it and off it. The Chestnut Horse costs 600
gold at the Merchant and in the website shop. It walks at 2.2 m/s, as a player does on foot, and runs at
8.4 m/s, 1.8 times as fast as a player runs.

- The client sends `Input`'s `ride`, and `World::Ride` answers it. The speeds come from the item, and
  the client's prediction reads them from its own copy of the item, which keeps the two in step.
- Riding is refused in towns, in Campus Martius and while swimming, and entering one of them ends the
  ride. A blow, a swing or a skill ends it too.
- Getting on is refused in a duel, and for 10 seconds after a blow to or from another player
  (`World::kNoMount`), which keeps both sides of a guild war on foot while they fight. A duel that starts
  takes both players off their mounts.
- The mount is among what its player is `wearing` for as long as they ride, and the clients draw the
  body with the player on its back.
- The body leans with the slope under it while the rider stays upright.

![A character gets on a horse that is still forming from petals](screens/mounting.webp)

Getting on takes a little over a second on the clients, while the speed on the server changes at once.

| Step | Time | Constant in `client/render/renderer.cc` |
|---|---|---|
| Petals gather round the rider's feet | 0.35 s | `kGathering` |
| The mount forms from them under the rider | 0.9 s | `kMountForming` |
| The rider rises into the saddle | 0.3 s after the mount starts to form, for 0.4 s | `kGettingOnFrom`, `kGettingOn` |
| On the way off, the rider comes down as the mount crumbles into petals | 0.35 s | `kGettingOff` |

## Flying

A mount whose item has `wings` flies in the lands with a `ceiling` ([World](world.md#flight)), which are the
Meadows and the Ashlands. The Griffin has them, for 2400 gold at the Merchant and in the website shop. It flies
at 9 m/s, climbs at 4 m/s and sinks at 6 m/s, and on the ground it runs at 7.4 m/s, slower than the horse. Space held through the top of a jump opens the wings, and from there Space climbs,
V sinks and the walking keys fly ahead. Without a key the mount glides to a stop and beats its wings slowly to keep its height.

![A player rides the Griffin over the meadows, below the floating islands](screens/griffin.webp)

```
  height   jump      wings
              . - ' ------ Space climbs ------ - - - .
           .                                          ' V sinks .
  0 ----+----------------------------------------------------------+----
      Space                                                     landing
```

- `Fly` and `Move` in `server/world/air.h` have the wings beside the jump and the fall (`Air::wings`), and the
  client predicts a flight with the same code. The input is the keys alone, and the speeds are the item's.
- A mount with wings doesn't leave the ground in water deeper than 0.5 m (`wades`), and its rider goes ashore
  first. The horse jumps there as before.
- A mount lands where V takes it down to a place to stand on. Without V it stays 1 m above the ground, and it
  keeps that distance to deep water, trees, walls and roofs with V as well (`Soar`).
- The town has a lowest height for flyers (`Terrain::LowestFlight`), 4 m above its highest roof. It rises to
  that from the ground over the 20 m outside the wall, and lifts a rider who comes in lower.
- The climb fades out over the last 14 m below the `ceiling`.
- A rider in the air can drink a potion, but can't attack, use a skill, craft, fish or get off.
- Melee and blows with a `low` don't reach a rider higher than 2 m. A skill of a monster without a `low` does,
  within its range in a straight line (`Shoots`). A monster whose attacker flies out of its reach heals and
  walks home, as it does from a swimmer.
- A blow ends the ride, and the fall that follows doesn't hurt. Getting on takes both feet on the ground, and
  waits for the end of a fight with another player, as with other [mounts](#mounts).
- Other solids that a rider passes over are described under [Jumping](movement.md#jumping).
