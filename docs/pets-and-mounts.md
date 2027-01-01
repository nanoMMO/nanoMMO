# Pets and mounts

Pets and mounts are [items](items.md) with a slot apiece, which the Merchant and the website shop sell for
aurei. A pet follows its player, while a mount carries them.

## Pets

A pet is an item worn in the pet slot, which follows its player and adds nothing to a fight. The
Merchant sells pets for aurei, in the Meadows behind the market stall and in the Ashlands, and the
website shop sells them at the same prices.

![Three players cross the square with their pets, a Kitten, a Drakeling and a Bone Pup](screens/pets.webp)

| Pet | Body | Height | Price |
|---|---|---|---|
| Kitten | Wildcat | 0.55 m | 150 aurei |
| Bone Pup | Bone Hound | 0.7 m | 250 aurei |
| Drakeling | Ash Drake | 0.8 m | 500 aurei |

- A click on the Merchant lists what it sells. The client sends `Input`'s `buy` with the NPC id and the
  item id, and `Townsfolk::Buy` checks that the player is in reach, takes the aurei and puts one in the bag.
  Too few aurei or a full bag greys the Buy button, whose tooltip gives the reason. `Townsfolk::Buy`
  refuses such a purchase with a chat line, and leaves the aurei where they were.
- Pets move between players through trades, as other items do, once they're out of the slot.
- The server sends the pet among what its player is `wearing`, and each client moves the pet
  (`Heel`, `client/figures/animator.cc`), which costs a byte a player and puts it in slightly
  different places on two screens.
- A pet keeps 1.1 m behind its player and matches their speed, with 1.5 m/s more for each meter that it
  has fallen behind, up to 10 m/s. It sets off once a player who stands still is 2.1 m away, and is back
  behind them at once from more than 15 m, as after a teleport.
