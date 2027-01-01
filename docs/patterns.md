# Patterns in the code

Parts of the code follow design patterns that books and articles describe under a name. The table has
the ones that a reader of the description would recognize here, and the sections it links to say how
the code uses them and where it differs. A chapter is one of
[Game Programming Patterns](https://gameprogrammingpatterns.com/contents.html) by Robert Nystrom, which
is free to read online. An article is one of GeeksforGeeks on the
[Gang of Four patterns](https://www.geeksforgeeks.org/system-design/gang-of-four-gof-design-patterns/),
which are those of the book Design Patterns by Erich Gamma, Richard Helm, Ralph Johnson and John
Vlissides.

| Pattern | Where it is in the code | About the pattern | Read more |
|---|---|---|---|
| Game Loop | `Server::Tick` at a fixed step with `NextTick` (`server/world/tick.h`), `App::Frame` (`client/app/app.h`) at the step of the frame, and `LocalConnection::Poll`, which fits fixed steps into a frame | [chapter](https://gameprogrammingpatterns.com/game-loop.html) | [Lands](worlds.md#lands), [A frame of the client](frame.md#a-frame-of-the-client) |
| Update Method | `World::Step` (`server/world/world.h`), which has the players and the monsters act for the time that has passed, through functions of the world | [chapter](https://gameprogrammingpatterns.com/update-method.html) | [Near and far](monsters.md#near-and-far) |
| Command | `protocol::Input`, which `Inputs` (`server/world/inputs.h`) queues for its tick and `Prediction` (`client/net/prediction.h`) replays, as a message that the server carries out | [chapter](https://gameprogrammingpatterns.com/command.html), [article](https://www.geeksforgeeks.org/system-design/command-pattern/) | [Your own moves](networking.md#your-own-moves-before-the-server-answers) |
| Event Queue | `MainLoopQueue` (`client/platform/main_loop_queue.h`), which brings answers from other threads to the main loop, and the Redis stream that `Events` (`server/telemetry/events.h`) adds to and the recorder reads | [chapter](https://gameprogrammingpatterns.com/event-queue.html) | [Logging in from the client](accounts.md#logging-in-from-the-client), [Analytics](monitoring.md#analytics) |
| Type Object | `monsters::Kind` and `items::Item` from `data/`, which a `Monster` and a stack in a bag point to by id | [chapter](https://gameprogrammingpatterns.com/type-object.html) | [Content](content.md) |
| Component | The bosses and towers of `Field` (`server/world/field.h`), which are entities in an EnTT registry | [chapter](https://gameprogrammingpatterns.com/component.html) | [The field](worlds.md#the-field) |
| Spatial Partition | `CellGrid` and `Cells` (`server/world/cells.h`), a grid of 32 m cells, filled again each tick | [chapter](https://gameprogrammingpatterns.com/spatial-partition.html) | [What each player gets](networking.md#what-each-player-gets) |
| Iterator | `CellGrid::Iterator`, which goes through the cells in use | [article](https://www.geeksforgeeks.org/system-design/iterator-pattern/) | [What each player gets](networking.md#what-each-player-gets) |
| Data Locality | `IdMap` (`server/world/id_map.h`), which packs the units in a vector in the order that a tick goes through them | [chapter](https://gameprogrammingpatterns.com/data-locality.html) | [What each player gets](networking.md#what-each-player-gets) |
| Dirty Flag | The Redis sets `players:unsaved` and `items:unsaved` (`server/storage/players.cc`), which mark what MySQL has yet to get | [chapter](https://gameprogrammingpatterns.com/dirty-flag.html) | [Saving players](saving.md) |
| Flyweight | `Undergrowth` (`client/scenery/undergrowth.h`), which draws the plants of a kind as instances of shared meshes | [chapter](https://gameprogrammingpatterns.com/flyweight.html), [article](https://www.geeksforgeeks.org/system-design/flyweight-design-pattern/) | [Undergrowth](scenery.md#undergrowth) |
| Object Pool | `Mixer` (`client/sound/mixer.h`), whose 28 voices play all sounds, where a new one takes a free voice or that of a less important sound | [chapter](https://gameprogrammingpatterns.com/object-pool.html) | [Sound effects](sound.md#sound-effects) |
| State | `Loading` (`client/ui/loading.h`), a state machine of four stages, as an enum and a switch | [chapter](https://gameprogrammingpatterns.com/state.html), [article](https://www.geeksforgeeks.org/system-design/state-design-pattern/) | [The loading screen](interface.md#the-loading-screen) |
| Facade | `Physics` (`client/physics/physics.h`), which stands in front of Jolt Physics | [article](https://www.geeksforgeeks.org/system-design/facade-design-pattern-introduction/) | [Pieces that fall off monsters](figures.md#pieces-that-fall-off-monsters) |
| Adapter | `LocalConnection` (`client/net/local_connection.h`), which gives a `World` in the client the interface of a `Link` to a server | [article](https://www.geeksforgeeks.org/system-design/adapter-pattern/) | [Offline](web.md#offline) |
| Builder | `HouseBuilder` (`client/scenery/houses.cc`), which directs the steps of a `Carpenter` (`client/scenery/carpentry.h`) | [article](https://www.geeksforgeeks.org/system-design/builder-design-pattern/) | [Houses](buildings.md#houses) |
