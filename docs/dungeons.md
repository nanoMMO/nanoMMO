# Dungeons

A land with `dungeon: true` has a copy per party ([Lands](worlds.md#lands)). With `stages` in the land's entry of
[the world file](world.md) it also has goals that follow each other, and doors that open as they are cleared. The
Crypt is the one dungeon for now, a building under the ground between a gatehouse and the hall of a king.

## The Crypt

The plan is a [castle](castles.md) with `buried: true`, 66 m wide and 200 m long. The way goes north from the gate.

```
  gatehouse =1= gallery --- maze =2= bell chamber =4= hounds' passage --- nave
                   |
                   +--- rats' chapel, weavers' chapel, grotto, ossuary

  =n=  a gate that opens once n stages are cleared
```

| Stage | Goal | Cleared by | What opens |
|---|---|---|---|
| 1 | Speak with the sexton | Talking to the Sexton in the gatehouse | The gate to the gallery and the side rooms |
| 2 | Light the braziers in the maze | The four braziers, in an order of the players' choice | The gate to the bell chamber |
| 3 | Defeat the Bell Ringer | The boss of the bell chamber | |
| 4 | Toll the bells, from the smallest to the largest | The four bells of the chamber, in order | The gate to the passage and the nave |
| 5 | Defeat the Buried King | The boss of the nave | |

The Sexton and the size of the bells tell the order. A bell out of turn silences the others and wakes four Crypt
Skeletons around it. The dead return to the `back` of the current stage, which moves along with the players.

## Stages

??? note "common/content/dungeon.proto"

    ```protobuf
    --8<-- "common/content/dungeon.proto"
    ```

`Delve` (`server/world/delve.h`) keeps the stage of a copy, and `World::Explore` follows it once per tick.

- A stage has one of `meet`, `kill` and `devices`. A kill or a device counts for all players inside, whoever did it.
- A door of the castle with `after: 2` is shut until two stages are cleared. `GroundsOf` makes the terrain and the
  paths once per number of cleared stages, which all copies of the dungeon share, and `Delve::Advance` changes the
  copy to the next one. Shut doors stop walkers, sight and the paths of monsters by the same walls as the rest of
  [a castle](castles.md#storeys).
- The monsters that a stage asks for get their health as it starts, with `per_player` of the base health on top for
  each player inside beyond the first.
- Monsters that a wrong device wakes are gone once they are dead. The others are back after three minutes
  (`World::kRoomStaysClear`), and the two bosses stay dead for as long as the copy is open.
- Riding is off in dungeons (`World::CanRide`).

## Devices

A device is a brazier or a bell that players use with F from up to 3 m (`kDeviceReach`).

| Step | Where |
|---|---|
| The client finds the nearest one of the stage that isn't in use | `DeviceBy` (`common/content/dungeon.h`), `App::DeviceNear` |
| It sends the number in `Input.use`, 73 | `App::OfferKey` (`client/app/hud.cc`) |
| The server checks the stage, the distance and the walls between | `Delve::Use` |
| The player's part of each update has the state in `Dungeon` | `Delve::Shown`, [`World.dungeon`](networking.md) |

A stage has up to 32 devices, one per bit of `Dungeon.lit`.

## On screen

- `Mechanisms` (`client/scenery/castle/mechanisms.h`) draws what moves, which is the gates on their way up in 3.2 s,
  the fire of the lit braziers with their light, and the swing of a bell. The rest of the castle is one mesh.
- A buried castle is drawn without the land, the sea, the sky and the weather. The rooms get their light from
  torches, candles and braziers, which `Bake` keeps per corner of the mesh. `Firelight` turns it into
  [pools of warm light](castles.md) with blue stone between them.

  ![The nave of the king in the Crypt, with braziers at the door, torches along the walls and the king at the far end of a purple carpet](screens/crypt-nave.webp)

- `AddWornFloor` (`client/scenery/castle/worn_floor.h`) lays the rooms with flags in slightly bent rows, by the code
  that lays the streets of a town. Gravel and a few plants of the biome take the places where flags are gone
  (`FlagsGone`), most of them along the walls.
- A room with `wild` is a cave (`client/scenery/castle/cave.h`), where the plants of the biome grow away from the
  walls and the doors.
- `DrawDungeonBoard` (`client/ui/battle_board.h`) shows the time that is left with the goal of the stage under it,
  and how many of the devices or kills are done.
- Gates, fires and bells are heard from their place in the room, by sounds from code (`client/sound/devices.h`).
  A bell of 0.6 m rings at a higher pitch than one of 1.5 m.
- The map shows the floor plan of the rooms, without the land around them. The full map opens on all of it.

## Checks

`CheckStages` (`common/content/dungeon.cc`) refuses stages in a land that isn't a dungeon with a castle, a stage
without one kind of goal, a kill without a count, more than 32 devices, a device or a `back` that is in no room, a
bell without a size, and a door with an `after` beyond the number of stages. `Dungeon.*` in
`common/content/dungeon_test.cc` also walks a path to each goal through the doors that are open by then.