- `/pet` ([Emotes](chat.md#emotes)) calls the pet to 0.95 m from its player, who turns to it (`TurnToPet`),
  kneels and strokes its head. The pet plays the idle of its rig of the kind `PETTED`
  ([Idles](characters.md#idles)), and up to nine hearts of about 25 cm pop up over it and rise by a meter.
  The server knows the emote alone. The way of the pet and the turn of the player are up to the clients,
  which show the player at the server's yaw again afterwards. Beside an animal of a town, the hand goes to
  [that animal](npcs.md#petting-an-animal).

  ![Two players kneel beside a kitten and a drakeling, with red hearts rising over the pets](screens/petting.webp)

- It trots with diagonal pairs of legs, and gallops from 2.7 m/s. Its rig is made for the slow walk of a
  monster, which would have the legs of a kitten at six times their pace beside a walking player.
  `KeepingUp` (`client/figures/strides.cc`) gives it longer strides in place of faster ones, by the
  [Froude number](https://en.wikipedia.org/wiki/Froude_number#Walking_Froude_number) of its hip height and
  its speed, and its steps run on the clock of the distance that it covers, which keeps the feet planted.
- A pet stays away while its player rides or flies. It crumbles into petals where it stands as the mount
  appears, and forms again beside them once they are off the mount and on the ground. A pet can't swim either,
  and it leaves in the same way at the water's edge, once the water at its player or at the pet is 25 cm deep,
  and comes back where it is less than 10 cm (`PetWades`). Putting it on and taking it off looks the same, in
  the times of a mount (`Pets`, `client/figures/pets.h`).

![A Drakeling turns to petals on the grass as a horse forms under its owner](screens/pet-petals.webp)

- It walks in a straight line, through trees and walls, and stands on the ground or on the floor its
  player stands on.

## Mounts

A mount is an item worn in the mount slot, and X gets on it and off it. The Chestnut Horse costs 600
aurei at the Merchant and in the website shop. It walks at 2.2 m/s, as a player does on foot, and runs at
8.4 m/s, 1.8 times as fast as a player runs.

- The client sends `Input`'s `ride`, and `World::Ride` answers it. The speeds come from the item, and
  the client's prediction reads them from its copy of the item, which keeps the two in step.
- Riding is refused in towns, in Campus Martius and while swimming, and entering one of them ends the
  ride. A blow, a swing or a skill ends it too.
- Getting on is refused in a duel, and for 10 seconds after a blow to or from another player
  (`World::kNoMount`), which keeps both sides of a guild war on foot while they fight. A duel that starts
  takes both players off their mounts.
- The mount is among what its player is `wearing` for as long as they ride, and the clients draw the
  body with the player on its back.
- The body leans with the slope under it while the rider stays upright.
- The `tack` of the item, its saddle, bridle and reins, goes over the body as parts (`Tacked`,
  `client/figures/mounts.cc`), and a wild animal of the same body is without it. A body with a `blend`, as the
  horse and the Griffin have, takes limbs and balls into
  [its skin](monsters.md#creatures-on-their-own-rigs), which leaves shells, sheets and plumes for tack.
- The saddle of the Griffin lies between its wings, which cover all but the pommel when they are folded.
- The reins run from the bit, or from rings at the corners of a beak, up through the fists and in a loop between
  them. A gallop pitches the horse under an upright rider and moves the fists by up to 5 cm against it, which the
  length of strap in them covers.

![A character gets on a horse that is still forming from petals](screens/mounting.webp)

Getting on takes a little over a second on the clients, while the speed on the server changes at once.

| Step | Time | Constant in `client/figures/summons.h` and `mounts.cc` |
|---|---|---|
| Petals gather round the rider's feet | 0.35 s | `kGathering` |
| The mount forms from them under the rider | 0.9 s | `Summons::kForming` |
| The rider rises into the saddle | 0.3 s after the mount starts to form, for 0.4 s | `kGettingOnFrom`, `kGettingOn` |
| On the way off, the rider comes down as the mount crumbles into petals | 0.35 s | `kGettingOff` |

## Flying

A mount whose item has `wings` flies in the lands with a `ceiling` ([World](world.md#flight)), which are Candlemere,
the Meadows and the Ashlands. The Griffin has them, for 2400 aurei at the Merchant and in the website shop. It flies at
9 m/s, climbs at 4 m/s and sinks at 6 m/s, and on the ground it runs at 7.4 m/s, slower than the horse. It stays up
for 90 seconds before it has to land. Space held through the top of a jump opens the wings, and from there Space
climbs, V sinks and the walking keys fly ahead. Without a key the mount glides to a stop and beats its wings slowly to
keep its height.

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
- At less than 1.3 m over deep water and on the move, the client draws the mount with its claws at the
  surface, until it climbs, stops or reaches land (`Skim`, `client/figures/animator.cc`). This happens in the
  client over water, and not over lava.
- The town has a lowest height for flyers (`Terrain::LowestFlight`), 4 m above its highest roof. It rises to
  that from the ground over the 20 m outside the wall, and lifts a rider who comes in lower.
- The climb fades out over the last 14 m below the `ceiling`.
- Wings tire over the seconds that the item `lasts`, and a tired mount goes down as with V held, whatever the keys
  say (`Tire`, `server/world/air.h`). The rider gets a chat line and stays in the saddle. Where the mount can't
  land, such as over deep water, it goes on at the lowest height until it can.
- A mount recovers on the ground, in 30 seconds from the most tired (`rest`, [Flight](world.md#flight)), and its
  wings open again once a tenth is back. Getting off or a teleport doesn't change how tired it is. It isn't saved,
  which means that a new login starts with a rested mount.
- A rider in the air can drink a potion, but can't attack, use a skill, craft, fish or get off.
- Melee and blows with a `low` don't reach a rider higher than 2 m. A skill of a monster without a `low` does,
  within its range in a straight line (`Shoots`). A monster whose attacker flies out of its reach heals and
  walks home, as it does from a swimmer.
- A blow ends the ride, and the fall that follows doesn't hurt. Getting on takes both feet on the ground, and
  waits for the end of a fight with another player, as with other [mounts](#mounts).
- Other solids that a rider passes over are described under [Jumping](movement.md#jumping).

![A Griffin with its claws in the sea off the Meadows, and its rider with the reins in hand](screens/griffin-skimming.webp)
