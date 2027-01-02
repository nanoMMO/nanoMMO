# Algorithms in the code

Parts of the code run algorithms and data structures that *Algorithms, 4th Edition* by Robert
Sedgewick and Kevin Wayne teaches. The table has where they are, in the order of the book. A section
is a page of the [book's site](https://algs4.cs.princeton.edu/home/) and a program is the Java code there
for the algorithm, both of which are free to read. The docs that the last column links to say what
the game uses the algorithm for.

Several rows are functions and containers of the C++ standard library. The standard says what they do,
and the rows name the algorithm that both libstdc++ and libc++, the libraries of GCC and Clang, use
for it.

| Algorithm | Where it is in the code | About the algorithm | Read more |
|---|---|---|---|
| Knuth shuffle | `Playlist` (`client/sound/jukebox.h`), which puts the songs of a round in order with `std::shuffle` | [program](https://algs4.cs.princeton.edu/11model/Knuth.java.html) | [Music](sound.md#music) |
| Queue | `Inputs` (`server/world/inputs.h`), which keeps a player's inputs in a `std::deque` until their tick, the oldest first | [section](https://algs4.cs.princeton.edu/13stacks/), [program](https://algs4.cs.princeton.edu/13stacks/Queue.java.html) | [Your moves](networking.md#your-own-moves-before-the-server-answers) |
| Points in a grid | `Cells` and `Around` (`server/world/cells.h`), which put units in cells of 32 m and look for those near a place in the cell it lies in and the eight around that one | [section](https://algs4.cs.princeton.edu/92search/), [program](https://algs4.cs.princeton.edu/13stacks/Grid.java.html) | [What each player gets](networking.md#what-each-player-gets) |
| Mergesort | `std::ranges::stable_sort` in `Ranked` (`client/ui/battle_board.cc`), which keeps factions with equal scores in the order of their ids, and the merge alone in `Remembered::Follow` (`server/net/remembered.cc`), which finds the units that came into view and went out of it | [section](https://algs4.cs.princeton.edu/22mergesort/), [program](https://algs4.cs.princeton.edu/22mergesort/Merge.java.html) | [Score](factions.md#score), [Only what's changed](networking.md#only-whats-changed) |
| Quicksort | `std::ranges::sort` in `UnitsIn` (`server/net/serialized.cc`), which puts the units in view in the order of their keys | [section](https://algs4.cs.princeton.edu/23quicksort/), [program](https://algs4.cs.princeton.edu/23quicksort/Quick.java.html) | [Only what's changed](networking.md#only-whats-changed) |
| Priority queue in a binary heap | `std::priority_queue` in `Paths::Find` (`common/terrain/paths.cc`), with the squares to visit next, and `std::partial_sort` in `NearestLights` (`client/scenery/undergrowth.cc`), for the 48 lights nearest to the player. `Chooser::FitWholes` (`server/net/budget.cc`) takes the units that a client is owed most off one until the budget is spent | [section](https://algs4.cs.princeton.edu/24pq/), programs [MinPQ](https://algs4.cs.princeton.edu/24pq/MinPQ.java.html) and [TopM](https://algs4.cs.princeton.edu/24pq/TopM.java.html) | [Walking by yourself](worlds.md#walking-by-yourself), [Undergrowth](scenery.md#undergrowth), [A million pairs a tick](networking.md#a-million-pairs-a-tick) |
| Selection | `std::ranges::nth_element` in `Interpolation::Wanted` (`client/net/interpolation.cc`), for the third longest wait of 80, and `BarFor` (`server/net/budget.cc`), which counts in place of partitioning, for the places that a client is owed most | [section](https://algs4.cs.princeton.edu/25applications/), `select()` in the [program](https://algs4.cs.princeton.edu/23quicksort/Quick.java.html) | [A budget for each client](networking.md#a-budget-for-each-client), [Everyone else](networking.md#everyone-else-a-moment-in-the-past) |
| Binary search in an ordered array | `IdMap` (`server/world/id_map.h`), with an array of ids beside one of units, and `History::At` (`server/world/history.cc`), for the two moments around a time | [section](https://algs4.cs.princeton.edu/31elementary/), [program](https://algs4.cs.princeton.edu/31elementary/BinarySearchST.java.html) | [What each player gets](networking.md#what-each-player-gets), [Blows where the attacker saw them](networking.md#blows-where-the-attacker-saw-them) |
| Red-black tree | `std::map`, such as the tables of `Content` (`common/content/content.h`), which `ClientHash` goes through in the order of their ids | [section](https://algs4.cs.princeton.edu/33balanced/), [program](https://algs4.cs.princeton.edu/33balanced/RedBlackBST.java.html) | [Client hash](content.md#client-hash) |
| Hash function | `ClientHash` (`common/content/content.cc`), which is FNV-1a, and `Hash` (`common/terrain/noise.cc`), which ends in the last steps of MurmurHash3 | [section](https://algs4.cs.princeton.edu/34hash/) | [Client hash](content.md#client-hash), [The island](island.md) |
| Hash table | `Units` (`server/net/serialized.h`), an `absl::flat_hash_map` with the units of a tick by their keys | [section](https://algs4.cs.princeton.edu/34hash/), [program](https://algs4.cs.princeton.edu/34hash/LinearProbingHashST.java.html) | [What each player gets](networking.md#what-each-player-gets) |
| Breadth-first search | `Unreachable` (`common/content/graph.cc`), through the `shortestPath` of smollerGraph, and the test `Castle.HasAWayOnFootToEachOfItsRooms` (`common/content/castle_test.cc`), which goes out from the bridge half a meter at a time | [section](https://algs4.cs.princeton.edu/42digraph/), [program](https://algs4.cs.princeton.edu/42digraph/BreadthFirstDirectedPaths.java.html) | [Checked as a graph](content.md#checked-as-a-graph) |
| Directed cycle | `Cycles` (`common/content/graph.cc`), which looks for a shortest path from a recipe back to an item that it takes | [section](https://algs4.cs.princeton.edu/42digraph/), [program](https://algs4.cs.princeton.edu/42digraph/ShortestDirectedCycle.java.html) | [Checked as a graph](content.md#checked-as-a-graph) |
| Dijkstra's algorithm | `Paths::Find` (`common/terrain/paths.cc`) and `StoreyPaths::Find` (`common/terrain/storey_paths.cc`), in the form of A* | [section](https://algs4.cs.princeton.edu/44sp/), [program](https://algs4.cs.princeton.edu/44sp/LazyDijkstraSP.java.html) | [Walking by yourself](worlds.md#walking-by-yourself) |
| B-tree | The indexes of the MySQL tables, kept by InnoDB, such as the one of the items' serials (`db/V13__trades.sql`) | [program](https://algs4.cs.princeton.edu/62btree/BTree.java.html) | [Copied items](anti-cheat.md#copied-items) |
| Counterclockwise test | `Distance` (`common/content/buildings.cc`), which measures how far a gate, a campfire or an NPC is from a building, with 0 for one that is inside | [section](https://algs4.cs.princeton.edu/91primitives/) | [Checks](world.md#checks) |
| Convex hull | `Physics::Shape` (`client/physics/physics.cc`), which has Jolt Physics build one around a piece of a monster | [section](https://algs4.cs.princeton.edu/99hull/), [program](https://algs4.cs.princeton.edu/99hull/GrahamScan.java.html) | [Pieces that fall off monsters](figures.md#pieces-that-fall-off-monsters) |

## Where the code differs from the book

- A* is Dijkstra's algorithm with an estimate of the distance left added to the priority of a square,
  which visits the squares toward the goal first. `Paths::Find` works out the neighbors of a square as it
  gets there, where the book builds a graph of edges beforehand. A square that turns out to be nearer
  goes into the queue again and the old entry is skipped later, as in `LazyDijkstraSP`, while the
  [DijkstraSP](https://algs4.cs.princeton.edu/44sp/DijkstraSP.java.html) of the same section changes
  the entry in the queue. The search ends at the goal or after 40,000 squares.
- `Inputs` holds five inputs of a player at most and drops the oldest for a sixth, where the queue of
  the book grows.
- `Grid` looks for pairs of points in a cell and the eight around it, as `Around` does. A player is
  sent the units of 25 cells, the one they are in and two out in each direction. The section goes on
  to kD trees, which suit points that crowd together in places.
- `std::ranges::sort` is an introsort, which partitions as quicksort does, goes over to heapsort when
  the partitions stay lopsided and sorts short runs by insertion. `std::ranges::nth_element` partitions
  too and goes on in the part that the wanted place falls in, as `select()` does.
  `BarFor` looks for the value that `select()` would return by halving the range of values, and goes
  through the numbers once for each half.
- `std::ranges::stable_sort` sorts short runs by insertion and then merges them. `Remembered::Follow`
  goes through the keys in view and those of the last world at once, both in order, and moves the runs
  that are in both to their new places.
- `std::partial_sort` keeps the nearest lights so far in a heap with the furthest on top, which a nearer
  one replaces, as `TopM` does with the largest transactions.
- `IdMap` is `BinarySearchST` in C++, with `std::ranges::lower_bound` in place of `rank()`.
- The nodes of a `std::map` link to their parents, while the `RedBlackBST` of the book is a
  left-leaning tree with links to the children.
- FNV-1a combines a byte with the hash by exclusive or and multiplies by a prime, modulo 2^64, where the
  book multiplies the hash of a string by 31 and adds a character. The client and the world compare
  their hashes of the content, and `Hash` turns a seed and a place into a random number for the noise
  and the trees. Both are uses of a hash function outside a table.
- `absl::flat_hash_map` keeps the entries in one array, as `LinearProbingHashST` does. It compares the
  slots of a group at once by seven bits of their hashes and goes on to the next group by quadratic
  probing.
- smollerGraph finds a shortest path by two breadth-first searches, one from each end, until they
  meet.
- `ShortestDirectedCycle` keeps the shortest cycle of a graph, while `Cycles` lists one for each item
  that leads back to a recipe that takes it.
- A page of an InnoDB B-tree is 16 KB unless configured otherwise, where `BTree` splits a node at four
  children. The section about B-trees on the site is still to be written, which is why the row
  links to the program alone.
- `Distance` takes the sign of the cross product for a place and the sides of a building, as `ccw()`
  does for three points. A place on the same side of all of them is inside.
- Jolt builds hulls in three dimensions with Quickhull, while `GrahamScan` works in the plane.
