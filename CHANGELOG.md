# Changes

What changed in each version of nanoMMO, the newest first.

A version is MAJOR.MINOR.PATCH, from `project()` in `CMakeLists.txt`. While the major version is
0, each episode's code is a minor version, 0.59.0 for episode 59's, and a patch fixes one without
changing what the client and the servers say to each other. The login server lets in a client with
the same major and minor version, and turns the others away.

## 0.118.80 (2027-01-01)

The Merchant sells all items, health comes back slowly outside of a fight, and the browser version loads in less time
and with less memory. The clients and the servers have to be updated together, since the content of the two has changed.
The database stays as it is.

Items

- The Merchant has all 85 items, in the Meadows and in the Ashlands, in tabs for weapons, armor, clothes, pets and
  mounts, supplies and materials. What stacks can be bought 1, 5 or 10 at a time
  ([The Merchant](docs/npcs.md#the-merchant)).
- The Wooden Maul is a new weapon for two hands. It costs 45 aurei, which makes it the cheapest way to the skills that
  need both hands.
- Weapons say their damage, their swing and their reach, in the shop and in the tooltips of the bag.
- All loot has one soft sound.

Fights

- Health comes back outside of a fight. It starts 10 seconds after the last blow or the end of a hunt, and takes
  90 seconds from no health to full health ([Recovery](docs/combat.md#recovery)).

World

- Light and shadow lie on snowy roofs and on hills without the edges of triangles showing.

Interface

- The texts about friends, the party and the guild are in Thai.

Speed

- On a first visit in Chrome, the loading screen shows 0.9 seconds after opening the page and the town after
  5.5 seconds, measured on an Apple M4 Pro without the download
  ([In a browser](docs/performance.md#in-a-browser)).
- The page needs 430 MB of memory in the Meadows, where it needed 718.
- The client builds clothes when somebody first wears them, which halves the start of the renderer and takes 80 MB off
  the graphics memory.

Downloads

- The README of the Linux client has `libopengl0` in the install command, without which the client doesn't start on
  a system that lacks it.

## 0.118.79 (2027-01-01)

The Crypt is a dungeon with rooms, doors and two bosses, the factions fight from walled forts, and the game can be
played from the keyboard or with a gamepad, with the interface read aloud. Blows can miss or be critical hits, players
sit down on benches, and griffins fly over Candlemere. The clients and the servers have to be updated together, since
the content of the two has changed. There is one new migration, `V26__friends.sql`.

Downloads

- The clients for Windows, macOS and Linux start at nanommo-live.nenuadrian.com in place of localhost, and come with the
  certificate of the authority there. A client that has logged in elsewhere keeps that address.

Story

- Three quests follow The Standing Glass, with a clockwork carrier that takes bread to forty houses that are gone and a
  fourth cinematic ([The main story](docs/quests.md#the-main-story)).
- Each of the three heralds has a quest about the Fault, of which a character does one. Turning it in closes the other
  two ([The heralds' quests](docs/quests.md#the-heralds-quests)).
- The first cinematic plays at the first start of the client, before the login
  ([The prologue](docs/cinematics.md#the-prologue)). The rest of it starts straight out of the loading screen.
- The corruption is drawn as solid black squares, on the ground and on animals.

The Crypt

- The Crypt is a building under the ground, 66 m wide and 200 m long, with a gallery, a maze, a bell chamber and the
  hall of a king. The five goals follow each other, and gates open as they are cleared
  ([The Crypt](docs/dungeons.md#the-crypt)).
- The players who share a copy of it are in one party for as long as they are inside, with their health at the left.
- Up to nine bots go along, and the others stay in the town.

Fights

- A blow misses in 5% of the cases and is a critical hit in another 5%, with 1.5 times the damage. Items and monsters
  change both with accuracy, dodge and critical chance ([Combat](docs/combat.md)).
- Earthsplitter and Skyrend take a weapon in both hands, and Tempest Flurry and Woodpecker take one in each hand. All
  four do about a fifth more damage ([Weapons that a skill takes](docs/skills.md#weapons-that-a-skill-takes)).
- Players who are struck light up, rock and give way as monsters do.
- Your hits on other players show like those on monsters, in white and in gold for a hard one. The numbers of fights
  further off shrink and fade.
- Players who can be attacked carry crossed swords over their heads.
- Fighters in a crowd stand apart, and players move out of a large monster that they stand in.
- A dash is part of a walk and goes on into it.
- Heavy blows throw out rays, ribbons and a pillar of light. The stones and the dust of a skill have the color and the
  light of the ground under them.

Campus Martius

- The base of a faction is a walled fort of 44 by 40 m with one gate, a yard and a platform over the back
  ([Forts](docs/island.md#forts)).
- The bosses of the standards stand on platforms with stairs on four sides, inside a force field that has to be broken
  first ([Barriers](docs/factions.md#barriers)).
- A Guardian sends out three small ones each 30 seconds for the faction that holds the standard
  ([Small guardians](docs/factions.md#small-guardians)).
- The towers are solid, and their stones lie in courses.
- The floor is cracked rock between plates of volcanic glass that mirror the fires.
- The board of a battle has the factions under each other by score.
- The lobbies are square halls with columns.

Guilds, parties and friends

- Founding a guild costs 500 aurei ([Guilds](docs/guilds.md)).
- The members of a guild at war are in one party for as long as the war lasts, a board shows a match between the two
  guilds, and both hear the result at the end ([Guild wars](docs/guilds.md#guild-wars)).
- A list of friends shows who plays and where ([Friends](docs/friends.md)).
- A click on another player opens a menu to whisper, trade, duel, invite them or add them to the friends.
- The Party, Guild and Friends pages list the players nearby.

Characters

- All characters start in a Plain Jacket. The pick of a shirt color is gone, and the old shirt becomes the jacket.
- The Greatsword, the Halberd and the Crystal Staff are held in both hands and take the off hand as well. Their damage
  is 8 higher, which makes up for the second weapon. The Greatsword is 1.75 m long in place of 2.2 m.
- The two shields are tall boards, the Ash Shield and the Bone Shield, with the ids, stats and recipes of before.
- People are 9 cm taller, with narrower faces and smaller heads and hands. Fingers close round what a hand holds.
- Hair lies in locks, with six more styles to pick from.
- Cloth, leather and steel each wear in a different way ([How an item looks](docs/items.md#how-an-item-looks)).
- Weapons on the back hang from a leather strap.
- Players stand in one calm way without fidgets, and so do the characters of the login.
- Hoods are cut as cloth, and skin no longer shows through trousers and jackets, also in the water.
- The uniforms of the factions have no headwear.

Moving

- Players make room for each other as they walk and stand ([Soft collision](docs/movement.md#soft-collision)).
- Players sit down on benches, chairs and thrones with F ([Sitting down](docs/movement.md#sitting-down)).
- Griffins fly in Candlemere, over the castle and the lake. Low over water they trail their claws, and the rider spreads
  the arms.
- A drag of the ground with the left button and the arrow keys turn the camera. W, A, S and D walk.

World

- All rooms of the houses are furnished, with the goods of the trade behind the signs of the shops
  ([Furniture](docs/buildings.md#furniture)).
- Trees and bushes carry leaves, firs carry needles, and trees stand in groups of one species
  ([Leaves on the trees](docs/scenery.md#leaves-on-the-trees)).
- The rock of the hills is cracked blocks with turf between them, and one wind moves the grass, the plants and the
  trees.
- Days are darker with lit lamps, nights have light and dark parts, and a storm changes the light of the land.
- Fireworks go up over Kindlewick by night and over Campus Martius at all hours from 31 December to 6 January
  ([Shows over the lands](docs/sky.md#shows-over-the-lands)).
- A peaceful brontosaurus grazes outside the north gate of Kindlewick.
- Townsfolk wear the clothes of their trade, and turn their heads to who comes near.
- Scrolls of parchment and gold hang over quest givers.
- Horses and griffins have a saddle, a bridle and reins.
- Rats, hounds, cats and three more animals lie down as they die, and bodies crumble in the color of their coats.
- The rooms of the castle have shadows, and hooded statues stand where there was armor.
- The pools under the falls are level, with foam where the water comes in.
- Players can pet Marmalade, the cat of Kindlewick ([Petting an animal](docs/npcs.md#petting-an-animal)).
- The clockwork violinist and dancer stand on tall pedestals.
- A waterfall between the camera and the player thins out.

Interface

- The coins of the game are called aurei ([Loot and aurei](docs/items.md#loot-and-aurei)).
- Windows, tooltips, the bag and the full-screen menu are on dark charred wood.
- The names of items, skills and quests are in the gothic font of the titles, and speech and stories are in a serif.
- A skill that is ready has an ember light on the hotbar, and health is blood red.
- The tabs of the menu stand in a column at the left, with Party on Y, Guild on G and Friends on L. Cmd or Ctrl and a
  number go to a tab.
- F talks to the nearest person, and the windows of NPCs open beside them.
- Merchants and trainers show what they have in rows, with a line on what an item or a skill does.
- One page makes both spells and skills out of moves, in place of `/design`.
- The figure on the character page fits the height of the page and turns with a drag.
- A blow that lands while the menu is open crosses the screen as the cut of a brush.
- The Map shows the coordinates under the pointer beside those of the player, in meters from the middle of the land.
  Water is blue and lava is red on the maps.
- The compass shows in all lands, with a switch in the settings.
- The camera rises before it comes closer indoors, climbs a wall behind the player, and goes back out without a jolt.
- Stats for nerds works out the last blow and the delay as formulas ([Stats for nerds](docs/frame.md#stats-for-nerds)).
- The arrows at the edges of a list scroll it, and a tap on a trackpad counts as a click.
- The logo is in the middle of the login, with errors in a box below it.
- Thai is in the list of languages, with a font for the letters ([Thai](docs/translations.md#thai)).
- About has anshii360, bugzee567, Thakonkert and umarcodes among the contributors.
- Game masters have `/restart`, which starts the quests of a player over, and `/aurei` in place of `/gold`.

Accessibility

- Tab, the arrows and Enter reach the menu and the windows, R picks a target, and players choose their keys
  ([Accessibility](docs/accessibility.md)). Trading and sorting items still take a mouse.
- A gamepad plays the whole game ([A gamepad](docs/accessibility.md#a-gamepad)).
- Read aloud speaks the control with the focus, what NPCs say and the target
  ([Read aloud](docs/accessibility.md#read-aloud)).
- Less motion takes away shakes, zooms and flashes.
- The interface grows to 200%, with more contrast on request and two sets of colors for color blindness.
- Running and walking can go on after one press, and the camera has a speed and a direction to set.

Sounds

- Ten new songs play, four in the lobbies of Campus Martius, three in the battle and one more in guild wars, the Crypt
  and Candlemere ([The songs of a land](docs/sound.md#the-songs-of-a-land)).
- The music gets quieter near the violinist and the bard ([Ducking](docs/sound.md#ducking)).
- Coins ring as metal and potions as glass when they are picked up.

Speed

- Creatures are built behind the loading screen, in about a tenth of the time.
- The client finds the normals of meshes and the light of castles on up to eight threads, and the lands share their
  shaders, which shortens the loading screen.
- A crowd no longer makes the client wait for the graphics card in the middle of a frame.
- A step of a player or a monster looks at what stands close to it in place of the whole land.

Website

- The website of the game is at https://nanommo-live.nenuadrian.com, with the browser client beside it, in the look of
  the game.
- The website ranks guilds by the experience of their members.
- A bar over the browser client says that it is limited and links to the desktop client.
- The website and the docs follow WCAG 2.2 in what axe checks, and tables show as lists on a phone.

## 0.118.78 (2026-12-29)

A fix of the campfires. The version before was tagged without downloads, and all of the changes in it are in this one as well.
The content is that of 0.118.77, and the clients and the servers of the two work together.

Graphics

- The smoke of campfires no longer hides the flames behind shapes with outlines.

## 0.118.77 (2026-12-29)

The story begins, with ten quests and three cinematics, characters have faces, guilds have a bank, and the lands have
their music and a new look. The clients and the servers have to be updated together, since the content of the two
has changed. The migrations `db/V24__faces.sql` and `db/V25__guild_bank.sql` run before the servers start.

Story

- Ten quests lead from the Meadows to the Ashlands ([The main story](docs/quests.md#the-main-story)), some of which ask
  for a visit to a place. The Farmer on the way to the east gate gives the first ones.
- Three cinematics with shots, lines and music play for new characters and in the quests, and can be skipped
  ([Cinematics](docs/cinematics.md)).

Characters

- A character has eyes and a mouth, chosen where it is made. Characters from before get theirs from their id.
- Legs and arms narrow toward the ankle and the wrist, the shoulders are joined to the chest, and an empty hand hangs
  in line with the arm.
- The light on the hair lies on single locks and differs from character to character.
- Cloth, armor, weapons and bones show wear.
- Players wear the uniform of their faction in the battle on Campus Martius as well, in place of a flag over the head.

Moving

- S walks backwards, and with Shift it turns round and runs
  ([Walking and running](docs/movement.md#walking-and-running)).
- The running speed is 5.2 m/s, from 4.66.

Guilds

- A guild has a bank for gold, into which all members pay and from which the leader withdraws
  ([The bank](docs/guilds.md#the-bank)).

Combat

- A player's reach counts to the edge of a large monster, such as the Guardian or the Brood Mother
  ([Girth](docs/monsters.md#girth)).
- The numbers of your damage grow with how hard a hit is and go from gold to red.
- The dust and stones of skills take the colors of the ground that they rise from.
- The Cinder Scorpions are twice as big, and the ten legs of the Guardian and the Warden of Mars stand further apart.

World

- Grass, bare ground and paths vary in color, and broad-leaved trees have four kinds of crown.
- Lava and ooze are slabs of crust that drift on a melt, and the sand and the grass of the Ashlands vary.
- The obsidian of Campus Martius is black and dull.
- All fires burn with the flames of the skills.
- A dungeon closes 20 minutes after the first player goes in, with a countdown at the top left.
- The bots walk to a joined land by road in place of the gate.

Interface

- The Map takes the full width of the screen.
- The hotbar and the health bar are hidden while a player is dead.
- The lines of the events panel start at the left, and the panel is as tall as the chat.

Sounds

- Each land has different songs, with a crossfade between them, and guild wars have songs too. Three songs are new.
- Steps on stone are a low knock without a ring, the steps of a crowd are quieter, and the grass of the Crypt sounds
  like grass.

## 0.118.76 (2026-12-29)

Players can make a skill out of moves, area skills show at each monster that they hit, and the browser version pastes,
takes input methods and is sharp on a Retina screen. The clients and the servers have to be updated together, since
the content of the two has changed.

Skills

- "Design a skill" on the Skills page joins two to five moves, and an element if you like, into one skill
  ([Skills made of moves](docs/skills.md#skills-made-of-moves)).
- A skill keeps the target that it started on. A target picked meanwhile is the one of the next skill.
- Frost Nova, Earthsplitter, Skyrend, Omega Cut and Scorched Earth draw their effects at each monster that they are
  about to hit, up to six of them.
- Strike sends a wave of air about 6 m past the target.

Graphics

- The crystals of Frost Nova are clear ice, with bright edges and white veins.
- The strokes of a hit are drawn in front of the monster that they strike.

Interface

- The experience bar is taller and has a mark for each tenth of the level.

Sounds

- Skeletons, the Bone Hound and the Bone Colossus rattle as they walk, clatter as they are hit and fall into pieces
  that knock and bounce as they die.

Browser

- A paste no longer stops the game, the shortcuts with Cmd work on a Mac, and Backspace works on a touch screen.
- An input method can write Chinese, Japanese and Korean, and the letters show in the game.
- The page is drawn with the pixels of a Retina screen, up to two per point.
- After an error the page says why it stopped and has a button that reloads it. The sound starts with the first key
  as well as with a click.

## 0.118.75 (2026-12-29)

The first skills have new moves and effects. The clients and the servers have to be updated together, since the
content of the two has changed.

Skills

- Thrust, Kick, Strike, Earthsplitter, Frost Nova, Stormcaller, Tempest Flurry, Omega Cut and Psi Cut are reworked
  ([Skills](docs/skills.md)). Frost Nova draws the snowflake with the sword and lands twice, for 60 damage in place
  of 30.
- Searing Arc is Phoenix Arc now, and draws a bird of fire.
- Severing Moon cuts a moon in two, whose halves land for a second hit. It takes the place of Cyclone, which is gone,
  for the players who knew it.
- Woodpecker is new, with five quick stabs and a lunge. The Trainer in Kindlewick teaches it.
- Pushes are about 0.4 of what they were, and move a monster by 1.5 m at most until it has stood for 2 s, however many
  players hit it ([Pushes and throws](docs/skills.md#pushes-and-throws)).

Graphics

- Frost, burns and cracks stand up from the ground and follow it.
- The wave of a shock no longer draws dark rings on the ground.

Tools

- The content viewer ignores spaces around a search.
- The browser version greets visitors in the console with the address of the code.

## 0.118.74 (2026-12-29)

The Meadows have a larger floating island with Wild Griffins on it, the wall of Kindlewick is square, and the sky
has one kind of cloud. The clients and the servers have to be updated together, since the content of the two has
changed. Clients of this version play on servers of 0.118.73.

Meadows

- A floating island 132 m long hangs north-east of the town, 100 m over the sea. Wild Griffins and Grove Stags live
  on it and on two of the smaller islands ([Where they live](docs/monsters.md#where-they-live)). A Wild Griffin is
  level 5, with the skill Talon Strike.
- A monster of an island goes home and heals when the attacker jumps off.
- Kindlewick stands inside a square wall with rounded corners, where the wall was a circle
  ([The town's wall](docs/buildings.md#the-towns-wall)).
- The round islet off the coast is gone.

Movement

- Players slide along walls that run at an angle, and around trunks and turned buildings, where they stopped before.

Menu and map

- The tabs of the menu are spread over the whole width and have icons ([The menu](docs/interface.md#the-menu)).
- The menu stays shut while the player is dead. A key made the screen flash there.
- The map leaves the monsters out. The button that shared your place is gone, and `/loc` in the chat still shares it.
- Full screen is among the graphics settings, in the menu and on the login screen.

Login

- The links under the login spread over the width of it. The version stands next to About, which opens the credits
  ([The login screen](docs/interface.md#the-login-screen)).

Graphics and sound

- All clouds are round with two flat tones, from the banks at the horizon to the low ones over the sea
  ([One kind of cloud](docs/sky.md#one-kind-of-cloud)).
- Rain, drops and the fountain are made of noise without notes in it ([Water](docs/sound.md#water)).
- Idle characters no longer look up at the sky.
- A client that ran for hours could stop with "QuadTree: Out of nodes!" from Jolt Physics, which is fixed.
- Return Cut sounded eight seconds too long in Linux builds without optimization, which is fixed.

Storyteller

- The Storyteller uses a language model trained for nanoMMO, which tells about the lands of the game
  ([The storyteller](docs/ai/storyteller.md)).
- It is off until a server names one in `NANOMMO_STORYTELLER_HOST`, since the image downloads PyTorch and the model.
  Servers that had it running need the setting and the `stories` profile now
  ([Turning it on](docs/ai/storyteller.md#turning-it-on)).

Monitoring

- The game dashboard of Grafana shows what players craft, fish and harvest, added by henilShah110
  ([Monitoring](docs/monitoring.md)).

Machine learning

- A Bone Hound and a skeleton learn to walk as the spider did, with a reward for the place of each foot, and a
  stopped run can go on ([Reinforcement learning](docs/ai/reinforcement-learning.md)).
- The trained models are on the Hugging Face Hub ([Trained models](docs/ai/models.md)).

Docs

- The docs are the home page of the website, with a page about the story.
- `skills/nanommo` is a skill for coding agents that helps with playing, running a server and contributing.

## 0.118.73 (2026-12-29)

The same game as 0.118.74, tagged without downloads, since a test didn't compile with GCC.

## 0.118.72 (2026-12-28)

The Griffin gets tired. The clients and the servers have to be updated together, since the content of the two has changed.

Mounts

- A Griffin stays in the air for 90 seconds, and then sinks and lands even while Space is held. The rider stays in the
  saddle and reads about it in the chat. Over deep water it goes on a meter above the surface until it can land
  ([Flying](docs/pets-and-mounts.md#flying)).
- It recovers on the ground in 30 seconds, and the wings open again once a tenth is back. Getting off or a teleport
  doesn't change how tired it is, while a new login starts with a rested one.
- The thin line under the health shows a rider how much flight time is left.
- The content has both numbers, as `lasts` of a mount's wings in `data/items.txtpb` and `rest` of a land's flight in
  `data/world.txtpb`.

## 0.118.71 (2026-12-27)

Players who wait for Campus Martius wear the uniform of their faction, the towers there break into stones, and the chat
reaches players on both sides of the gate. The map takes the whole screen. The clients and the servers have to be updated
together from 0.118.69, since the content of the two has changed. Clients of this version play on servers of 0.118.70.

Campus Martius

- In a lobby, players are seen in the uniform of their faction, with the emblem on the back of the cloak. Weapons,
  shields, pets and mounts stay as they are, and the stats come from what a player really wears
  ([Factions](docs/factions.md#campus-martius)).
- A tower loses stones and crystals as it is hurt. When it is taken, the rest breaks apart and tips over, away from the
  last blow. The client works this out with Jolt Physics, for show ([Towers](docs/factions.md#towers)).
- A tower that falls has a rumble of about four seconds ([Collapsing towers](docs/sound.md#collapsing-towers)).
- The floors of the lobbies and the courts of the castle are laid in the same cobbles as the town, and their columns are
  courses of beveled stones. More ivy grows on the castle.

Chat

- World chat, guild chat, whispers and mutes work between a world and the Campus Martius beside it. They reached the players on the
  other side at their next login until now ([Between instances](docs/chat.md#between-instances)).

Map and names

- The map takes the whole screen under the tabs and fades out toward the edges. Joined lands are no longer cut off at the
  sides ([The map and the minimap](docs/interface.md#the-map-and-the-minimap)).
- The name of a plant or a crystal stands over it, small and with the F key, in place of the box over the hotbar and the
  card at the pointer ([Harvesting](docs/crafting.md#harvesting)).

Skills

- Omega Cut replaces Sigma Cut, which was almost the same skill with less damage. A character who knew Sigma Cut has Omega
  Cut from the next login, in the same slot of the hotbar.

World

- Waterfalls are closed at their sides, where a gap showed between the front and the back
  ([How water runs](docs/shaders.md#how-water-runs)).
- The lava sea of the Ashlands keeps the plates when it is seen from afar, and cools down to a dark crust toward the water
  of the Meadows.
- The long dark wedges that lay on paths beside the shade of a cloud are gone.

Bots and monitoring

- With joined lands, the bots of a town also spend time in the lands next to theirs, and walk there and back.
- Grafana has a dashboard for the queues in Redis ([The queues in Redis](docs/monitoring.md#the-queues-in-redis)).

Docs and builds

- [Anti-cheat](docs/anti-cheat.md) has a page with the checks, the rate limits and what isn't covered, and `AGENTS.md` is
  a guide for coding agents.
- The Mac app builds without the libraries of the servers, which saves the job for Intel Macs about 37 minutes.

## 0.118.70 (2026-12-27)

The same game as 0.118.71, tagged without downloads, since a test failed on x86 processors. The castle grew a little more
or less ivy depending on where it stood in the world, and has the same ivy everywhere from 0.118.71.

## 0.118.69 (2026-12-27)

Players can mine crystals and pick plants, and craft with what they give. Three new skills strike from several places
around the target. The world slows down for a player who dies, and the client says what killed them. A server can run
Candlemere, the Meadows and the Ashlands as one world, which is off by default. The clients and the servers have to be
updated together, since the content of the two has changed.

Harvesting

- Clusters of quartz, obsidian and crypt crystals can be mined with a pickaxe, and foxgloves, fire lilies and glowcaps
  can be picked by hand, with F or a click ([Harvesting](docs/crafting.md#harvesting)).
- Mining and Herbalism are new professions. There are nine new recipes, for two pickaxes, three potions, the Ash Blade,
  the Ash Buckler, the Crystal Staff and the Crystal Sword.
- A resource is an entry in `data/resources.txtpb`, and another one needs no code.

Skills

- Constellation, Skipping Stone and Bamboo Grove flash the player between places around the target, with a blow from
  each, and end with the player back where they started ([Spots](docs/skills.md#spots)).
- Cyclone replaces Whirlwind, which was the same spin with less damage. A character who knew Whirlwind has Cyclone from
  the next login, in the same slot of the hotbar.

Deaths

- The world slows down for three seconds on the screen of the player who died, while their body crumbles. The server
  and the other players carry on at full speed ([Slow motion on a death](docs/networking.md#slow-motion-on-a-death)).
- Under the title stands what killed them, such as the monster, the corruption or the lava.
- A death by fire or lava ends crafting and fishing, which went on after the respawn until now.

Joined lands

- With `NANOMMO_JOINED=1` on the server, players and monsters walk from land to land without a portal. The ground, the
  plants, the light and the weather blend over the borders ([Worlds](docs/worlds.md)).
- The portals between joined lands open once a character has reached the land on foot or by air. The Crypt and Campus
  Martius stay behind theirs.
- The client on a computer draws the joined lands together, and the maps show all three. Browsers and phones still load
  the next land at the border.
- Compose passes the setting on from the shell or from `.env`.

World

- The pools of the floating islands run over the edge into their falls without a gap, and a fall lands in a pool with
  foam and wet earth around it ([Brooks](docs/scenery.md#brooks)).
- A runner who lands on a steep roof, a treetop or a rock slides off it again, which had stopped working when running
  became faster in 0.118.67.
- Campus Martius has blue dust, and steps there sound like rock.

Bots

- The bots of a town come and go with the files of names while it runs, and `NANOMMO_TOWN_FOLLOWERS` limits how many
  follow the filmed player ([Monitoring](docs/monitoring.md)).

## 0.118.68 (2026-12-27)

The browser client shows the world in about half the time and with less memory, and the login screen lets a player
pick the graphics. Running water is drawn in one way, Campus Martius lies under a dark sky, and the land shows from
further away. Clients of 0.118.67 and of this version play on the same servers.

Client

- The login screen has a Graphics panel with the quality, the resolution and the frame rate, which are the choices
  of the Settings tab. Until a player makes one, the client picks for the machine, and it lowers that pick when the
  game runs slowly ([Quality](docs/art-styles.md#quality)).
- Creatures, mounts, hairstyles and the sounds of the weather are made when they're first seen or heard. The most
  memory that building the Meadows takes on a Mac goes from 471 to 333 MB.
- The mouse pointer has the look of the game and shows what a click would do, such as a sword over a monster and a
  speech bubble over an NPC ([The mouse pointer](docs/interface.md#the-mouse-pointer)).
- Text fields are cut by hand, like the buttons, and their foot turns ochre while you type.
- On a Windows laptop with two GPUs, the client asks for the faster one.

Browser

- The world shows after 5.1 s, from 9.3, in Chromium on a Mac, and the page runs at 60 frames a second, from 53.
  The memory peaks at 426 MB, from 612 ([Memory](docs/web.md#memory)).
- The login screen keeps moving while a request to the servers is out.
- The page keeps the settings between visits. After a visit that the browser ended for lack of memory, it starts
  with lower graphics.

World

- Streams, brooks and falls are drawn with the same strokes, which widen the faster the water runs. A fall from a
  floating island bends over the edge and lands in the pool of the brook
  ([How water runs](docs/shaders.md#how-water-runs)).
- Campus Martius has a blue sun in a dark sky, and a floor of the volcanic glass of the walls, where glowing thistles
  and crystals grow.
- The fog of the Meadows is full at 360 m by day, from 150, and the lines of a drawing fade with it.
- The magic over a gate keeps the whole shape when it comes between the camera and the player.

Characters and pets

- A drawn sword crosses in front of the body on the walk and the run.
- A cloak hangs down in the water behind a character who stays in place.
- The hearts over a pet are larger, and the bots of the town pet theirs when the player they follow does.

Code and docs

- The renderer can draw several lands in one frame, which one continuous world needs ([Lands](docs/frame.md#lands)).
- The docs draw the flows of messages, such as using a skill and logging in, and how sound and fireworks are made.

## 0.118.67 (2026-12-26)

Running is half again as fast, the characters are taller with real hands, and the maps show the party alone of
the other players. The clients and the servers have to be updated together, since the speeds and the ground of
the two have changed.

Characters and monsters

- Players run at 4.66 m/s and walk at 2.2 m/s, with steps to match. Monsters, horses, griffins and pets run
  faster with them.
- The four builds are 17 cm taller, with a thumb and fingers on their hands, a flat chin, cloaks down to the
  calves and a cuff on the Plain Shoes.
- The hands of a pose, an emote or a skill sit where they belong on all builds.
- The idle poses with a hand on the hip or the belt, on one leg, and with a brushed sleeve are gone.
- The Greatsword is carried level, which keeps the point off the ground.
- Skeletons have a fifth pair of ribs.

World

- Trees keep clear of the lighthouse and the other landmarks.

Client

- The minimap and the map show the party alone of the other players, wherever the members are in the land
  ([The map and the minimap](docs/interface.md#the-map-and-the-minimap)).
- Text fields are larger, rounded boxes, on the login, in the chat and in the windows.
- The content viewer shows the character alone until a skill or an attack brings in the creature
  ([The content viewer](docs/content.md#the-content-viewer)).

## 0.118.66 (2026-12-26)

The Ashlands are a desert of dunes where the skeletons live, and the animals have the Meadows to themselves.
The spiders and the mantises have a new look, and one window shows a creature, a skill, an item or a land
alone. The clients and the servers have to be updated together, since the content and the ground of the two
have changed.

World

- The Ashlands have rows of sand dunes up to 10.5 m high with a few charred trees between them, in place of
  the dark wood ([Dunes](docs/island.md#dunes)).
- The skeletons and the Bone Colossus moved to the Ashlands. The Meadows have more spiders, stags, boars,
  horses and wildcats, and the first quest of the Guard asks for three spiders.
- Monsters keep 30 m from the gates of a town and 15 m from the wall.
- The brooks under the floating islands have the inks, the ripples and the shadows of the river they run to,
  and turn to foam where they get steep ([Brooks](docs/scenery.md#brooks)).

Characters and monsters

- The Spider has a leaf on the back, eight amber eyes, ankles and fangs, and it bites with planted feet.
- The spiders of bones in Campus Martius walk on ten legs. In a skill, the body rises over the planted feet
  and comes down with the blow.
- The Blade Mantis has thicker legs and larger scythes.
- Creatures are matte, without the edge of light that made pale bones glow.

Client

- `nanommo_client --view data "Woolly Mammoth"` shows one creature, item, skill, emote or land with the
  motions, in slow motion or a pose at a time ([The content viewer](docs/content.md#the-content-viewer)).
- The Skills page has a button for the skill designer, which plays the picked skill and suggests a name.
- The minimap ends at the right edge of the events, and the hotbar sits lower.
- A land takes up to 330 MB less memory once it has loaded, since the client frees the copies of the meshes.

Tools

- The bots of a town at war gather for 9 of each 40 seconds, where they stood for 26 of each 48, and move
  about their camp in that time.
- The world file joins the three outdoor lands into a continent with necks of land between them. The game
  still loads one land at a time ([The continent](docs/world.md#the-continent)).
- The networking page has a table of what goes over TCP, UDP and a WebSocket.

## 0.118.65 (2026-12-25)

Characters arrive beside a large animal where they used to stand inside the body, and titles are sharp on
dense screens. Clients and servers of 0.118.64 work with this version.

World

- Whoever logs in, takes a gate or is teleported onto a monster stands at the nearest free place beside it,
  and monsters that stroll stop short of players ([Room round a monster](docs/monsters.md#room-round-a-monster)).
- A Woolly Mammoth no longer attacks a player who stands exactly where it does.

Client

- Titles and bold text are drawn at the density of the screen, which makes them sharp on Retina displays.

Tools

- `nanommo_cinema` films fireworks in slow motion, with bursts from a text file and sounds made by code
  ([Fireworks](docs/sky.md#fireworks)).
- The bots of a town go home while the player they follow is away, and their keeper can open a battle. They
  build on Windows again.
- The build generates the protocol code again when `protoc` changes.

## 0.118.64 (2026-12-25)

Campus Martius has a larger field with a base per faction and canyons of obsidian between them. The houses
of Kindlewick have rooms with lamps behind their windows and doors that open, waterfalls have a body and
feed a brook, and the flying mount is a griffin. The clients and the servers have to be updated together,
since the content of the two has changed.

Campus Martius and dungeons

- Each faction has a walled base with towers, and canyons lead from one base to the next past the bosses
  that a faction can win over ([The field](docs/worlds.md#the-field)). The bosses are spiders of bones.
- The towers gather magic over their caps and throw it at players who attack them
  ([Towers of Campus Martius](docs/buildings.md#towers-of-campus-martius)).
- The lobbies are taller rooms under a dome, with the flags of the faction between the pillars. Players
  show the emblem of their faction over their heads in place of a name.
- The board of a battle has the title and time in the middle with the emblems, kills and towers below.
- A party shares one copy of a dungeon.

World

- Windows of the town look into rooms with lamps, and doors open for whoever stands at them
  ([Rooms behind the windows](docs/buildings.md#rooms-behind-the-windows)).
- Waterfalls have a round lip, depth and foam. Those of the islands turn to mist on the way down, and a
  brook runs from where they land to the river ([Brooks](docs/scenery.md#brooks)).
- Lamps and shop signs swing in the wind, a cat walks round the town, and a skeleton plays the lute in the
  court of the castle.
- A biome can have a winter, in which rain falls as snow and lies on the trees
  ([The weather](docs/sky.md#the-weather)). The lands come without one.
- The gates to other lands stand free on their paving, without steps or pillars.
- Grass and plants keep their places round the player, and fallen trunks stay round from afar.

Characters and monsters

- Mounts form from petals and leave in petals ([Mounts](docs/gameplay.md#mounts)). The griffin replaces the
  White Crane and doesn't take off from water.
- Pets walk with steps that fit their size and wait in petals while their owner flies or swims. A
  skill has the player pet theirs ([Pets](docs/gameplay.md#pets)).
- Skeletons have a skull with a jaw and teeth, and walk with a bent back.
- The target has one mark, a crystal that turns over it and breaks when it dies.

Client

- The browser client opens on the login screen with our server filled in, and plays the songs, which it
  downloads one at a time ([Online, through the gateway](docs/web.md#online-through-the-gateway)).
- After a restart of the servers the client says what happened and goes back in with the same character, and
  a client that needs the new version says where to get it ([Logging in from the
  client](docs/accounts.md#logging-in-from-the-client)).
- The settings have one choice for the quality of the picture, and the other art styles are gone.
- Frames show at even times, the camera shakes less, and shadows keep the hue of what they fall on.

Servers

- MySQL and the logins run on a separate thread beside the tick
  ([The threads of a world server](docs/servers.md)).
- Players in a browser count under their address towards the limits on logins and new accounts, where
  before the gateway hid it ([Accounts](docs/accounts.md)).
- `NANOMMO_GATEWAY_BIND` keeps the port of the gateway to the machine it runs on, for one behind a proxy with HTTPS,
  and `NANOMMO_GAME_MASTERS` names the game masters of a release
  ([From a release](docs/deployment.md#from-a-release)).
- The servers log a level, a time and the place in the code with each line, and Docker keeps 30 MB of
  the lines per container.
- Redis is at 8.12.1 and Consul at 2.1.1.

## 0.118.63 (2026-12-23)

The game looks like a woodblock print, and the players jump, dash, swim and fly. Kindlewick is a larger
town with crooked houses, a fountain and clockwork figures, islands float over the Meadows, and a
strange corruption marks some creatures and patches of ground. The clients and the servers have to be
updated together, since the messages and the content of the two have changed.

Controls

- Space jumps ([Jumping](docs/gameplay.md#jumping)), and the normal attack moved to the first slot of
  the hotbar. Skills moved one key along, which puts the old slots 1 to 9 on the keys 2 to 0, while the
  row with Shift is as it was.
- V dashes on land, as does a double tap on a movement key ([Dashing](docs/gameplay.md#dashing)), and it
  dives in deep water ([Swimming](docs/gameplay.md#swimming)). A swimmer in lava burns.
- The Merchant sells the White Crane, a mount that flies ([Mounts](docs/gameplay.md#mounts)). On the
  wings Space climbs and V sinks. Campus Martius, duels and the 10 seconds after a blow between players
  refuse mounts.
- F picks up what monsters drop, which lies on the ground until then
  ([Drops on the ground](docs/figures.md#drops-on-the-ground)).
- The gates to other lands stand outside the town, and a key or a click takes a player through.

World

- The village has houses, lanes, shops and a clock tower built from data
  ([Buildings](docs/buildings.md#buildings)), with walls three times as high and three wooden bridges over
  the river. Guards and townspeople walk rounds, and a clockwork violinist plays in the square.
- Candlemere is a new land with a castle, whose floors and stairs players walk and fight on. A position
  on the wire has a storey for this.
- Islands to land on float over the Meadows ([Floating islands](docs/scenery.md#floating-islands)).
- Corrupted creatures are stronger, corrupted ground hurts, and a few standing glasses show the world as
  wireframes for ten seconds ([Corruption](docs/scenery.md#corruption)).
- New players start with a quest that has them meet the people of the town.
- Monsters stand in larger camps, chase whoever hurt them, and drop pieces of their bodies as their
  health falls, which Jolt Physics moves.

Look and sound

- The Settings have a choice of art styles, with the woodblock print as the default and the look from
  before as Original ([Art styles](docs/art-styles.md#art-styles)).
- Skills, the interface, the maps and the logo are drawn anew. One full-screen menu with tabs holds the
  windows, and items show as their models.
- Characters come from presets, and wear hooded suits, sets of armor, cloaks and pets. Weapons not in
  use go on the back or the hip.
- Blows, steps, swimming, dashes and the violin sound from code
  ([Sound effects](docs/sound.md#sound-effects)).
- N shows stats for nerds ([Stats for nerds](docs/frame.md#stats-for-nerds)).

Guilds and bots

- A leader answers an ask for a guild war in a window, and the score of the war and the time left show at
  the top of the screen ([Guild wars](docs/gameplay.md#guild-wars)).
- The bots of a town stand in uneven groups, go about the Meadows in turns, fight guild wars on a field
  west of the town and join faction battles ([Monitoring and load](docs/monitoring.md)). Their keeper
  brings those who are far away to the heralds before a battle.
- Players of all levels fight in Campus Martius with the health and damage of level 20
  ([Campus Martius](docs/gameplay.md#campus-martius)), and the heralds send players there until the last
  minute. The towers are of stone with the banners of their faction.

Network and builds

- Worlds go out as their changes alone, with a place sent apart from the rest of a unit
  ([Networking](docs/networking.md)). With 106 bots round a player, a client gets 18 KB a second where
  it got 45 to 55.
- The client draws everyone else 60 to 150 ms in the past, by what the link needs.
- Releases have clients for Windows and for Macs, beside Linux and the server.

## 0.118.62 (2026-12-21)

The Merchant sells cloaks, which hang from the shoulders as cloth and blow with the wind
([Cloaks](docs/gameplay.md#cloaks)), and a horse, which runs twice as fast as a player
([Mounts](docs/gameplay.md#mounts)). What the servers refuse shows in the chat too, in red. The clients
and the servers have to be updated together, since the content of the two has to match.

- `SLOT_BACK` and `SLOT_MOUNT` are two new slots on the character screen. An item goes on the back when
  the look has a `cloak`, and in the mount slot when it has a `mount`.
- X gets on the mount in the slot and off it, with `Input`'s `ride`. Towns and Campus Martius refuse it,
  and a blow, a swing or a skill ends the ride. Touch screens don't have a button for it yet.
- A player's speed is a `Pace` that the server and the client's prediction read from the mount.
- A monster's body with a `blend` has one skin over all parts, which bends with up to four bones. The
  stag, the boar and the mammoth have one, as does the Wild Horse, a new monster of the Meadows, which
  walks, gallops and grazes.
- Creatures on four legs lean with the ground under them, and a gait's `fold` turns the hooves back in
  the air.
- A refusal answers what the player asked for, such as buying, picking up, crafting, trading,
  teleporting or talking too fast, and shows in the All and Server tabs. A chat line carries `refused`
  for this. Loot, and what a full bag leaves behind after a kill, stay in the Events window.
- Buy is grey with a full bag, as it was with too little gold, and the tooltip gives the reason.
- The keeper of a town of bots stands still, and the `bring` command moves the streamer to a place.

## 0.118.61 (2026-12-21)

The code has about a third of the comments it had. One takes a line, or two where the reason needs
it, and says what the code can't, and the tests have none. The programs are the same, as is what the
client and the servers say to each other.

- The API reference leaves out what has no comment now, and the page of the test helpers is gone.

## 0.118.60 (2026-12-21)

The logo is a brighter cut, whole letters of gold with a few deep cracks and embers burning in the
last ones, in place of the one that blew away as dust ([The logo](docs/interface.md#the-logo)). What
the client and the servers say to each other stays as it was.

- `scripts/logo.py` draws the fire in the cracks and the glow, and the picture is 0.75 MB.

## 0.118.59 (2026-12-21)

The game has new music, nine orchestral and chamber songs in place of the track from Pixabay,
which it plays in a shuffled order ([Music](docs/sound.md#music)). What the client and the servers
say to each other stays as it was.

- The songs are in `client/assets/music`, in git and in the downloads, since they're ours, made with
  the open model ACE Music v1 Flash. The web page and the APK leave them out for their size, 19 MB.
- `Playlist` shuffles the `.ogg` files of the folder, each once a round, and the client loads a song
  as it starts. Adding a song is putting the file in the folder.
- The film tool's shots name the song under them with `song`, or have the first in name order.
- The Sound page no longer credits the old track.

## 0.118.58 (2026-12-21)

Players can have a pet, a Kitten, a Bone Pup or a Drakeling, which is worn in a pet slot and
follows the player where everyone sees it, and the Merchant in town sells them
([Pets](docs/gameplay.md#pets)). The clients and the servers have to be updated together, since a
client of 0.118.57 has no pets in the content and stays out of a world that has them.

- `SLOT_PET` is a seventh slot, under the off hand on the character screen. The bag, trades, the chat
  links and what's saved handle a pet as they handle gear.
- A pet is an item whose look has a `pet`, the body of a monster and a height. Each client moves the
  pets it sees after their players (`Heel`), walking and running in their gait, and the bag shows a
  pet turning, as it shows a weapon.
- NPCs can sell items for gold, with `sells` in `data/npcs.txtpb` and `Input`'s `buy`. A click on the
  Merchant opens a window with what there is, and the website shop sells the pets at the same prices.
- The content check refuses a pet without a height or with a body the monsters file doesn't have, and
  something sold that doesn't exist or has no price. The content graph counts what NPCs sell as a way
  to an item.
- A bot whose quest asks for a kind of monster picks one of those it sees at random, where all bots
  went for the nearest, which spreads them over the land.

## 0.118.57 (2026-12-21)

The game has a logo, carved gold letters that crack and blow away as dust, over the login and on a
loading screen that is now plain dark, and both the loading screen and the death screen show a tip
([The logo](docs/interface.md#the-logo), [The loading screen](docs/interface.md#the-loading-screen)).
What the client and the servers say to each other stays as it was.

- `scripts/logo.py` draws the logo from Cinzel Bold, and the client ships the picture in `images`,
  beside `fonts` and `po`, on computers, in browsers and on Android.
- The loading screen shows the logo standing still in place of the name proclaimed letter by letter
  over the embers, which stay on the login screen.
- The loading screen has fourteen tips on the game and the death screen seven on staying alive, in
  English and Romanian, another one each time (`client/ui/tips.h`). A touch screen leaves out those
  about keys.
- The Help window says that a monster glows before the skill lands, where it still spoke of a shape
  filling on the ground.

## 0.118.56 (2026-12-20)

Space and the skills at one foe wait for a target, and a run up to one goes round the trees, rocks
and walls in the way, while the characters that follow a player in a stream's town fight beside
them and keep to their places round them without jostling ([Strike](docs/gameplay.md#strike),
[Monitoring and load](docs/monitoring.md#monitoring-and-load)). The shadows of a low sun stay within
about twice the height of what casts them, and fade as it sets
([Post-processing](docs/shaders.md#post-processing)). What the client and the servers say to each
other stays as it was.

- With nobody picked, Space doesn't swing, as Strike's effect hurts one foe, and the server drops a
  swing or a skill at one foe before it calls off a walk or a craft (`NeedsTarget`). The hotbar
  shows the swing in red then, as it did the other skills at one foe, and the client sends neither.
- A swing or a skill at a target out of reach runs the player along the shortest way over the
  walkable squares when a straight line to it crosses something they can't walk through, found
  again each half second as the target moves.
- A bot following a player fights the monster they swing at, hit or are hurt by, with a swing and
  now and then a skill, and follows again once the fight is over (`tools/bot/follow.h`).
- Near the place it has round them, a follower slows as it arrives and stands still within half a metre,
  where it went past the place and back before, and from further off it asks the world to walk it
  up to them round what's in the way. A bot out hunting uses the skills it has on the monster it hunts,
  where before it used them at random as it wandered.
- The sun's shadow map is cast from no lower than 27° above the horizon, along the sun's way across
  the ground, where a sun 3° up drew shadows nineteen times as long as what cast them. The light
  and the shading of faces still follow the real sun, and the shadows fade smoothly from about
  15° down to about 3°.

## 0.118.55 (2026-12-20)

The loading screen has the login screen's embers rising through the dark, and the code keeps more
of Google's C++ style guide, with includes in the guide's order and clang-tidy checking the
`google-*` rules ([Code style](docs/checks.md#code-style)). What the client and the servers say to
each other stays as it was.

- The loading screen draws the login screen's backdrop where it drew the colour of the land's sky,
  and the embers rise on from where they were there.
- The ten statics with a destructor that clang's `-Wexit-time-destructors` found are held in
  `absl::NoDestructor`, which leaves them standing while the program exits, as the guide asks, and
  clang-tidy turns the warning on for new ones.
- `.clang-format` sorts includes in the guide's blocks, putting other libraries' headers, such as
  `<imgui.h>` and absl's, in a separate block between the standard library and the project's,
  and cpplint checks that order. `scripts/format.sh` lays out the C++ files changed since the last
  commit.
- The translations live in `client/assets/po`, and the web, iPhone and Android ports in
  `client/ports`.

## 0.118.54 (2026-12-20)

The land a player arrives in, a level they reach and the words of a death are proclaimed across the
screen in Cinzel Decorative, while guards keep the gates of the Meadows, the merchant stands at the
market stall and the heralds round the watchtower ([The interface](docs/interface.md#the-interface),
[NPCs](docs/npcs.md)). Campfires set players on fire, and the town's
wall and the gates' pillars stand in players' way. The chat grows dice, map marks, tabs, a menu on
names, a field that remembers and completes, the last lines for players who log in and word of the
guild coming and going ([Chat](docs/gameplay.md#chat)), while the player's frame sits round the
hotbar and the emotes go on it as skills. The NPCs and emotes files change, which the client hash
covers, while the input, the chat lines and the world change too, which needs the client and the
servers of this version together.

- A proclamation's letters rise in one after another over a dark band, a rule with curled ends is
  drawn out under them, and a gleam crosses them before the whole drifts up and fades. "The
  Meadows" comes with the world's name under it once the loading screen lifts, "Level 5" with the
  character's name, and "Carpe diem" stays while the player is dead.
- Two gate guards, a new kind of NPC with a halberd, stand 1.5 m outside the palisade beside the
  posts of each of the four ways in, facing out along the road, with a line to say when clicked. An
  NPC's spawn can stand by a way in, which places it where the seed puts the wall.
- The merchant stands behind the market stall, facing over the counter, and the three heralds stand
  round the open watchtower at the north-west of the town, facing the square.
- An NPC that teaches nothing and gives no quests opens a window with the lines it says.
- The loading screen proclaims nanoMMO with Loading under it, in the same letters, where it showed
  the world's name and then the land's, and the gleam comes round again while it stays up. It stays
  up at least 2.1 s, which lets the words come in whole before it fades, however soon the land is
  built.
- A player who walks into a campfire catches fire, which hurts them by 5 at once and 5 a second
  while they stay and for 3 s after, and flames lick up them. The world sends afflictions with
  players and monsters, burning and chilled, which the client shows on a monster burning from a skill
  as well.
- The palisade stands in players' way, as a stone wall does, leaving the four ways in open, and so do
  the four pillars of a gate.
- The crystals of a gate light the platform and the ground round it in their colour, softly by day
  and more by night.
- `/roll` and `/roll 20` roll from 1 to 100 or 1 to 20 on the server, which tells the players
  nearby, out of the chat bucket.
- `/loc`, or the share button under the map, puts where the player stands into the line as a mark
  such as "[Meadows 12, -40]", which the server fills from where they stand. A click on it pins it
  on both maps and on the compass, until the player reaches it or clicks it again.
- A click, a right-click or a long press on a name in the chat opens a menu to whisper to, trade
  with, duel, invite to the party or report that player.
- The chat has tabs for all lines, the guild, whispers and the server's lines on the row of the close
  button, with counts of unread lines, and a line with the player's name lights up gold with a
  chime. The size is kept, and a setting shows when each line was said.
- Up and Down in the chat field bring back the last 20 lines sent, and Tab finishes a command, an
  emote or a name of a player nearby or in the guild as far as the matches agree.
- The server keeps the last 50 lines of world chat and of each guild in Redis, which a player reads
  faded under "Earlier" on logging in, and a whisper to a character who is offline waits a day for
  them.
- The guild hears "Arthur came online." and "Arthur went offline.", and a player who logs in reads
  who of their guild is online.
- The player's portrait sits left of the hotbar with their level, and their health and experience
  over the slots, while the party keeps the top left. A target's frame shows the face, as a
  player's does, in place of an icon.
- The skills window lists the emotes under the skills, and they go on the hotbar as skills do, which
  strikes them from there. The menu's list of emotes is gone.
- Tooltips stand clear of the pointer, where under an interface scale of one ImGui put them under it.
- A player walks right up to a wall, a building or the sea in their way, within a millimetre or two,
  where a step stopped short, which left the server and the client apart and drew the player shaking
  against it.

## 0.118.53 (2026-12-20)

Trees come in species and wear decorations, which the world file names once and uses by name
([Trees and decorations](docs/world.md#trees-and-decorations)). The Christmas tree of the Meadows'
square is a fir that wears the file's fairy lights, baubles, gold star and presents, firs grow wild
in the Meadows and fill their old wood, and the Crypt grows firs alone. The world file changes, which
the client hash covers, so the client and the servers need this version together.

- `species` give each kind of tree a shape, a `fir` of tiers of boughs or a `broadleaf` that the
  seed grows, and a town plants one as a `tree` building, with parts that take the place of the
  species'. The `christmas_tree` building is gone.
- `decorations` are stars, strings of lights, baubles and presents. A building of any kind wears
  them by name, with the parts it gives in their place, or describes one without a name, and the
  Meadows' roofed watchtower wears a gold star bigger than the fir's. Lights and baubles hang on a
  fir alone.
- A land's `wild` species, and the old wood's, are weights that each tree rolls a separate die for,
  which leaves the trees' places and sizes as they were. A wild fir takes the species' numbers times
  the size and stands on a bare trunk lifted until the lowest boughs are 10 m up, out of the
  camera's view of a player, as a broad-leaved tree's leaves are.

## 0.118.51 (2026-12-20)

Falls drop down a notch cut into their cliff, the town in the Meadows grows, and the windows of the
interface fade when they're left alone ([Falls](docs/island.md#falls),
[The interface](docs/interface.md#the-interface)). The ground of the lands changes with the falls and
the town, which the client and the servers build from the same code, so both need this version.

- A fall drops down a notch cut 2.5 m back into the cliff, 2 m wider than the stream on each side,
  whose walls hide the edges of the falling water from the sides. The stream runs in a bed 0.4 m
  under the hill's top, which sinks into a gorge 0.9 m deep over the last 5 m before the lip, with
  the water a little over the middle of the bed and the edges under the banks, and it leaves the lip
  at 2 m a second.
- The palisade of the Meadows stands about 28 m out, where it stood 22 m out, bulging a little under
  a fifth further out or in, with the buildings and campfires a third further from the square. The
  clearing of the Meadows reaches 33 m, which keeps trees out of the town, and the lake, 26 m across,
  lies 52 m out.
- The party panel moves where the title is dragged, and the close button hides it until Y, or until
  someone joins.
- Panels, the hotbar, the frames, the minimap, the quest tracker and the menu buttons fade to half
  after 3 s left alone, and come back when the mouse is over them or something in them is in use.

## 0.118.50 (2026-12-19)

Players say lines to the players around them, which also show in speech bubbles over their heads,
strike emotes, form parties and link items in the chat ([Nearby chat](docs/gameplay.md#nearby-chat),
[Speech bubbles](docs/gameplay.md#speech-bubbles), [Emotes](docs/gameplay.md#emotes),
[Item links](docs/gameplay.md#item-links), [Parties](docs/gameplay.md#parties)), while shadows get soft
edges ([Graphics](docs/shaders.md#post-processing)). The client and the server need this version
together, since the input, the chat line, the player and the world carry new fields, and the emotes
join the content that the client hash covers.

- `/s` and a line say it on `CHANNEL_NEARBY` to the players within two 32 m cells of the speaker,
  which reaches all of them within 64 m, who read it in white. Nearby lines count as `nearby` in
  `nanommo_chat_lines_total`, and offline a `/s` line comes back to the player.
- A line said nearby shows in a bubble over the head of the speaker for 4 s and a quarter of a second
  more per word after the first, wrapped into three rows of up to 30 bytes. The last two lines of a
  player stack, the newest at the bottom, and bubbles shrink from 12 m to 60% at 20 m and hide past
  40 m and behind the camera. "Show speech bubbles over heads" on the Interface page turns them off.
- `/wave`, `/bow`, `/cheer`, `/dance` and `/sit` strike a pose kept as data in `data/emotes.txtpb`,
  played once, looped or held until the player moves, and the players nearby read a sentence such as
  "Adrian waves." in gray in the chat. An Emotes button in the menu lists them, and they play
  offline too.
- `/invite` and `/leave` form parties of up to 40 players, which the world server keeps while they
  stay logged in, and a panel under the player frame shows the name, level and health of the others.
  `NANOMMO_LIVE_PARTY` keeps one party that players join as they log in, which on the stream puts the
  characters of the viewers into Adrian's party.
- Shift and a click on an item in the bag links it in the chat line, in brackets in the colour of the
  rarity, with the tooltip of the bag on hover, and a speech bubble names it in brackets too. The
  server says the line with the stack as the player holds it, in the bag or worn, and refuses the line
  when they hold none.
- Nameplates show health and level over monsters alone, since the target frame and the party panel
  show those of players.
- The ring under a picked monster and the ring at the place a player walks to are gone.
- A dead player who has crumbled into petals leaves without a second burst when they respawn out of
  range or log out.
- Shadows read a 2048 map, where a computer had 4096, through a shadow sampler at 16 points on a
  turning spiral (8 in a browser or on a phone), which gives them an edge about 16 cm wide. Their
  bias follows the depth of the real triangle, and faces turned nearly edge on to the sun fade out of
  the shade, which ends the dark bands on the slopes of hills.

## 0.118.49 (2026-12-19)

Trees take the look of a low-poly autumn tree by Quaternius, and a Christmas tree stands in the
Meadows town square ([Islands](docs/island.md), [Town buildings](docs/world.md#town-buildings)). The
tree is a building of a new kind in `data/world.txtpb`, which players walk round when the client
and the servers of this version play together.

- A tree's trunk flares at the foot over three to five roots and grows in one of three habits,
  forked at the top into two or three leaders, spreading with boughs that reach out wide, or tall
  with leaders that keep close together. Boughs bend upward and often fork into a twig.
- Clouds of leaves sit on the ends of the leaders, boughs and twigs, each a lump of twenty faces with
  one or two smaller ones heaped beside it, flat underneath, mostly in greens, with a few trees in the
  straw, orange or russet of autumn.
- The bark is a plain brown, flat shaded, without the furrows and moss the shader drew on it.
- A tree that stood on a long bare trunk, to keep the leaves 10 m over the ground and out of the
  camera's view, grows up to twice the size and keeps a shorter bare trunk under it.
- The Christmas tree (`christmas_tree`) has five tiers of drooping boughs, bulbs along their ridges
  that glow in their colours and twinkle out of step, brighter at night, baubles under alternate
  tips, a gold star on top and presents round the foot. At night it casts a warm light round it.
- A tree now has about 720 faces, where it had about 230.

## 0.118.48 (2026-12-18)

Players whisper to one another by name, and monsters keep apart, both in their camps and round a
player they fight ([Whispers](docs/gameplay.md#whispers), [Where they live](docs/monsters.md#where-they-live)).
A whisper needs the client and the server of this version together, since the input and the chat
line carry new fields, which older ones leave unread.

- `/w Morgan meet at the gate` sends the line to that player alone, in whichever land of the
  instance they play, which the sender reads in pink as "To Morgan" and Morgan as "From" with the
  name of the sender.
  `/r` and a line answer whoever whispered last. A name that isn't playing gets the sender a notice
  in pink.
- Whispers take tokens from the chat bucket and go through the mutes and the cleaning of other
  lines, count under `whispered` in `nanommo_chat_lines_total`, and reach the log as the two names
  without the text.
- The camps of all kinds in a land share one spread of places, dealt out to the kinds in turn, where
  the kinds took the same first places from the land's seed and stacked eight of them into each of
  the first camps of the Meadows.
- Monsters after players move apart by up to 0.25 m a tick until 0.7 of their mean reach lies
  between them, and those already swinging slide round the player within reach, which rings a
  player with attackers where they used to stand on one spot.

## 0.118.47 (2026-12-18)

Waterfalls, a stream that runs across the top of a hill and falls off the cliff into a pool, all of
the land's sea, so the Meadows' fall is water, the Ashlands' lava and the Crypt's ooze
([The world file](docs/world.md#fields-of-an-island), [Falls](docs/island.md#falls)). The world
file is part of the content the client and the server share, so they need to be of this version
together.

- A land's `falls` give where a fall's lip is, the way it faces, the height, the width of the stream
  and the width of the pool. The terrain lifts a hill with a flat top to the lip's height, cuts the
  stream's bed across it, and digs a pool under the sea at the foot of the cliff, keeping trees and
  rocks off the way.
- The Meadows' fall drops 10 m off a hill on the river's west bank into a pool that runs into the
  river. The Ashlands' drops 12 m of lava down the volcano's flank, and the Crypt's 8 m of ooze off a
  terrace.
- The client draws the stream as a sheet streaked along the flow, slow across the top and fast down
  the fall, with foam on water and crust on lava and ooze. Rings spread on the pool where it lands,
  spray and mist rise off water and sparks off lava, a lava or ooze fall lights the cliff, and the
  rush is heard nearby.
- `ParseWorld` refuses a fall whose height or width is 0, a pool no wider than the stream, or a
  hill and pool that reach the middle, the town, a gate or the lake.

## 0.118.46 (2026-12-18)

Wading leaves rings on the water ([Graphics](docs/shaders.md#post-processing)). The client draws
them alone, so this client plays with servers of 0.118.45.

- A ring spreads where a player, an NPC or a monster steps into the water, another each step it
  takes, lining up behind it into a wake, and a faint one now and then as it stands, stronger in
  deeper water.
- The sea's shader draws them as lines of foam that widen and fade. On lava or ooze it draws them as
  molten cracks through the crust, though the Ashlands and the Crypt keep all out of theirs.

## 0.118.45 (2026-12-18)

Eleven more creatures roam the lands, each made in the content on a separate rig, which brings the
monsters to 24 kinds ([Monsters](docs/monsters.md#creatures-on-their-own-rigs)). The content hash
covers them, so this client and servers of 0.118.45 play together.

- The Meadows have Grove Stags on hooves with antlers that glow green at their tips, Tusked Boars
  with a mane of bristles and burning eyes, Mossback Tortoises with a little tree in blossom on their
  shells, Blade Mantises on four thin legs with two scythes, and three Woolly Mammoths as tall as a
  house, with trunks of five joints, which leave players be until they strike one.
- The Ashlands have Magma Beetles on six legs, three down at a time, with lava along the seam of
  their wing cases, Ash Drakes that spread their wings and roar, and Ash Raptors that run on two legs
  with their heels high.
- The Crypt has Grave Spiders on eight long legs with a glowing skull on their backs, Tomb Centipedes
  that ripple along on eighteen legs in waves from their tails to their heads, and Plague Rats with
  glowing sores.
- Each swings with a different skill, which turns bones by name, a drake's wings or a mantis's
  scythes among them, and the client's tests walk all fifteen rigs.
- The new creatures and their swings have Romanian names.

## 0.118.44 (2026-12-18)

Each land with monsters now has different creatures, made in the content on separate rigs, with
the Cinder Scorpion and the Ember Salamander in the Ashlands and the Bone Hound in the Crypt beside
the Meadows' Wildcat ([Monsters](docs/monsters.md#creatures-on-their-own-rigs)). The content hash
covers their rigs and bodies, so this client and servers of 0.118.44 play together.

- A leg can say which way the knee points, as `bend` in the figure's axes, which a scorpion's eight
  legs and a salamander's four point up and out, their twins on the right out to the right.
- The Cinder Scorpion scuttles on eight legs in a wave from the back legs to the front, holds the
  pincers out and strikes with the sting over the back, flipping belly up as it dies.
- The Ember Salamander trots low on legs out to the sides, swinging the body and tail from side to
  side in a wave, with lava glowing through the cracks along the back, and bites with the body
  behind it.
- The Bone Hound prowls as old bones with a cold light in the skull and between the ribs, clacks the
  jaw as it looks about, and gallops after a player faster than they run, jaws open, to bite.
- The content checks refuse a leg whose `bend` points no way at all, and the client's tests walk
  each monster rig to check that the feet stay where they land and the knees bend the way their legs
  say.
- The new creatures and their swings have Romanian names.

## 0.118.43 (2026-12-18)

A monster can stand on a rig shaped for it, with legs, gaits, idle and death, all in the
monsters file, which lets the content make a creature without a change to the code. The Wildcat is
the first, a tabby on four legs that walks the way a cat does, gallops faster than a player runs and
pounces, and twelve of them roam the Meadows
([Creatures on other rigs](docs/monsters.md#creatures-on-their-own-rigs)). The content hash
covers the new rigs and the monsters' bodies, so this client and servers of 0.118.43 play together.

- A rig lists the `legs`, from the hip, knee and ankle down to the ball of the foot and the tip of
  the toes, and the client walks a figure on as many as the rig has, where it walked a person's two
  before. A front leg of a four-legged creature bends the elbow backward.
- A walk or a run says when the legs land, as shares of the cycle, such as a cat's hind legs at 0
  and 0.5 and the front legs at 0.25 and 0.75, and can hold a `move` that loops over the cycle, such
  as a tail that sways as the cat walks. The players' rig keeps the feet half a cycle apart as
  before.
- A key of a move can turn a bone by name, such as a cat's tail or front legs, beside the 13
  joints of a person, and a figure without that bone stands as it is.
- A monster kind can have walk and run speeds, which the world servers move it at as it
  wanders, chases and goes home, while the client plays the clips faster or slower to keep the feet
  still on the ground. A rig has a height, from which a monster's look scales the body.
- The content checks refuse a rig without legs, a leg on joints that don't hang from one another, a
  gait that lands the wrong number of legs, a move that turns a bone the rig doesn't have, a body on
  a rig that isn't in the file, and a monster whose swing turns a bone the rig doesn't have
  ([Checks](docs/characters.md#checks)).
- The content graph counts a monster's swing as a way to the skill, which a player sees, and that
  keeps Pounce in reach although no trainer teaches it.
- The Wildcat and Pounce have Romanian names.

## 0.118.42 (2026-12-18)

A town in the world file can have buildings, which the client draws in code from a few numbers and
colours each, as it draws the weapons, so that a short can build a village by saving the file while
the client runs with `--watch`. The wall can be a stone wall in place of the palisade. Players and
monsters walk round the buildings, as the server and the client both read the footprints from the
world file. The world file's checks change and the Meadows town is a village now, so this client and
servers of 0.118.42 play together.

- A building is a watchtower, a house, a well, a gatehouse, a windmill, a market stall or a flag,
  at a place in the town and facing a compass bearing. A part it leaves out comes from the first of
  that kind, and the sizes, counts, roof shapes and colours can each be changed, such as a house's
  storeys, each jutting out past the one under it, the pitch, the hipped or gabled roof, the timber
  frame or stone quoins and the windows, a tower's height and roof, or a windmill's sails
  ([Town buildings](docs/world.md#town-buildings)).
- A gatehouse at a way in stands where the wall crosses the way, as wide as the way, and the wall
  stops inside the towers. Elsewhere it stands as an arch over a street.
- The stone wall is laid in courses of blocks over mortar, which follow the bank along the wall,
  with merlons along the top, moss on some blocks and a pier at each side of a way in.
- A windmill's sails turn faster in a stronger wind, and the cloth of the flags and of the
  watchtowers' and gatehouses' pennants flies the way the wind blows, ripples and hangs down in a
  calm. Smoke from the houses' chimneys rises in puffs that swell and drift downwind.
- Windows and arrow slits glow warm with lamplight from dusk to dawn, which the world shader gives
  to colours with the alpha 251.
- The Meadows town has a well, a market stall, a flag, three houses, one of them of two storeys,
  and two watchtowers by the wall, clear of the ways in, the gates, the campfires and the NPCs.
- The world file refuses a building of no kind, a size of 0, a count that kind can't draw, a
  building past the wall, over the middle, on a gate, on a campfire or in another building, and the
  content refuses an NPC standing in one.

## 0.118.41 (2026-12-18)

Spears and other polearms, axes, hammers and maces, and staffs join the sword as weapons the client
forges in code from a handful of sizes and colours in an item's look, and a sword can curve into a
sabre. Seven new weapons use them, from loot and Weaponsmithing recipes. Saving `items.txtpb` while
the client watches it forges a held weapon again at once, as it did a sword. The protocol is
unchanged, while the items file is part of the content hash, so this client plays with servers of
0.118.41, which carry the same file.

- `polearm` in `common/content/items.proto` has a `head` of five shapes (a leaf, a broad blade, a
  spike, a halberd's blade with a hook, a glaive's curved blade), with the length and width, the
  shaft's thickness, a socket, `bands`, a `tassel` and a `butt`, and their colours. `axe` has one or
  two `blades`, the edge's `bit`, `reach`, `beard` and `curve`, a `spike` behind one blade, and a
  wrapped haft. `mace` has a block, a flanged or a spiked `head`, a `size`, `points` and `spike`.
  `staff` has an orb or a crystal `gem` in `prongs`, a shaft of twisted `strands` with `knots`, and
  a `glow`, which lights the gem past white into the bloom. A sword's `curve` bows the blade back
  with a single edge. Sizes are in metres, so a head keeps the same size on a longer shaft. A sword, a
  polearm, an axe and a mace take a `glow` as well, which lights the faces in their edge colour,
  and a mace has an `edge` colour for the points, rims and striking faces.
- A look's `raise` sets how far the hand turns a weapon up from pointing ahead. Without one, a
  sword, an axe and a mace lean 20 degrees down as before, a polearm rises 25 degrees and a staff
  70, standing upright. The bag's picture of a polearm or a staff shows the top 1.3 m.
- `Filled` in `common/content/weapons.cc` gives each part a plain value when the look leaves it
  out, which the client forges from and the content checks go by. The checks refuse sizes below
  zero, counts past a ceiling, such as 48 spikes, a head that leaves less than 10 cm of shaft, and
  a weapon without a length, naming the item and the part.
- The Spear (24), Battle Axe (25), War Hammer (26), Crystal Staff (27), Sabre (28), Halberd (29)
  and Morning Star (30), with their Romanian names. The Spear reaches 2.6 m and the Halberd 2.8 m,
  and the heavier weapons hit harder on slower swings. The Halberd's edge glows a cold blue and the
  Morning Star's points glow as embers do.
- docs/graphics.md says how each weapon is forged and held, and docs/items.md and
  docs/gameplay.md list the looks, the checks, the loot and the recipes.

## 0.118.40 (2026-12-17)

Three sword skills that cut Greek letters in the air, Sigma Cut, Omega Cut and Psi Cut, which the
Trainer teaches beside the skills it taught before. Each lands the blows as the blade swings back
and forth, while a point of light cuts the letter stroke by stroke in front of the player and the
strokes it has passed fade out behind it, before the swing is over. The protocol stays as it was
and MySQL stays at V22, while the new skills, the fx kind and the Trainer's list change the content
hash, so clients and servers are built together.

- A new fx kind, `GLYPH`, draws the Greek capital in the `letter` (`common/content/skills.proto`)
  1.2 m in front of the player and flat to the camera, `size` metres tall with the middle `up`
  metres high. A point of light runs along the strokes at an even speed over all but the last
  0.45 s, and each bit of a stroke is white hot as the point passes and fades out over the 0.45 s
  after it ([Fx](docs/figures.md#fx)).
- The letters are strokes in a box a unit tall, in the order a hand cuts them, in
  `common/content/glyphs.cc`, which has Γ, Δ, Θ, Λ, Ξ, Π, Σ, Φ, Ψ and Ω. `ParseSkills` refuses a
  glyph whose letter isn't one of them, naming the skill, which
  `Skills.RefusesAGlyphOfALetterTheTableHasnt` checks along with a Σ it reads.
- A glyph sounds as a hiss of air along the letter and a run of quick cuts, each a snap and a ring
  a little higher than the one before.
- Sigma Cut (skill 21, a gold Σ) does 40 damage over four blows to each monster in a 120° slice
  2.6 m out, every 12 s. Omega Cut (22, a violet Ω) does 56 over four blows in a 180° slice 3 m
  out, the last knocking them 1.2 m back, every 15 s. Psi Cut (23, a cyan Ψ) does 70 over three
  blows to the target within 2.6 m, the last a cut straight down with a step in, every 16 s. All
  three are from level one, as the other skills are for now, with "Tăietură sigma", "Tăietură omega"
  and "Tăietură psi" as their Romanian names.

## 0.118.39 (2026-12-17)

The map counts the grid lines in whole steps, where it had counted them with a float, which
clang-tidy turns down since adding a step at a time can drift. CI's clang-tidy stage passes again,
which it had failed since 0.118.35. The lines are drawn where they were. This client and servers of
0.118.38 play together.

## 0.118.38 (2026-12-17)

The README's pictures and GIF show the game as it is now, with the interface of 0.118.35, the
weapon trails, motes and colour grades of 0.118.33, and Adrian as the character in the captions in
place of Arthur. This client and servers of 0.118.37 play together.

## 0.118.37 (2026-12-17)

Z turns on a photo mode, which hides the interface and shows the world alone, while the keys and
the hotbar go on working, and Z again brings the interface back. The greatsword forged in the item
short joins the game as an item, and the portrait, the minimap and the hotbar are plainer. This
client and servers of 0.118.36 play together.

- The help window's keys and getting-started.md list Z, with the Romanian line.
- The Greatsword (item 23, "Spadon" in Romanian) has 30 damage, 2.6 m of reach and a 2.6 s swing,
  rolls up to 8 more damage, and has a dark blade with an ember edge, a gold hilt and a red grip.
  Weaponsmithing forges it at level 3 from an Ash Blade and 40 bones, and the Bone Colossus drops
  one at a chance of 0.05.
- The portrait at the top left frames the head lower, where the top was cut off, and leaves out the
  level, which the characters at login and the level-up text still show.
- The minimap marks north with a larger bold N, without the gem behind it.
- The hotbar's slots leave out their keys, Space and 1 to 9, which the help window lists and a
  skill's tooltip in the Skills window names.

## 0.118.36 (2026-12-17)

The mouse wheel zooms the camera evenly in a browser, where a trackpad zoomed by leaps, and the
README and the graphics docs say how far the game is drawn from code. This client and servers of
0.118.35 play together.

- In a browser, Emscripten's GLFW rounded a wheel event up to a whole notch, and raylib kept the
  last event of a frame, which made a trackpad, sending many small events a second, zoom a tenth
  closer on most frames. The client now reads the page's wheel events, counts about 100
  pixels or three lines as a notch and adds up a frame's events.
- Notches in followed by the same notches out bring the camera back to the distance it started at,
  and the camera glides to the distance asked for over a fifth of a second in place of jumping.
- The map's wheel zoom goes by the same reading, in parts of a notch.
- The README has a section on driving the whole graphics pipeline from code, and the graphics docs
  open with a table of what's built from code, from the characters and swords to the towers, the
  palisade and the sky, with the files that are left, the fonts, the icons, the music and the
  weather's sound effects.

## 0.118.35 (2026-12-17)

The interface takes one look, in the shape and colours of the panels, with a Skills window that
learnt skills go to and that fills the hotbar by dragging, while cel shading leaves the client. This
client and servers of 0.118.34 play together.

- Buttons, fields and the lists down the left of the settings, help, quests and crafting take the
  panels' cut corners and a gradient inside a brass rim, gold for a screen's main action and dark
  wine for the rest, and the diamonds that ended them are gone. Windows drag by their title strip,
  and crafting, quests, help and settings resize from a brass grip in their corner.
- The login stands on the embers under the game's name, without a panel or the red gradient, with
  Username and Password inside the fields, Log in and Register side by side, and Server host and
  Play offline as links under them.
- The worlds list is fetched again five seconds apart and on F5, in place of a Refresh button. A
  right click on a character deletes them once Delete is clicked again, and Create adventurer sits
  under the list.
- The Skills window, on P or the book among the buttons, lists the learnt skills with the key that
  holds each, and opens automatically as one is learnt, marking it as new. A skill goes on the hotbar by
  a drag, a double click or a tap, and comes off by a drag off the bar. The bar keeps empty slots,
  which `settings.txtpb` saves as 0, shows the Shift row while it holds a skill or one is dragged,
  and holds the learnt skills alone.
- The map sits inset in the panel as a chart, the edges shaded into a frame of brass, with a grid of
  whole metres numbered along two edges, and under it the player's place and a bar of the grid's
  scale.
- The compass fades at the ends over a soft haze, the points larger towards the middle, with a
  caret over the centre in place of the line along the top and the heading in degrees.
- Tooltips of items and skills are centred under their pictures, and an item's use reads as
  "Heals 40" where it read "Use: heals 40", with how many stack left to the slot. Sliders run the
  width of their page as a line of brass with a diamond to drag.
- The quests window leaves out the "On" heading and the hint about people with a "!".
- The gates' crystals give off a little light, which shows by night.
- Cel shading is gone, with the setting, the outlines, the hulls drawn for them, the bands in the
  world's and the sea's shaders and the cinema's `cel=`. `cel_shading` is reserved in
  `settings.proto` and `film.proto`, so older files still read, and `flush` stays in
  `figures.proto`, since the content hash covers it.
- The Romanian catalogue has the new words.

## 0.118.34 (2026-12-17)

The client keeps all the NPCs a world sends again, where since 0.118.32 it kept one per world, and the
build passes on Windows and clang-tidy once more. This client and servers of 0.118.33 play together.

- `Parts` reads an NPC's id before moving the NPC into the map, as the right of an assignment goes
  before the left, which had filed all NPCs under the id of a moved message, 0.
  `Parts.KeepsEachNpcByItsIdWhereItStands` sends two.
- The ground items near a player are `lying` in `server/net/server.cc`, where the name `near` is a
  macro of Windows' headers.
- The motes of 0.118.33 count with `std::lround`, which clang-tidy asks for in place of adding a half.

## 0.118.33 (2026-12-17)

The look of the world, with weapons that leave glowing trails, motes drifting in the air, a colour
grade for each land, a jolt on a heavy blow, and a sun and a moon drawn in a new style. This
client and servers of 0.118.32 play together, since the content hash leaves the new looks out.

- Swings and skills leave a glowing ribbon behind the tip of the weapon in the hand, added onto the
  frame in the colour of the skill's element, past white into the bloom, while a plain swing leaves a
  faint white one. A skill's look names the element by the id of the part (`element` in
  `common/content/skills.proto`), which Earthsplitter, Frost Nova, Searing Arc, Stormcaller and
  Tempest Flurry now have, and a designed skill takes the element's ([Fx](docs/figures.md#fx)).
- Motes drift in the air round the camera in all weathers, as pollen in the Meadows, sparks rising
  off the Ashlands, dust in the Crypt and golden dust over Campus Martius, from each biome's `motes`
  in `data/world.txtpb`. They catch the light and thin out in rain
  ([The weather](docs/sky.md#the-weather)).
- Each biome grades the frame in the last pass with a lift, a gamma and a gain, a `grade` by day and
  a `night_grade` that the day turns to, which gives the Ashlands warm shadows, the Crypt cold ones
  and the nights a cooler blue ([Post-processing](docs/shaders.md#post-processing)).
- A hit that takes a tenth of the player's health or more, or a boss's special landing near the
  camera, darkens the edges of the screen and splits the colours apart for 0.45 s, which the new
  Heavy blows setting in Graphics turns down or off.
- The sun and the moon are flat discs with a soft glow, which swell to twice their size and warm
  towards orange and red as they near the horizon, with the sky round a low sun taking that colour.
  The sun has a bright core, a soft ring and slowly turning rays, and the moon a pale face with
  darker patches and a phase that changes from night to night, over eight nights of the wall clock.
  Each biome's `discs` say how they grow and their colours, with the Ashlands' big red sun and the
  Crypt's pale moon, and the nights' discs are a little wider, which lets the moon's face show
  ([The sky](docs/sky.md#the-sky)).
- `kDayMs`, the length of a day, moved to `common/content/world.h`, where the client counts the
  moon's nights by it.

## 0.118.32 (2026-12-17)

The server keeps places in whole millimetres and sends a unit's place in whole centimetres from the
middle of the cell the client's player is in, three bytes a coordinate where a float took five. This
client and servers of 0.118.31 don't play together, since a place is another type of field on the
wire. The login server compares major and minor versions alone, which lets a 0.118.31 client in, where
it draws units in the wrong places.

- A `Coordinate` (`common/terrain/coordinate.h`) holds a place's whole millimetres in 32 bits, with
  the difference between two in metres, worked out exactly. The world, walking, the history of places,
  the field's towers and the client's prediction keep places in it. A step goes to the nearest
  millimetre, which keeps the client and the server in step where one platform's maths library differs
  from another's in the last bit.
- Players, monsters, NPCs and ground items carry `x_cm` and `z_cm`, `sint32` fields in the numbers
  their floats had, from the world's `origin`, 36, in the client's part. A place a client names
  (`walk_to`, `teleport`, a fishing `cast`), a line's place in the water and a duel's flag are a
  `Position` in whole centimetres from the land's middle. `Parts` keeps units from the land's middle
  and sets `drawn_x` and `drawn_z`, which interpolation and prediction move for the renderer to draw.
- A unit is serialized once a tick without the place, which goes in front of it for a client from
  their origin (`Unplaced`, `AppendTo` and `SizeOf` in `common/protocol/parts.h`). The hash
  `Remembered` checks covers the place to the centimetre, while the budget counts a piece at the size
  from the origin.
- Redis keeps a player's place as `x_mm` and `z_mm`, as does MySQL in columns of those names, which
  migration V23 fills from the metres of `x` and `z` before dropping them. The rule for migrations
  leaves a drop for a later version, while this one drops at once, as no server of 0.118.31 is to run
  beside these. A hash from before loads the player from MySQL, while the saver keeps MySQL's place
  for it.
- The whole build turns off fused multiply-add, where the terrain and walking alone had it off.
- The GDB printers read an `IdMap` and a `Coordinate` from memory, printing places to the millimetre,
  which fixes `GdbPrinters.Server`, failing in the debug image since 0.118.31.
- Two tests that failed now and then pass each time. `Inventory.NeverMakesOrLosesItemsAsTheyMove`
  picks stacks from the slots in order, as a protobuf map's order changes from one run to the next,
  and `ServerTest.ShowsEachHitToThePlayersNearIt` waits for alice's hit as it waits for bob's.
- `/tp` turns away `nan` and `inf`, which a `Position` can't hold.
- The world fuzzer walks players to whatever centimetres a client could send, and checks that they
  stay inside the land's edge, where it checked that their place was a number.

## 0.118.31 (2026-12-17)

A world keeps the players and monsters packed in vectors, while the server keeps the rate limits of a
player together. The game plays as it did, and this client and servers of 0.118.32 play together.

- A world keeps the players and monsters in an `IdMap` (`server/world/id_map.h`) in place of a
  `std::map`, with the units in a vector in the order of their ids beside a vector of the ids alone,
  which a binary search goes through to find one. The loops of a tick walk the units packed together
  in the same order as before, which keeps ties and tests deterministic.
- `World::CallAdds` copies the boss before the adds come in, since a unit that comes or goes moves
  the others in memory, while the boss tests look the boss up again whenever they read it, for the
  same reason.
- The server keeps the seven rate limits of a player (chat, stories, the bag, guilds, duels, crafting
  and reports) in one `Limits` struct, which takes one lookup and goes with the session, where it kept
  seven maps.

## 0.118.30 (2026-12-17)

The clang-tidy check in CI passes again, after code of the last streams had tripped it in three places.
The game plays as it did, and this client and servers of 0.118.29 play together.

- The client holds the hot reload by reference while a reload runs, and the weather copies a burst's
  colour before reading it, which clang-tidy's check of optional values can follow.
- The bot's flags sit together in `tools/bot/bot.h`, which takes the padding in a bot from 36 bytes to
  the few that clang-tidy allows.

## 0.118.29 (2026-12-17)

The reinforcement learning goes by that name in the code and the docs, where it was called the spider,
and the docs have a section on AI. The game plays as it did, and this client and servers of 0.118.28
play together.

- `common/spider` and `tools/spider` are `common/reinforcement-learning` and
  `tools/reinforcement-learning`, which build `nanommo_rl`, `nanommo_rl_tests`, `nanommo_rl_view`,
  `nanommo_rl_walk` and, with the `rl` preset (`NANOMMO_RL_TRAINING`) in place of `spider`,
  `nanommo_rl_train`. The policy is in `tools/reinforcement-learning/policy.json`.
- `nanommo_spider_bench`, which measures the game's spiders walked by hand in the client, is
  `nanommo_spiders_bench` in `tools/bench/spiders`.
- The docs' AI section has an overview, [The storyteller](docs/ai/storyteller.md), moved from the NPCs
  page, [Reinforcement learning](docs/ai/reinforcement-learning.md), from the spider page, with a plan
  for monsters that learn, and [Agents in the world](docs/ai/agents.md), the plan for a harness that
  serves MCP, through which an agent or a swarm reads a world and adds quests, items and events while
  it runs. How the client walks the game's spiders is in [Spiders](docs/ai/spiders.md), under Client.

## 0.118.28 (2026-12-17)

The light of the world, from a private live stream of 17 December, with light shafts from the sun, a
softer, glowing light over the land, lava that moves and bubbles, weather that eases from one kind
into the next, plain clothes on bare characters, bodies that crumble as they fall and monsters'
skills that wind up and land with a wave. The protocol stays as it was, MySQL stays at V22, and the content hash leaves out the new `glow` of a biome and the `crust` of the
sea, which the client alone draws, which lets this client and servers of 0.118.27 play together.

- The sun casts light shafts past the trees, through mist and over the edges of hills, as a radial
  blur of the frame's bright pixels towards where the sun is on screen, in a frame a quarter as wide
  and high (`client/shaders/shafts.frag`). They fade out as the sun leaves the screen and as it sets
  ([Post-processing](docs/shaders.md#post-processing)).
- The world shader lights a pixel with a cool fill from the sky above and a warm bounce from the
  ground below, blended by the normal, where it used to add one flat ambient colour, and the sun's
  light wraps a little past the side turned to it. `Paint` (`client/scenery/daylight.h`) warms the
  sunlight as the sun gets low and turns the night's fill blue.
- Figures, monsters and trees have a rim of light along their edges, strongest with the sun low and
  behind them, and figures and monsters a soft shine where the sun comes off them to the eye. Leaves
  carry an alpha of 252, which marks them to the shader as bark's 253 does.
- A haze gathers in hollows and with distance, and the fog and the haze take the sun's colour where
  the camera looks towards it. The bloom's share, how far short of white a colour still blooms and
  how wide it spreads come from the biome.
- A biome's `glow` (26) in `data/world.txtpb` holds the strength of the rim, the bloom's `bloom`,
  `soft_bloom` and `bloom_reach`, and the `haze` with the `haze_height`
  ([Biomes](docs/world.md#biomes)).
- Campfires, the glows of skills and a sea of lava light the ground and the figures near them, from
  the eight point lights nearest the camera, with the campfires flickering out of step.
- Lava has dark plates of crust that drift between seams glowing past white into the bloom, open
  where the waves crest, bubbles that swell and burst in a spit of sparks, and heat that shimmers
  over it in a pass of the post-processing. The Crypt's ooze takes a slower, greener scum. A sea's
  `crust` (9) holds the numbers ([Island](docs/island.md)).
- The weather eases from one kind into the next over 8 s, after a game master's `/weather` as well
  as when the server turns it, with what falls from the old one thinning out before the new one
  starts while the clouds, the fog, the light and the wind drift across (`SkyBlend` in
  `client/scenery/weather.h`, [The weather](docs/sky.md#the-weather)). The server already
  ramped the spells over 90 s.
- A player or an NPC whose body or legs are bare wears the Linen Shirt in their colour and
  the Cloth Trousers, drawn by the client, where they used to show bare skin
  ([Figures](docs/figures.md#figures)).
- A dead player or monster crumbles as it falls, from 0.15 s into the death move until 0.3 s after
  it, where a monster used to lie still for half a second first and a player didn't crumble, and
  the flakes take the colours of who it was, a player's shirt or a monster's tint
  ([Crumbling away](docs/figures.md#crumbling-away)). A dead player's nameplate goes once the body
  has crumbled away, and a player or a monster back from the dead forms again over 0.8 s, which
  keeps the whole figure from flashing up where it fell before it moves to where it rose.
- A monster's skill shows as the monster glowing brighter in the skill's colour while it winds up,
  then a wave of that colour sweeping out over the reach with a burst of flakes as it lands, where
  the shape used to lie on the ground and fill. The server's skills, their timing and their damage
  stay as they were ([Monsters' skills](docs/gameplay.md#monsters-skills)).
- Garments thicken with the build as the body does, which kept the Strong and Heavy builds' shirts,
  trousers and armour hidden inside their bodies, and `nanommo_cinema` reads the content before the
  film, whose shots name lands of the world file, which made each film fail since 0.118.18.
- The Graphics settings gain Light shafts and Soft light (the haze and the point lights), both on,
  and off on phones and in the browser, kept in `settings.txtpb` as fields 7 and 8.

## 0.118.27 (2026-12-16)

More of the live stream of 16 December (https://www.youtube.com/watch?v=F3595hiEM8s), with the
client's shaders moved into separate files and the minimap hidden in Campus Martius. The world
file gives Campus Martius `minimap: false`, which changes the content hash and needs clients and
servers built together, while the protocol stays as it was and MySQL stays at V22.

- The client's GLSL is in 22 `.vert` and `.frag` files in `client/shaders`, where it used to sit in
  string literals in the renderer, the sky, the sea, the weather, the fx, the
  post-processing and the spider viewer. CMake embeds the files into the client as it builds,
  through `cmake/embed_shaders.cmake`, and `LoadGlslFiles` loads a pair by their names
  ([Shaders](docs/shaders.md#shaders)).
- With `--watch`, a saved `.vert` or `.frag` in `client/shaders` loads again while the game runs,
  in the renderer, the sky, the sea, the weather, the fx and the post-processing. A pair that
  doesn't compile is named on standard error and leaves the last of those files that compiled in
  place, which keeps the game drawing while the file is fixed.
- A land's `minimap` (26), true unless the land says otherwise, hides the minimap and the map when
  false, which Campus Martius sets, as they would give away the other side in the lobbies and on
  the field. M and Tab leave the map shut there, and the HUD's top row takes the minimap's room,
  which gives the battle board on a phone more width
  ([The map and the minimap](docs/interface.md#the-map-and-the-minimap),
  [Lands and gates](docs/world.md#lands-and-gates)). `ParseWorld` refuses defaults that set it
  ([Checks](docs/world.md#checks)).
- Tests check that the build embeds `world.frag` as the file has it, that a phone's battle board
  takes the room of a hidden minimap, and that the world's defaults can't set `minimap`.

## 0.118.26 (2026-12-16)

More of the live stream of 16 December (https://www.youtube.com/watch?v=F3595hiEM8s), where the
viewers' characters follow the streamer from land to land. The protocol gains `Input`'s `summon`
(43) and `side` (44), which an older server skips as unknown fields, letting clients and servers of
0.118.25 and 0.118.26 play together, while the content hash stays as it was and MySQL stays at V22.

- Characters following a player each walk to a different place in a ring round them, 2.5, 3.75
  or 5 m out at a turn of the golden angle per bot number, where they used to bunch up on one spot
  ([Monitoring and load](docs/monitoring.md#monitoring-and-load)).
- A game master's `/summon bob` brings the player of that name to 1.5 m east of them, and
  `/summon bob to carol` beside another player, both playing on this instance, taking them from
  another land through the `Copies::Carry` that gates now use as well. The server refuses a dead
  player ([Game masters](docs/gameplay.md#game-masters)).
- A game master's `/side bob with carol` swears the first player to the faction of the second,
  whether they were sworn to another or not, and turns the command down when the second is sworn to
  no faction. `/help` lists both commands for a game master.
- With `NANOMMO_TOWN_FOLLOW` set, the town's keeper swears the viewers' characters to the faction of
  the streamer as they come in, and summons a follower that has lost sight of the streamer for 5 s,
  at most once in 20 s per character, which keeps the characters with the streamer when they go to
  another land.
- A test checks that a game master's `/summon` brings a player beside them while that of a
  player goes unheeded, and the Romanian translation has the new lines.

## 0.118.25 (2026-12-16)

The work of the live stream of 16 December (https://www.youtube.com/watch?v=F3595hiEM8s), where
dead monsters crumble into flakes and the characters in the town follow the streamer. The content
hash changes with the flakes of the biomes in `world.txtpb`, and clients and servers are built
together, while the protocol stays as it was and MySQL stays at V22.

- A dead monster lies still for half a second once the death move ends and then crumbles away over
  a second, through two layers of noise over the world position in the world shader, which drops
  the pixels where the noise falls under a bar that rises as it crumbles and lights the edge of
  what is left in the colour of the biome's flakes. Towers stay standing
  ([Crumbling away](docs/figures.md#crumbling-away)).
- A player who drops out of the world the client is sent, on logging out or going out of range,
  crumbles away over a second where it was last drawn, in place of vanishing.
- As a body starts to crumble, or a player to leave, it throws off a burst of flakes that set off
  at random through a second and rise, sink and drift on the gusts of the wind for 1.4 to 2.4 s,
  starting hot in the edge colour. `flakes` in a biome of `world.txtpb` gives their shape, colours,
  edge colour, count and size, with leaves in the Meadows, ash in the Ashlands, and dust in the
  Crypt and in Campus Martius ([Biomes](docs/world.md#biomes)). The bursts show with the Weather
  setting on or off.
- In the bot's town mode the characters follow the player that `NANOMMO_TOWN_FOLLOW` names from
  their login, apart from the keeper, and a `follow` lasts until a `stroll`, where it used to end
  after two minutes. The docs on the bots describe the town mode with the commands and the keeper
  ([Monitoring and load](docs/monitoring.md#monitoring-and-load)).

## 0.118.24 (2026-12-16)

The client's `main.cc`, which had grown past 1,400 lines, is split into small parts in
`client/app/`, with the game behaving as it did. The protocol, the content hash and MySQL (V22)
stay as they were.

- `main.cc` reads the arguments and the content, opens the window and runs the loop, which calls
  `App::Frame()` (`client/app/app.h`) until the window closes. `App` holds what `main` kept in
  locals and goes through a frame in the order the parts need each other
  ([A frame of the client](docs/frame.md#a-frame-of-the-client)).
- `Session` (`client/app/session.h`) holds the login and the connections, from the requests of the
  login screen and the answers about a server's authority to entering a world, moving to the next
  instance, a lost connection and logging out.
- `world.cc` holds the update of the world in a frame, from the keys sent once a server tick to the
  land built behind the loading screen, the figures placed and the clicks in the world, while
  `hud.cc` draws the HUD over it.
- `Windows` (`client/app/windows.h`) holds the windows with the keys that open them, the order
  Escape closes them in and what the player asks for in them. `Sounds` plays the music, the
  ambience and the sounds from where they happen, while `HotReload` reads the content folder of
  `--watch` again.
- `ChatLine` (`client/ui/chat_window.h`) turns a line typed in the chat into the input it sends.
  Tests check it with a line to say and with a game master's command from a player who isn't one.
- The app's files are the library `nanommo_client_app`, which the client links on computers, in
  browsers and on Android alike.

## 0.118.23 (2026-12-16)

The flat interest grid from the fourth live stream (https://www.youtube.com/watch?v=tH9uwdqIenw),
with fixes for what CI found in 0.118.21 and 0.118.22. The content hash takes in the fishing poses,
which changes it for the same content files, so clients and servers are built together, while the
protocol stays as it was and MySQL stays at V22.

- The server keeps the interest cells in a flat grid (`CellGrid` in `server/net/interest.h`), a
  vector over the rectangle of cells in use that grows to take in a new cell, in place of the
  `std::map` of cells to ids, the `std::set` of watched cells and the `std::map` of views that a
  tick built anew. The world and the server keep their grids from one tick to the next and fill
  them again, which reuses the memory of the lists of ids in them and seldom allocates
  ([What each player gets](docs/networking.md#what-each-player-gets)).
- `ParseWorld` refuses a land with a channel whose `banks` is 0, or whose `route` has two places in
  a row at one spot, since the terrain divides by the banks and by the length of each leg of a
  route, with the land and the field in the message ([Checks](docs/world.md#checks)). The terrain
  divides by no other number of a channel.
- `ClientHash` takes in the fishing poses of `skills.txtpb`, which the clients pose a player who
  fishes in, where a pose moved to another skill used to leave the hash as it was
  ([Client hash](docs/content.md#client-hash)).
- What clang-tidy found in 0.118.21 is fixed. The lobby counts the terrain's corners under the room
  in whole cells, and the fishing float reads the place of the line through a checked optional. The
  frame-rate clock adds up outside the condition of the `if`, while the weights of a catch have
  their room reserved before they go in. The `tidy` build preset builds `nanommo_content_pack` as
  well, whose `pack.pb.h` clang-tidy reads for `pack.cc`.
- The TLS tests compare the build's certificates with their lines ending in `\n`, as OpenSSL on
  Windows writes them with `\r\n` and `ReadFile` has kept the bytes as they are since 0.118.21,
  which failed two of them on Windows. The TLS, trust and Romanian message tests write their files
  in folders named after the test, which keeps tests that ctest runs side by side off each other's
  files.
- Tests check that a channel with banks of 0, or with a leg of no length in the route, is refused
  while the twin is read, and that a change to the fishing poses changes the content hash. Two more
  draw the login screen in a hidden window with ImGui frames, where the panel for a lost connection
  sends the login server no request while it's up, and Continue gives back the login with what was
  typed in it.

## 0.118.22 (2026-12-16)

The fourth live stream's work on the client's threads and the login screen
(https://www.youtube.com/watch?v=tH9uwdqIenw). The client alone changes, keeping the protocol and the
content hash, which lets clients and servers of 0.118.21 and 0.118.22 play together, while MySQL
stays at V22.

- Work from other threads goes back to the client's main loop through a queue
  (`client/platform/main_loop_queue.h`), which the loop empties once a frame, in the order the work
  was posted, and which counts the calls it started on other threads until their results are
  back ([Logging in from the client](docs/accounts.md#logging-in-from-the-client)).
- The login screen asks the login server from another thread, which also makes the servers for the
  address and learns the authority of a server the player hasn't met, while the screen keeps drawing
  with the buttons off and Connecting… under them until the answer comes back through the queue.
  The frame used to stand still for as long as the server took to answer, up to the five seconds a
  login request may take.
- A `Move` to the next instance of a world, in a handover or to and from Campus Martius, connects on
  another thread and keeps the loading screen up until that instance has sent the world, where the
  client used to connect within the frame and keep drawing the world it was leaving
  ([The loading screen](docs/interface.md#the-loading-screen)). Logging out during a move drops the
  connection to the next instance as well.
- A lost connection, to the world or to the next instance, replaces the login screen with a panel
  that says so until the player presses Continue, in place of a line of red text under the login.
- Tests check that the queue runs work posted from other threads on the thread that empties it, in
  the order it was posted, with the count of calls out back at zero once a slow call has returned
  after a quick one, and the Romanian translation has the new line.

## 0.118.21 (2026-12-16)

The fourth live stream's code (https://www.youtube.com/watch?v=tH9uwdqIenw), with fishing, the Meadows river and lobbies before the fight in
Campus Martius. The content hash and the protocol change, so clients and servers are built
together, while MySQL stays at V22.

- `--watch` reloads the looks of figures, items, monsters and skill effects, the town walls and
  campfires, and the sounds of skills and of monsters' swings as their files are saved, which took
  a restart before ([Content](docs/content.md#editing-with-the-game-open)).
- The hills, peaks, coast and sea floor of a land, the causeway, the clearing round the middle, the
  top of the beach and the heights trees grow between come from `relief`, `causeway`,
  `clearing_fade`, `clearing_flat` and `trees` in `world.txtpb`, with the numbers the code had,
  which leaves the islands as they were ([The world file](docs/world.md#fields-of-an-island)).
- Fjords are `channels` of a land, which the seed winds in from the coast or a `route` of places
  leads, with a width, banks and bed, and a channel's `ford` raises the bed to wading depth
  where the paths from the town cross it. A river runs through the Meadows from the north coast to
  the south, bent round the west of the town and forded where the paths west and south of the town
  cross it, in place of their two fjords ([The island](docs/island.md#channels-and-fords)).
- Shoals of fish swim in the shallows near the camera, turning together, scatter from a player who
  wades near and gather again after a while, with how many shoals a biome has and the colours of
  their fish from the `shoals`, which the lava and the ooze go without.
- Players with a Fishing Rod, bound from 8 bones, cast into water within 12 m of them, wait 3 to
  15 s for a bite and reel it in within 3 s, which the server checks and draws from the catches of
  the land's biome by weight and level, for experience in Fishing, a separate profession. The
  Meadows give Minnows, Herrings and Golden Eels, the Ashlands Ember Eels and the Crypt Pale Eels,
  and Minnows and the eels go into three recipes of alchemy ([Fishing](docs/gameplay.md#fishing)).
- Fishing shows a rod in the hand, a line to a float that bobs on a bite, a splash, and the cast,
  the wait, the bite and the reel as poses, which `fishing` in `skills.txtpb` names.
- The client writes the frame rate once a second to the file that `NANOMMO_FPS_FILE` names, for
  tools such as a stream overlay ([Getting started](docs/getting-started.md#5-play)).
- Content can be sealed with AES-256-GCM into one `content.pack`, which `nanommo_pack` makes from a
  content folder with the build key and the client reads with `--pack`. Release, web and phone
  builds (`NANOMMO_PACK_CONTENT`) seal the content at build time and ship the pack beside the
  program in place of the content folder ([The content pack](docs/content.md#the-content-pack)).
- Campus Martius opens with half an hour of lobbies before the half hour of fighting
  (`lobby_minutes` in `campus.txtpb`), in a room of six walls and six columns per faction, which
  holds the players until the fight starts and puts them at their base. `/battle` takes the lobby
  minutes before the fight minutes, the battle board counts down the lobbies and shows how many
  wait in each, and a herald sends players while the lobbies are open
  ([Campus Martius](docs/gameplay.md#campus-martius)).
- The NPCs by the gates of the Meadows and the Ashlands stand in front of the gates' steps, out of
  their pillars.
- The boss bar comes up for a boss the player picked, or for a hurt one within 30 m, and stays down
  for one at full health that nobody picked.
- A world read without a world file, as tests and tools read it, keeps the island the code had
  before the file held the numbers, the content pack carries the poses of fishing, and the content
  graph reaches the Fishing Rod, the fish, the eels' recipes and the fishing poses as a new player
  can, through a `FISHES` way to the catches of the lands they reach once they can make a rod.
- Tests cover the seal and the pack, fishing, lobbies and their room, walls and columns in a walk,
  the Meadows river and the fords, the biomes' shoals and catches, and the lobby minutes of
  `/battle`, and the Romanian translation has the new lines.

## 0.118.20 (2026-12-16)

The third live stream's code, from "devlog - Coding Silently an MMO - Adding Features (no commentary)"
(https://www.youtube.com/watch?v=HApSXdHWyWU), which worked through the series' list of tasks. The
content hash and the protocol change, so clients and servers are built together, and MySQL takes
V19 to V22.

- Game masters give themselves items with `/give`, gold with `/gold` and a skill with `/learn`, by
  name or id, and offline play makes the player the world's game master with all three.
- A minor and a greater health potion, and a strength potion that adds 10 damage for a minute, drop
  from monsters and have recipes.
- Trees whose leaves hung into the camera stand on a bare trunk with their lowest leaves 10 m up,
  under half as many trees grow, and a lifted tree's trunk is as much thicker as it grew taller.
- The login server limits logins and new accounts with a network token bucket per address and one
  per account, counts those turned away in `nanommo_login_limited_total` and alerts with
  `LoginsLimited` when many are ([Accounts](docs/accounts.md)).
- A session lets the client go once over a megabyte waits to be sent to it, which
  `nanommo_clients_stalled_total` counts, where the outbox grew without a bound.
- Prometheus scrapes MySQL through the MySQL server exporter, with a dashboard, and probes the
  website's health check through the blackbox exporter, with a dashboard and the `WebsiteDown`
  alert.
- The bag holds 36 items in six rows of six, with a margin round each picture in the slot.
- The character selection screen shows the whole character and the sword on a square stage, without
  the name and level the list beside it has.
- The game's events (loot, skills learnt, gifts, refusals, guild and land news) have a window above
  the menu buttons, apart from the chat, which the settings open again once closed.
- Quests set flags on a player when turned in, and quests and NPC dialogue lines can ask for a flag
  or for the absence of one. The Guard's line changes once "Bones by the Gate" is done.
- A second sword goes in the off hand, drawn in the left hand, and adds half the damage to each
  blow.
- Game masters kick, mute, ban and lift bans, and players report others with `/report`, which
  the website's Reports page lists for admin accounts to mark handled (V19 bans and reports, V20
  `accounts.admin`).
- Armoursmithing, weaponsmithing and alchemy earn their experience and levels, which their
  recipes need and the crafting window shows.
- Players design skills with `/design`, from a shape, an element and a modifier, whose
  numbers the server works out from the parts, with burns and chills on monsters (V21 the designs'
  names).
- A webshop on the website sells items for a character's gold, which the world server takes as it
  delivers them in game, on joining or within ten seconds (V22 `deliveries`).
- `--watch data` plays offline on a data folder and reloads the content when a file is saved,
  keeping the old content and naming the first error when one fails to parse
  ([Content](docs/content.md)). With `"Campus Martius"` after it, the battle map's towers take
  their stone and cut from the campus file the same way.
- A slash command the game doesn't know brings up the list of those it does, and stays out of the
  chat.
- The bot's town mode has a character for each viewer's name stroll round the first land's town,
  takes commands from a file, and lets viewers duel, hunt near the town and change the wind, while
  the keeper says the weather. Alloy collects the logs of the Compose project it runs in.

## 0.118.19 (2026-12-15)

- The terrain tests parse the world file without putting the lands in `Lands()` and `Gates()` a
  second time, since the environment of the test binary has already done that. ctest runs a test
  in a separate process, where `HasRoomAtEachGate` read the world for the first time inside the
  loop over the gates, which replaced their vector while the loop went on through the freed one,
  and that crashed in CI on Linux after 0.118.18. A test of the rocks, which held a land's name
  across that first read, had the same fault without crashing.

## 0.118.18 (2026-12-15)

- The lands are data, in the world file, with their names, seeds, kinds and gates, where they were
  `kLands` and `kGates` in `common/terrain/lands.h`, and the server, the clients and the bots take
  them in the order of the file as the content loads (`Lands()`, `Gates()`). A land names a biome,
  a new entry of the world file that holds the sky by day, dawn, dusk and night, the colours of the
  ground, sea and trees, what the surfaces sound like underfoot, the arrival chord, the weathers
  and their odds, and a climate, the code that makes the rain, ash or wisps and the birds, lava or
  drips. These were the client's `kLooks`, `kLandSounds` and day tables and the server's weather
  odds, and the biomes give the same values, which a test compared field by field before the
  constants went. The content checks what the `static_assert`s did, that each gate has a gate back
  and each dungeon a gate, and refuses a land whose biome isn't in the file. A new land, or a land
  in another biome, is an edit of the world file, which the clients need too, as it is in the
  content hash.

## 0.118.17 (2026-12-15)

- The docs have a Content section with a page per data file, where each page shows the schema in
  full, entries taken from the file as the docs build, the fields and the checks. Quests, recipes,
  factions and the campus file are shown whole, and Monsters, Quests and recipes, Factions and
  Campus Martius, and Figures and the rig are new pages. The content page is an overview of the
  folder, with a table of what makes a land, from `kLands` and `kGates` in code to the world, monster
  and NPC files, while the list of entries and the field tables that the items and skills pages
  repeat are gone. The NPCs page puts the trainer in the Meadows and the Ashlands, where the file
  has it, and the data files mark their example entries with snippet comments.

## 0.118.16 (2026-12-15)

- The tests wait up to two seconds for Redis, where they waited the servers' 250 ms, since CI's
  Redis, which writes an append-only file to a shared disk, once took longer than that to answer a
  battles test. The server tests keep the servers' timeouts, because a trade whose save Redis
  doesn't answer in time is part of what they check.

## 0.118.15 (2026-12-15)

- The game's data, the eleven `.txtpb` files of items, monsters, quests and the rest, is in `data/`
  at the top of the repository, while their schemas stay in `common/content` with the code that
  reads and checks them. The servers, the bots and the tests read `data` from a checkout, and the
  images, downloads and client builds keep their `content` folder. The files' `# proto-file:` lines
  name their schemas by the path they are imported by, `common/content/...`, which they lacked since
  0.116.3.

## 0.118.14 (2026-12-15)

- The API reference lists a class's members in the order of the header, where the private members
  came first.

## 0.118.13 (2026-12-15)

- The client's programs besides the game are in `tools/`, each with a CMake file that links
  the client's library, as the cinema does. `nanommo_sounds` is in `tools/sounds` and
  `nanommo_client_bench` in `tools/bench/client`, beside the servers' benchmark scripts, and the
  Android and browser builds leave both out, as they do the other tools.
- Tracing gives up on what's left two seconds after it starts to stop, also for the spans the
  thread had already taken to send, which it sent to the end before, so that
  `Tracing.GivesUpOnWhatsLeftAfterTwoSecondsAsItStops` failed now and then on a slow machine.
  `Tracing.GivesUpOnTheSpansItTookBeforeItStopped` takes them before stopping on purpose.

## 0.118.12 (2026-12-15)

- The client's and the servers' code is in folders by what it does, where it was in one folder each.
  The client's are `net`, `render`, `scenery`, `figures`, `sound`, `ui`, `i18n` and `platform`, and
  the servers' are `world`, `net`, `login`, `storage`, `telemetry` and `testing`, with each test
  beside the code and the programs' `main` files at the top. The includes, the header guards, the
  CMake lists, the translations' references and the docs follow the new paths, the decision records
  and postmortems among them, whose paths change without changing what they say. The API reference
  has a page for each folder, with Scenery and Figures and fx on separate pages.
- A branch from before this moves the files, which git follows for most changes. A file changed a
  lot on both sides needs the conflict resolved by hand, and a build folder needs configuring again.

## 0.118.11 (2026-12-15)

- `tools/patches/README.md` lists the patches to fetched libraries, each with the library and what
  breaks without it, and says when a patch can go.

## 0.118.10 (2026-12-15)

- The client's fonts, music and sound effects are in `client/assets`, beside the client's other
  files, where they were in `assets` at the top of the repository. Music and sounds downloaded
  from Pixabay into the old folder need moving to the new one by hand, where `.gitignore` keeps
  them out of git as before.

## 0.118.9 (2026-12-15)

- The C++ API reference is part of the docs site, in the navigation and the search, made from the
  headers' comments through Doxygen's XML by `docs/theme/api.py`, with a page for each area of the
  code that `docs/theme/api.yml` names and a link from each entry to the line on GitHub. Guide pages
  end with an In the code table of their headers, and qualified names in backticks on them link to
  their entries. Doxygen's HTML, the CMake target and `docs/doxygen/` are gone
  ([0065](docs/decisions/0065-the-api-reference-is-made-from-the-headers-into-the-docs-site-by-a-generator-of-our-own.md)).

## 0.118.8 (2026-12-15)

- The README has an Observability section, with the server, traces and game dashboards, a trace
  and the worlds' flame graph from Grafana with 300 bots playing (`docs/screens/grafana-*.webp`).

## 0.118.7 (2026-12-15)

- Getting started opens with the release binaries, under Binaries, then has the seven steps under
  Build from source, and the troubleshooting is Frequently encountered problems.

## 0.118.6 (2026-12-15)

- The README shows the architecture under Explore the engineering, drawn as the series website
  draws it (`docs/screens/architecture.webp`), and leaves out the character previews.

## 0.118.5 (2026-12-15)

- Getting started's Play step has the login's three screens and the keys again, as the help lists
  them, which the series website's Get started page had and now links here for.
- The README opens with the contents, under the badges.

## 0.118.4 (2026-12-14)

- A rock's shades for the cuts are reserved before they're rolled, which clang-tidy's
  `performance-inefficient-vector-operation` asked for and which failed CI at 0.118.3.

## 0.118.3 (2026-12-14)

The code from the live stream of 14 December. Like 0.118.1, it changes the land the client and the
servers build from the seed, with the lake, the old wood, the town's bank and the boulders, which a
client before 0.118.3 doesn't share with a server of this version.

- The lands' features are content, in `common/content/world.txtpb` (`docs/world.md`), which the
  servers and the client both read, with each land's coast, lake, old wood, town and palisade,
  campfires, trees, rocks and stones, and defaults for the parts a land leaves out.
- The Meadows have a deep lake near the middle in place of the puddles that low ground held, an old
  wood across from it where trees grow tall and into giants, and a town round the middle inside a
  palisade of sharpened logs in bundles that lean out and fan apart, which winds in and out on a
  bank of earth, with a way in at each of the quarters. Monsters keep out of the town, and the
  skeletons and spiders that stood in it are gone.
- Rocks grow from a seed as cut, lumpy stones in their land's colours, black in the Ashlands, and lie
  about the lands with boulders that block walking. Four campfires burn in the town, ringed with
  them, which rain puts out and the sun dries to burn again.
- The sun casts shadows from a shadow map round the camera, which Settings can turn off, and climbs a
  little lower at noon, while bare earth shows where things meet the ground.
- Trees grow taller, from about seven to eleven metres, with trunks that bend as trees do and bark
  drawn in flat tones with furrows and moss. Cut stone has a dedicated shader, with edges that stay
  crisp lines far off, and the ground's faces and colours blend into each other.
- The sea is coloured by the depth of the water, reflects the sky, glints, and has a foam line and ripples in the
  shallows. Rain leans with the wind as it gusts.
- Gates stand on two cobbled steps with a pillar at each corner, over which a crystal in the colour
  of where the gate goes floats and turns.
- Spiders walk by hand, with a gait, legs that reach for the ground and a strike in time with their
  kind's swing, in place of the trained policy and MuJoCo in the client (`docs/spider.md`), at their
  kind's size. The Brood Mother is a spider boss in the Meadows, 90 m from the middle.
- People and skeletons standing still breathe, sway and look about, and something bigger than a
  person walks at a slower pace, which lets the Bone Colossus stride.
- Coming into the world or through a gate is air rising into a deep thump and a low drone, and a
  monster's swing makes the sound of the skill.
- Death says Carpe diem in the middle of the screen. The hotbar's slots stand without a card behind
  them, and the compass is taller and, like the chat, fades while the pointer is off it.
- The docs' home page has paths for playing, understanding the game, contributing and running a
  server, and the README opens with what nanoMMO is and links to the parts of the engineering.

## 0.118.2 (2026-12-14)

- MuJoCo is built without link-time optimisation (`MUJOCO_ENABLE_LTO`), which left the static library
  in LLVM bitcode that the sanitizers' builds couldn't link, and `client/po/nanommo.pot` is extracted
  again, which failed the style check in CI at 0.118.1. It adds the Spider's name, which 0.118.0's
  content brought, and which Romanian calls Păianjen.

## 0.118.1 (2026-12-14)

- Each land's island has a different shape past 50 m from the middle (`IslandShape` in
  `common/terrain/terrain.h`, per land in `lands.h`), which leaves the middle, with the people,
  monsters, spiders and gates, as it was to the bit. The Meadows have bays, headlands, two fjords and
  skerries, the Ashlands a volcano with a crater of lava and sharp ridges, the Crypt a long island in
  4 m terraces, and Campus Martius a ring of hills with gaps at 120 m. A client before 0.118.1
  builds the old, round islands, which a server of this version doesn't share.
- 0.116.12 to 0.116.18 come into 0.118: the hair grown from code, Strong and Heavy builds, the four
  new skins, Create adventurer, the map drawn from the world, and their fixes.

## 0.118.0 (2026-12-14)

- Spiders in the Meadows, a monster whose eight legs the client walks with the policy trained in
  0.117.0, two near the start and sixteen at a camp (`docs/spider.md`, "In the game"). The client
  draws each from the body it has in MuJoCo, five times the size it was trained at, where the server has
  it, and the eight nearest the camera walk after their figures, 50 times a second, while the rest
  stand. A monster's look can be a `spider`.
- `nanommo_spider_bench` prints what the spiders' steps cost the client a frame.
- `SpiderWalker` can take a policy read already, which many walkers share, and `Recentre` moves a
  spider back over the middle of the ground.

## 0.117.0 (2026-12-14)

- A spider of eight legs that walks by reinforcement learning (`docs/spider.md`). MuJoCo simulates
  the body, and a policy trained by PPO with Hades Neural Engine sets the angle of each of the 24
  joints, 50 times a second, following a command of speed and turn, with an alternating tetrapod for
  a gait. `nanommo_spider_view` shows it, walked with W, A, S, D, Q and E, each foot green while it's
  down and red in the air, and `nanommo_spider_walk` measures how each leg takes part and how closely
  it follows each command. The `spider` preset builds `nanommo_spider_train` as well, with LibTorch.
- MuJoCo 4.1.0 and Hades Neural Engine come in through FetchContent, MuJoCo as a static library on
  each platform, without the threads, and HNE's training with `NANOMMO_SPIDER_TRAINING` alone.
  nlohmann/json is fetched for the browser's and the phones' builds too, which run the policy.
- The Dockerfile's toolchain installs git, which MuJoCo fetches libraries with.
- Decision 64, on how the spider learns to walk.

## 0.116.18 (2026-12-14)

- `Spread` reserves the threads before starting them, which clang-tidy asked for and whose absence
  failed the tidy job in CI from 0.116.16 on.

## 0.116.17 (2026-12-14)

- The map and the minimap show the land as the world draws it. While a land loads, the renderer
  draws the ground, trees and gates once from straight above (`Renderer::Overhead`), and the map
  texture takes the land from that picture at four pixels a metre, 2048 square with mipmaps, in
  about 70 ms. The sea round it is painted from shallow to deep with foam along the shore.
- NPCs are diamonds, quest marks sit on a dark badge, gates are a ring of stones round their
  destination's colour, and the minimap shows a cone along the camera heading inside a thicker,
  bevelled brass ring.
- The hair's thread helper moved to `client/spread.h`, for both to use.

## 0.116.16 (2026-12-14)

- Hair grows from code in faceted locks over the head (`client/hair.cc`), in place of the balls it
  was made of, with a tail for Tied back and a beard along the jaw for the two styles with one. A
  style is a figures file `Locks`, grown once on load for all builds in about 0.25 s and brought
  down to the triangle count by meshoptimizer, a new dependency.
- Two more builds, Strong and Heavy, thicken the body by the build's `girth`, `belly` and `limbs`,
  and four more skins (rosy, olive, a deep brown and the darkest) sit among the six by lightness in
  the swatches. Characters from before looks could be chosen, and NPCs, keep their looks, picked by
  id from the first six skins and two builds (`skins_by_id` and `builds_by_id`).
- Character creation is titled Create adventurer, as is the button that opens it, and the stage
  shows the character without a name or level under it.
- The cinema's players can have looks.

## 0.116.15 (2026-12-14)

- The Dockerfile's docs stage copies the protos and entries of `common/content`, which the items' and
  skills' pages include, and whose absence failed the docs build in CI from 0.116.12 on.

## 0.116.14 (2026-12-14)

- `client/swords.cc` is formatted as clang-format 18 has it, which the code style check failed on
  in 0.116.12 and 0.116.13, and which kept CI from building and deploying both.

## 0.116.13 (2026-12-14)

- The world moves smoothly past you as you walk. You were drawn where the last 50 ms input tick
  left you, and since the camera follows you, you held still on the screen while the world around
  you jumped 20 times a second. You're now drawn the part of a tick ahead that has gone by, walked
  with the keys held now (`Prediction::Lead`).
- A correction from the server closes at an even pace over two ticks, where it faded quickly at
  first and slowly at the end. While the server walks you, to a spot you clicked or up to a monster,
  the worlds it sends keep you moving at the speed it walks you, which before pulsed with each world.

## 0.116.12 (2026-12-14)

- The Health Potion is a red flask with a neck of glass and a cork, and the Bone a bone with a
  knuckle at each end, drawn in the bag in 3D as swords are, from a `flask` and a `bone` in an
  item's look (`ForgeFlask` and `ForgeBone` in `client/swords.cc`). The bag's picture of a flask
  stands upright.
- The Bone Sword is bone white, with a paler edge, an ivory hilt and a leather grip, from the
  colors it has. The tint, which darkened the first sword's steel, is gone.
- The docs have pages for items and skills, with their protos, an example of each from the content
  files and the rules the content is checked against.

## 0.116.11 (2026-12-14)

- The comments in the code keep to three lines, which makes them 730 lines shorter across 186 files,
  while 17 that explain a reason the code can't show, such as the Windows patch tools in
  `CMakeLists.txt`, stay longer. With the comments taken out, the code is the same as 0.116.10's.

## 0.116.10 (2026-12-13)

- The API docs under `api/` hold the C++ code alone, with a short main page that links to the docs
  site, now that the pages in `docs/` have a separate site. `docs/doxygen/filter.sh` and
  `decisions.awk`, which made those pages for Doxygen, are gone.

## 0.116.9 (2026-12-13)

- The docs have a website, which MkDocs makes from `docs/` with Material for the theme,
  laid out as GradientHound's docs and dressed in the game's colours and fonts, with a home page,
  light and dark themes and a search. The API docs from Doxygen move under `api/`, while the
  coverage stays at `coverage/`.
- The README lists similar open-source MMOs, with what nanoMMO brings beside each.

## 0.116.8 (2026-12-13)

- The skeletons are built on the players' rig, from a body of parts in the monsters file, a bone for
  each of a person's with the ribs, the hips and a skull, which walk, run, stand and fall with the
  players' motions, their feet keeping to the ground as the players' do. Each holds a sword, the
  Skeleton the first, the Ash Skeleton the Ash Blade and the Crypt Skeleton and the Bone Colossus the
  Bone Sword, and swings with Strike's move, the blow on that of the monster. A kind's look names the
  body, what it holds and the skill it swings with, in place of a model's file, and Quaternius's
  skeleton is gone from the repository with the credit, which leaves the client without a model to
  load.
- The skeletons stand as tall as the players, the Crypt Skeleton a little taller, with thicker bones.
- A monster runs up to a little inside the reach, as a player does. Rounding left some of them a hair
  outside it, 9 of 360 coming from all round in a test, running on the spot beside the player without
  swinging.
- The docs call the weather's Pixabay sounds sound effects.

## 0.116.7 (2026-12-13)

- The swords are forged in code, in the proportions of Quaternius's model, which they were measured
  on and which is gone from the repository with the credit. An item's look gives the sword's blade,
  guard, grip and colours in place of a model's file, and the Ash Blade and the Bone Sword have
  different shapes, a broad leaf of a blade and a narrow one under a curved guard. The Android
  package leaves out the folders of the sword and the trees, which are gone.

## 0.116.6 (2026-12-13)

- Buttons are one height, 42 points, whatever their words, and a label too wide for the button
  shrinks until it fits on one line. A button that can't be pressed is grey, with faint words,
  and the others have a line of light along their top.
- Panels are one flat dark colour, without the lighter top or the red glow under their titles.
- The trees grow in code, from seeds made from where they stand, in the shape and colours of the
  model by Poly by Google they replace, which is gone from the repository with the credit. No two are
  alike, about one in twelve grows to between eight and twelve metres, and one in a hundred is a
  giant of 17 and a half to 30 metres, with a thicker trunk, more branches and more leaves, which
  clears the trees beside the trunk. A tall tree's trunk keeps players further from the middle, up
  to about two metres from a giant's, and the island's fingerprint changes with the trees the giants
  clear. A client from before 0.116.6 and servers from 0.116.6 on disagree about where trees stand.

## 0.116.5 (2026-12-13)

- The login screen's labels sit on the left of the fields, which are taller, and the panel is in
  the middle of the screen, without the game's name over it or a title. The Server row
  opens from Server host, beside Play offline.
- Buttons are flat, with square corners, on a block of a deeper shade down and to the right, and
  they sink onto it while held. The button for what a screen is there for, such as Log in or Enter
  the world, is orange, and the others are red. The round buttons in the corners are square ones in
  the same look.
- The text cursor in a field shows at an interface scale under one, where scaling had taken the
  width to zero.

## 0.116.4 (2026-12-13)

- clang-tidy passes on the stream's code again. The map's window lost a position it read and
  never used, and the bag's guess at an action's result leaves picking up and an empty action in one
  branch, where it had two alike.

## 0.116.3 (2026-12-13)

The repository's top has fewer folders, with nothing the client and the servers say to each other
changed.

- The three libraries both the client and the servers link, `protocol/`, `content/` and
  `terrain/`, are in `common/`, and their includes and header guards say so. The bot, which loads
  the servers and plays no part in the game, is in `tools/bot/` beside the other tools, and the
  client's translations are in `client/po/`, as the client alone reads them.
- The servers and the bot read the content from `common/content` in the repository they were built
  from, and from `content` beside them in the servers' download, which keeps the folders as they
  were, as do the client's download, the APK and the page in a browser
  (`FileSetting(name, path, released)` in `common/protocol/settings.h`).
- The repository has no empty `tls/` folder. The certificates script makes it, as does Compose for
  the certificates it mounts.
- The README's GIF shows the game at this version, with the help and a game master's rain at sunset
  in the Meadows, and Campus Martius's battle.

## 0.116.2 (2026-12-13)

Written on the second live stream, on top of 0.116.1, with the game masters' commands finished
after it.

- An item can be dropped on the ground from the menu it has in the bag, a whole stack at once, after a
  question that names it. It lies where the player stood for five minutes, each client within 64
  metres draws it, and a click on it picks it up from within four metres, the reach of talking.
  `World`'s `ground` (33) carries the items near a player, in full worlds, and `Item` has `drop`
  (4) and `pick_up` (5).
- The bag and the worn slots show each item as a picture of it, turning slowly while the pointer
  rests on it, with a bigger one in the tooltip (`client/item_previews.h`). The tooltip no longer
  says where an item is worn.
- The minimap has no buttons, and a double click on it opens the map, which fills the window apart
  from the title, with the bottom corners cut, and zooms round the pointer with the wheel. The
  coordinates moved from under the minimap to the map's bottom left corner, and neither map draws
  the trees.
- The character window shows the faction under the bars, where the top left of the screen used to
  show it, and the character stands on the window's background. The player's frame opens it.
- The bars are one colour each, and text is drawn once on whole pixels, without a shadow, which
  makes it sharper on a screen with one pixel to a point.
- Help moved from the button bar into the menu, and the bar lost the character and map buttons and
  the round trip time.
- The crafting window lists the recipes, with the one picked beside the list and one Craft button.
- The chat window keeps the size it's dragged to, and the windows of the trainer, the storyteller,
  the herald and the quests close when the player walks away from the NPC.
- Game masters have five more commands. `/invincible` lets them be hurt, which a game master can't
  be from the moment they join, until they type it. `/invisible` hides them from the players as
  well as the monsters, as the server leaves them out of what the other players get, while the
  other game masters still see them. `/battle` opens the world's Campus Martius, for as long as
  the hours do or for so many minutes, `/time` pins the time of day over their land, and
  `/weather` and `/wind` pin the weather and wind, until `/time auto` and `/weather auto` let go.
  `Input` has `battle` (28), `time` (29), `weather` (30) and `invincible` (31), and `World` has
  `game_master` (34), which goes to a game master alone.
- A player who isn't a game master has no such commands. What they type goes out as chat, `/help`
  lists the players' commands, and the server drops a game master's command from them without a
  word, where it used to say "That's for game masters.". A game master's `/help` adds their
  commands under "For game masters".
- The new lines are in Romanian too.

## 0.116.1 (2026-12-13)

Written on the first live stream, on top of episode 116's code.

- The Meadows have an islet off their south-east shore, eighty metres across, at the end of a
  causeway a player can walk (`IsletHeight` in `terrain/terrain.cc`, from `islet` in `kLands`). A
  client from 0.116.0 draws sea there, and a server from 0.116.0 keeps players off it.
- The map shows while Tab is held as well as on M, the window can be dragged, and a compass in the
  corner points along the heading the camera looks along.
- The minimap leaves the monsters and the other players out. It keeps the land, the gates, the
  NPCs with their quest marks, the towers and the monster you picked, and the map of the whole
  land shows what it did before.
- The hotbar shows a skill once it's learnt. A slot whose skill you don't know yet is an empty
  frame, which fills in when a trainer teaches the skill, where it used to show the skill greyed
  out with the level or Learn.
- A click on the quests under the minimap opens the quest log. Give up and Keep it are the same
  height, as are Log out, Refresh and Continue under the list of worlds.
- Giving up a quest works offline, where the client's world used to leave the quest in the
  log.
- `/help` in the chat lists the chat's commands under the lines, until the next line is said. The
  chat's field runs along the bottom of the window from edge to edge, with the window's cut
  corners, and has no hint in it.
- Game masters have two commands in the chat. `/tp` and two numbers, east and south in metres as
  the minimap has them under it, puts them there at once, if a player can stand there, and
  `/invisible` hides them from the monsters until they type it again or leave. A world takes the
  game masters from `NANOMMO_GAME_MASTERS`, their characters' names with commas between them,
  which Compose passes on from your shell, and a player who isn't one hears "That's for game
  masters.". Offline, the player is one. `Input` has `teleport`, 26, and `vanish`, 27, which a
  server from 0.116.0 ignores.
- The new lines are in Romanian too.

## 0.116.0 (2026-12-11)

- The client for Linux is a download, built on Ubuntu 24.04 with GCC 14 in the Dockerfile's
  `client-package` stage, with the C++ library linked in, the folders beside it and a README
  (`deploy/client-README.md`). A release has it for amd64 and arm64, as
  `nanommo-0.116.0-linux-arm64.tar.gz`, and the arm64 build asks for glibc 2.38, as `objdump -T`
  lists it, which Ubuntu 24.04 and Debian 13 have.
- The login screen has a Server row above the name, which takes a name or an IPv4 address, with a
  port after a colon and 7778 without one (`client/server_address.h`). It starts with the host the
  command line gave, or Android's intent before a login has succeeded, then the last address a login
  succeeded at, which the settings keep, then `localhost`. The client makes the servers at a login, and again for another
  address, and Play offline under the login plays the Meadows, as `--offline` does.
- `scripts/certificates.sh` puts the authority's certificate after the servers' in `server.crt`,
  which the servers send as their chain, adds it to a `server.crt` made before once `openssl
  verify` says the authority signed it, and ends with the SHA-256 fingerprint of the authority at
  the end of `server.crt`, which `docker compose logs certificates` shows, with a warning when
  `ca.crt` isn't that authority.
- A client meets a server whose authority it lacks with a handshake that checks the server holds the
  key of the certificate it sends and closes before a login goes on it (`LearnAuthority` in
  `protocol/tls.h`). After it, the chain has to be the servers' certificate, which names the
  address, and an authority's that signed both, and no other. The login screen
  shows the fingerprint with Cancel and Trust, without the authority's name, which the server picks,
  and Trust keeps it in `authorities/server-<host>_<port>.pem` beside the settings
  (`client/authorities.h`), in a file the player alone can read, which the logins and worlds that
  follow check the servers with. A world's host is checked as a typed address is, and the client
  refuses to check a certificate for a name that's empty or holds a NUL.
- A server whose certificate comes from an authority other than the one trusted for that address is
  refused, and the login screen shows the day it was trusted, with the fingerprint trusted and the
  one sent now, and Trust, which puts the new one in the old one's place, or Cancel, which keeps
  the old one. A saved file without a certificate gets the same panel. The authority trusted for an
  address comes before `NANOMMO_TLS_CA`, which the login screen names while it's set, as a refused
  handshake does when the authority came from there, and a download, built with `NANOMMO_PACKAGE`,
  leaves a `tls/ca.crt` in the folder it starts in alone.
- An APK packed without `tls/ca.crt` asks for the server's authority as a download does, in place
  of playing offline, and on a phone held sideways the login's panel sits under the game's name.
- A release has the client for a browser as `nanommo-0.116.0-web.zip`, from the Dockerfile's
  `web-package` stage, with an `index.html` that opens the page with the gateway on the machine it
  came from, at `ws://` and port 8090 from an `http://` page, and at `wss://` on the page's host
  and port from an `https://` one, where the README's reverse proxy passes it on. In a page, the
  Server row holds the gateway's address, and a gateway at `ws://` on another machine gets the
  password as plain text, which the login screen says.
- Tests of the Server row's addresses, the trusted authorities' files and `LearnAuthority`.
- [Getting started](docs/getting-started.md#binaries) has the downloads, the Server row and the
  fingerprint, as [running a release](docs/deployment.md#from-a-release),
  [the release zip](docs/web.md#the-release-zip) and [the client on Android](docs/android.md) do,
  with decision 63.

## 0.115.0 (2026-12-11)

- A version's tag builds the release on GitHub (`.github/workflows/release.yml`), once the tag is
  found to name the version in `CMakeLists.txt`, with the version's section of this changelog as
  the notes (`scripts/release-notes.sh`). A run by hand makes a draft.
- The servers' images, `server`, `login`, `saver`, `gateway`, `certificates` and `migrations`, are
  built for amd64 and arm64 on GitHub's runners and joined in a manifest list per version at
  `ghcr.io/nenuadrian/nanommo/<name>`.
- `deploy/compose.yaml` and `deploy/env.example`, which a release carries, run the game from the
  images on your machine, with the certificates signed for `NANOMMO_PUBLIC_HOST`. The
  migrations are Flyway with `db/` in it (`db/Dockerfile`).
- A release holds the servers' programs for Linux on both processors, from the Dockerfile's
  `server-package` stage, with `SHA256SUMS`, and in the public repository the attestations of the
  files' provenance and the images'.
- The episodes' code builds and runs on Windows, as `released` has done since 0.97.3, with the
  port of 0.97.3 to 0.97.6 and the ports' fixes of 0.97.8 and 0.97.11, whose sections are below
  0.98.0, and CI's `windows` job. The code since 0.97.0 compiles with Visual Studio 2026's MSVC as
  well. `server/threads.h` names a thread with `SetThreadDescription` on Windows, CMake applies
  rlImGui's patch with Git for Windows' `patch`, as it applies raylib's and prometheus-cpp's, and
  the test of the client's folder takes the backslash that ends it on Windows.
- A world server on port 0, as the tests start them, tries the port the system picks and then 15
  ports at random from the dynamic range, 49152 to 65535, which `PortsToTry` lists. Windows refused
  UDP on a port it had just given TCP, in a block it keeps for UDP, and asking it again handed out
  a number from the same block. A port the server is given is tried once, as before.
- CI's jobs have the time that a private repository's runners take, with two processors and empty
  caches on a branch's first run, which is 180 minutes for `build`, 120 for `debug` and the
  sanitizers, 90 for clang-tidy and 150 for Windows. The sanitizers' job makes room on the disk
  first, as `build` and `debug` do.
- [GitHub releases](docs/releases.md#github-releases) and running
  [your server from a release](docs/deployment.md#from-a-release) are in the docs, with decision
  62.

## 0.114.0 (2026-12-11)

- An iPhone app plays the browser's client in a `WKWebView` over the whole screen
  (`client/ios/App.swift`). `client/ios/build.sh` builds it for the simulator from a web build,
  with `swiftc` and a bundle made by hand, without an Xcode project, and signs it ad hoc.
- The app serves the page, module and data from `nanommo://game/` with a custom scheme handler,
  as a page from a file URL stopped at the loading line.
- The gateway comes from the launch arguments, as `-gateway ws://localhost:8090`, and App Transport
  Security allows a gateway on the local network without TLS. The page's console goes to the app's
  standard output, which `xcrun simctl launch --console` shows.
- In the app the page covers the screen without scrolling or bouncing, the sound starts without a
  tap, a tap on a text field brings the keyboard, and Safari's Web Inspector attaches.
- The browser's client reads the safe area once a second as well as when the screen changes size,
  since the app's web view hands it over a moment after the page starts.
- `client/ios/smoke.sh` installs the app on a simulator, starts it offline and towards the gateway,
  and saves a screenshot of both.
- [Phones](docs/phones.md) has the iPhone app, with decision 61.

## 0.113.0 (2026-12-08)

- The Android app reaches the servers. The host, the transport and `--offline` come from the
  launching intent's extras (`client/args.h`), which `adb shell am start` gives as `--es host`,
  `--es transport` and `--ez offline`, with 10.0.2.2 as the host from an emulator.
- On Android the touch controls and a phone's layout are on, sized by the display's density
  (`PixelsPerPoint()`).
- A tap on a text field opens a bar that the client draws (`client/text_bar.h`) with Android's
  keyboard, which `InputMethodManager` shows when asked over JNI, and the keys become characters
  through Android's `KeyCharacterMap` (`client/android/keyboard.h`).
- Back does what Escape does, and the safe area is the display inside Android's insets
  (`client/android/insets.h`). The manifest turns Android's predictive back off, which Android 16
  turns on for an app that targets 36 and which kept Back from the game. A finger that Android
  cancels, as it does when it takes a swipe from the screen's edge for Back, is one the client
  forgets, which leaves the bar open and the player where they stood.
- `scripts/android-smoke.sh` installs the APK on an emulator, starts it offline and towards the
  servers, and saves a screenshot of both.
- [The client on Android](docs/android.md) has the servers, the extras and what differs in input,
  with decision 60.

## 0.112.0 (2026-12-07)

- The client builds for Android. `cmake --preset android` compiles it with the NDK for `arm64-v8a`,
  with raylib's Android platform on OpenGL ES 3.0 and OpenSSL 3.5.10 built from source
  (`cmake/openssl-android.cmake`), and the build packs and signs `build-android/bin/nanommo.apk` with
  the SDK's `aapt2`, `zipalign` and `apksigner`, without Gradle (`client/android/CMakeLists.txt`).
- `NANOMMO_CLIENT_ONLY` builds the client alone, for Android and for Emscripten, and the new `protoc`
  preset builds protobuf's compiler for this computer in `build-protoc`, which the `web` preset now
  runs too, where it ran the release build's.
- The app reads the files from the APK's assets by the paths a computer's client reads them by
  (`client/files.h`), keeps the settings in the folder Android gives it, and writes lines to
  Android's log.
- The APK carries `tls/ca.crt` when the repository has one, and an APK packed without it plays
  offline, laid out as on a computer.
- The APK's library holds paths from the repository's top, where it would hold the folders of the
  machine that built it (`-ffile-prefix-map`).
- [The client on Android](docs/android.md) is new, with decision 59.

## 0.111.0 (2026-12-02)

- `LayOut` (`client/layout.h`) places each piece of the HUD, where it was on a computer and in a
  phone's places on a touch screen, inside the safe area the page reads from
  `env(safe-area-inset-*)`, which the bag's window opens inside too. On a phone the chat's, the
  bag's and the menu's buttons are in a row under you, with the chat under them and the first quest
  there while it's closed. A phone held upright gets a card asking to turn it sideways, and the
  screens before the world fit a phone held sideways.
- On a touch screen the text fields type through a bar in the page, which a tap on a field
  focuses there and then, so a phone's keyboard comes up (`client/text_field.h`,
  `client/web/library_nanommo.js`).
- The keys' table and the help have the touch controls on a touch screen, in English and Romanian.
- [Phones](docs/phones.md) has a phone's layout, the safe areas, typing through the page's text bar,
  playing from a phone on the same Wi-Fi and what can go wrong, with decision 58.

## 0.110.0 (2026-12-02)

- The client plays by touch in a phone's browser. `TouchScreen()` is on in a page opened with
  `?touch=1`, on a screen whose pointer is a finger, or once a finger touches it, and off on a
  computer and with `?touch=0`.
- The client keeps track of each finger, by what it landed on (`client/touch.h`). A floating stick
  in the bottom left walks at full length and runs past 75% of the reach, a tap on the ground walks
  there and keeps what's picked, a tap on a monster picks it, and a tap on the target's frame lets
  go. A finger dragged across the world turns the camera, and two pinch it.
- The swing is a button in the bottom right, with the other skills on two arcs round it, seven at a
  time, and a button to turn their page. `Hotbar` keeps the state apart from the drawings, the bar
  and the arcs.
- The GUI takes a finger as a touch screen, with a long press for the right button and the mouse
  taken off the screen after a lift. The bag's menu has Split, crafting has a round button, and on
  a phone the menu lists the windows.
- On a touch screen the bag's and the menu's buttons sit along the bottom, in the middle, the chat
  starts closed, and the quests and the round trip under the minimap stay off the skills' arcs.
- [Phones](docs/phones.md) is new, with decision 57, and [Debugging](docs/debugging.md)'s gdbserver
  runs gdb with `--entrypoint gdb`, so `^C` reaches it.

## 0.108.0 (2026-12-01)

- The `debug` preset builds the client and the client tests too, and the debug image has xdotool.
  `compose.debug.yaml` has a `client` service, in the `debug` profile, which runs gdb on the debug
  client, offline, under `xvfb-run`, with Docker's init first, and publishes 2345 on this machine
  for gdbserver.
- gdb's printers have the client's interpolation, the snapshots and the figures it draws, and
  their check a case for the client (`GdbPrinters.Client`).
- `.lldbinit` has LLDB's summaries of a player, a monster and a snapshot, and maps `/src` to the
  repository, for LLDB on a Mac.
- [Debugging](docs/debugging.md) has the client under gdb, breakpoints in a frame loop and on a key
  press, the interpolation's lines, signals, gdbserver, and LLDB on a Mac, with gdb's commands
  beside LLDB's.

## 0.107.0 (2026-12-01)

- A `debug` preset builds the server and the server tests for a debugger, in `build-debug/`, at `-O0`
  with `-g3` and `-gz`. That server is 75 MB, where the release one is 8.5 MB.
- The Dockerfile's `debug` stage builds it on top of the `build` stage, with gdb, gdbserver and
  `libc6-dbg`, through a second ccache. CI builds it with the slow checks.
- `.gdbinit` has gdb's settings for the game, which the debug image lets it read, and
  `scripts/gdb/nanommo.py` prints a player, a monster and a world as a line each, and a protobuf
  message by name. `pb` prints a message as text, and `$monster` and `$player` find one in a
  world by id. As the image is built, gdb runs one of the world's tests and checks what they
  say (`GdbPrinters.Server`).
- `compose.debug.yaml` runs the worlds from the debug image, which gdb can attach to, with
  `SYS_PTRACE`, seccomp turned off and no limit on cores, which go in `cores/`.
- The server names the threads, `consul`, `tracer` and the storyteller's sixteen `storyteller`,
  which gdb, `top -H` and perf show.
- [Debugging](docs/debugging.md) is a new page, and decision 56 says why we debug with gdb in Linux
  containers, on a separate debug build.

## 0.106.0 (2026-11-28)

- Each of Campus Martius's standards stands on the field as a ring of low stones round a pole, from
  whose top a cloth hangs in the colour of the faction that holds it, or grey while the warden
  does. The compass, the map and the minimap have a diamond for each, in the same colour.
- Each base has three towers, 8 metres from it towards the field's middle, in the campus file's
  new `towers`, each a Tower, a new kind of monster of 3,000 health, which does nothing back and is
  drawn in stones in the faction's colours. Only another faction's players hurt it, and a minute
  after the last blow it's whole again. It falls to the faction that took the most of it, with a
  standard's tie, which everyone there hears, "Fortuna has taken a tower of Concordia.", and stays
  down, a stump, until Campus Martius opens again. The last of a base's towers breaks the base,
  "Fortuna has taken the last tower of Concordia.".
- The towers are the field's second kind of entity in EnTT, a `Tower` with a `Side` and a `Contest`
  and no `Monster`, which go to the clients as monsters of their kind, dead once they've fallen. The
  content's checks refuse a tower for a faction that isn't there, one past the field, and one of a
  kind that isn't a tower.
- Each faction has a score, 1 a rival killed, 10 a standard taken, 25 a tower, and 50 more for a
  base's last, which the field keeps and `Battle`'s new `score` and `towers` carry, with each
  faction's towers standing, in each client's part, which has 66 bytes more room for them. The
  board ranks the factions by their score, with their kills and towers standing under them, and as
  Campus Martius closes, everyone hears who was ahead by it, "Campus Martius has closed, with
  Concordia ahead, on a score of 75.".
- Campus Martius counts the towers taken, `nanommo_towers_taken_total`, by faction, which the
  dashboard and `tools/bench/load.sh` have too, and a tower taken goes to the analytics as a
  `tower`. With 300 bots there, on one Mac, the field takes 37 microseconds of an 11.4 ms tick,
  and the server keeps 20 ticks a second.
- In Campus Martius, a bot whose faction holds two standards goes for the nearest tower of another
  faction first.
- The Romanian has the Tower, the two lines of a tower taken and the two lines of the close by
  score, in place of those by kills.

## 0.105.0 (2026-11-28)

- Each monster in a world says which faction it fights for, in `Monster`'s new `faction`, in every
  piece, a standard's guardian's faction, and none for the rest.
- The client draws a guardian in the faction's colours, with the mark, and another faction's with
  a red name. In Campus Martius your faction's guardian isn't picked by a click, nor are the
  skills drawn. The board has a line of the standards, each in the colour of the faction that holds
  it, and a boss's bar goes under the board there, where it went over it.
- In Campus Martius, one bot in two fights a rival who comes within 6 metres first, and the rest
  go straight for a standard's boss that isn't their faction's, spread over the standards by their
  numbers. CI's bots against the servers with the sanitizers have 30 in Campus Martius.
- With 300 bots there, on one Mac, the field takes 49 microseconds of an 11.0 ms tick, and the
  server keeps 20 ticks a second.

## 0.104.0 (2026-11-28)

- Campus Martius has four standards on the field, in `content/campus.txtpb`, the Eagle in the
  middle, and the Wolf, the Horse and the Boar, each between two bases, 28 metres out. As it opens,
  a Warden of Mars holds each, a boss of 2,000 health with the Bone Colossus's slam and sweep, which
  fights anyone, and gives no experience or loot.
- A standard goes to the faction whose players took the most of the boss's health over the fight,
  and not to the killing blow's, or on a tie, to whichever of them struck last, which everyone
  there hears, "Concordia has taken the Eagle.". Five seconds later a Guardian rises there for that
  faction, at full health, which fights the rivals and spares the players, and another faction takes
  the standard by beating it the same way. Each opening starts again from the wardens.
- The standards' bosses are the game's first entities in EnTT, version 4.0.0, which CMake fetches,
  pinned by hash, in a registry the battle land's world alone has (`server/field.h`). They go to
  the clients as monsters, by ids from the monsters' count, and `Battle`'s new `points` says who
  holds each standard, in each client's part, which has 32 bytes more room for it. The servers
  name a standard in their sentences by `Arg`'s new `point`.
- Campus Martius counts the kills, `nanommo_battle_kills_total`, and the standards taken,
  `nanommo_captures_total`, by faction, and times the field, `nanommo_field_duration_seconds`, and a
  standard taken goes to the analytics as a `capture`. `tools/bench/load.sh` takes `campus`, to
  measure Campus Martius with the bots fighting there.
- The Romanian has the standards, the Warden of Mars, the Guardian, and the two lines of a standard
  taken.
- A world can't be copied, as the field's registry can't, so the world's fuzzer makes a world for
  each input.

## 0.103.0 (2026-11-26)

- Each client's world takes at most 2,400 bytes of players and monsters whole a tick, the most owed
  first, the way Ryzom Core's frontend fills datagrams (`kBudget`, in `server/budget.h`). Each
  tick a piece waits, the priority grows by ten thousand over the distance from the player in
  millimetres, and once it goes it starts again from nothing, so one twice as near goes twice as
  often. What's in the player's fight goes whatever the budget, their unit, the monster and the
  player they've picked, who's fighting them, and a monster whose skill can reach them. With 500
  bots on one Mac, each client gets 63 KB a second, where it got 170, and with 1,200 the server sends
  61 MB a second, where it sent 177, and keeps 15.6 ticks a second, where it kept 12.4. It keeps 20
  ticks a second up to 900 bots, as before, as choosing what goes costs about what it saves.
- What the budget holds back goes by id, in `World`'s new `held_players` and `held_monsters`, and
  the client keeps it as it has it. The server doesn't count it as sent, so it goes whole the next
  time it goes, whatever world the client says it has. The ids come first in each world, in pieces of 128 at most.
- Names, levels, looks and kinds go with each player and monster the first time it goes whole after
  each full world, once a second, and the first time it goes to a client at all, where they went
  with every twentieth world for everyone.
- The client draws each player and monster between the worlds it came in, and carries one the
  server held back on the way it was going for up to half a second (`Interpolation::kMostHeld`).
- The worlds measure each client's world, `nanommo_world_bytes`, and count the players and monsters
  in them by how each went, `nanommo_world_pieces_total`. `tools/bench/load.sh` reports a world's
  mean and p99 bytes, the kilobytes a second each player gets and the share held back, and the
  server dashboard has both.
- The login server turns a 0.102.0 client away, as it does any client of another minor version, and
  a 0.102.0 client would take those held back for gone.
- Decision record 52 says why each client's world takes the nearest first under a budget.

## 0.102.0 (2026-11-25)

- The server finds what each client has of the world already in one lookup a player or monster,
  where it looked for each in every world since the one the client has. It keeps, for each client,
  when the last twenty worlds were sent, and for each piece in the last, the hash and since which
  world it's been the same (`Remembered`, in `server/remembered.h`), and hashes each piece once a
  tick, as it's serialized, where it hashed it again for each client. What each client is sent is
  the same as before. With 1,200 bots on one Mac, finding what the clients have takes 6.6 ms a
  tick, where it took 172 ms, and the server keeps 20 ticks a second to 700 bots, where it kept them
  to 400.
- The bots look at the monsters they have to step out of a skill on the way, where each datagram
  of a world copied the whole world they had (since 0.83.0). Bots that keep up say they have a
  newer world, so the server leaves more out, and with both changes it keeps 20 ticks a second to
  900 bots (`tools/bench/load.sh 100 12`).
- Tracy has a zone for each part of the tick, each client's world and the parts of it, and each message
  between the ticks. The worlds time their broadcast each tick, and the part of it spent finding
  what each client has, `nanommo_broadcast_duration_seconds` and `nanommo_delta_duration_seconds`.
  `tools/bench/load.sh` reports both, and the server dashboard's Tick duration has their means.
- Nothing changes in what the client and the servers say to each other, but the login server turns
  a 0.101.0 client away, as it does any client of another minor version.

## 0.101.0 (2026-11-25)

- Monsters that no player's near think once a second, where every monster thought every tick. A
  monster in a cell whose units a player gets, theirs and two each way, thinks every tick, as
  before; any other, once in 20 ticks (`World::kFarTicks`), on the tick the id gives it, so a
  twentieth of them think in each. It's given all the time it missed when it next thinks, and at
  once when a player comes near, in that tick, so it's sent caught up. A boss thinks every tick.
- A monster that thinks looks for a player to go for among those in the same cell and the eight round
  it (`Around`), rather than among everyone in the land, as the sight is metres and a cell 32.
  With 100 bots at war in the middle of the Meadows, 211 monsters think in a tick where 845 did, in
  220 microseconds where they took 315, and with 400 spread over the island, in 149 where they took
  247. The tick is no faster: the monsters were 7% of it at most.
- The worlds count the monsters that thought in each tick, `nanommo_monsters_thinking`, and time
  them, `nanommo_monsters_duration_seconds`. `tools/bench/load.sh` reports both after each step,
  Tracy shows them as a zone, `monsters`, and the server dashboard's Tick duration has their mean.
- Nothing changes in what the client and the servers say to each other, but the login server turns
  a 0.100.0 client away, as it does any client of another minor version.
- The client builds for a browser again, as in 0.97.1: since 0.90.0, Emscripten's CMake stopped at
  the content graph, which needs smollerGraph, and the graph stays out of a browser's build now.
- The repo's root is tidier, as in 0.97.2: cheat, cinema, bench, fuzz, runner and patches are in
  `tools/`, the scripts run by hand and `certificates.sh` in `scripts/`, and ClickHouse's table is
  `monitoring/clickhouse/events.sql`.
- Flyway 13.13.0, ClickHouse 26.10.9.12 and Pyroscope 2.4.4 in `compose.yaml`, and FrankenPHP 1.13.6
  for the website.
- Decision record 51 says why monsters think once a second far from every player, and look for
  players in the cells round them.

## 0.100.0 (2026-11-23)

- In Campus Martius, players of the other two factions are enemies: their names are red, a click
  picks one, and a blow kills, as in a guild war. Each kill is a line for everyone there, and counts
  for the killer's faction, on the board across the top of the screen, under the target's frame,
  with the time left. As it closes, everyone hears which faction was ahead. The kills are kept while
  it's open, and win nothing yet. Elsewhere, factions are friends, as before.
- `World::Hostile` has rivals, two players sworn to different factions in Campus Martius
  (`Rivals`), besides a duel's opponents and enemies at war, and a rival's kill counts for the
  killer's faction (`BattleKill`). A kill counts for a war only where there's a war between the two
  now. The client's `Enemy` takes the player's faction while they're there, for picking and red
  names.
- `Battle` has `kills`, 2, each faction's since it opened, by id, in Campus Martius. This
  changes what the client and the servers say to each other, so the login server turns a 0.99.0
  client away.
- The kill line now reads for a man or a woman in Romanian. The template has 538 strings, and
  `ro.po` translates them all.
- The bots take `campus`, as they take `war`: sworn, they go to Campus Martius with their heralds
  while it's open, and fight the nearest rival there, or charge the middle.
- Decision record 50 says why factions are enemies in Campus Martius alone, and why the kills are
  kept in memory.

## 0.99.0 (2026-11-23)

- As Campus Martius opens, each sworn player hears "Campus Martius is open for 30 minutes. Each
  faction's herald in the Meadows sends its own there." Your herald's window has To Campus
  Martius while it's open with over a minute left, and says when it opens while it's closed. You
  arrive at your faction's base, behind the loading screen, as in a handover, and go back by your
  herald as it closes, which you hear a minute before, or when you log out, as that's where you're
  saved: nothing saved ever has anyone in Campus Martius. Those sworn to none can't go.
- The chat carries over a move between instances, a handover's too, so the line that says Campus
  Martius has closed is still there when you're back by your herald.
- There, the three factions meet, and still mean nothing in a fight: as anywhere, only duellists
  and guilds at war can hurt each other, and whoever dies there comes back at their faction's base.
- Each world finds the Campus Martius beside it in Consul every two seconds, and Campus Martius that world's
  newest instance, which it sends the players back to, or with none, closes their sessions, which
  saves them by their herald.
- `Input` has `march`, 25, a herald's id; `World` has `battle`, 30, a `Battle`, in every datagram
  while it's open: `left`, the seconds left. This changes what the client and the servers say to
  each other, so the login server turns a 0.98.0 client away.
- Moving players to another instance is `Server::Move` now, which a handover goes through too, and
  which issues each player's token before their lease goes, so that one Redis couldn't issue a token
  for stays, with their lease. What a player sends after their `Move` is dropped.
- Campus Martius's hours and bases are in `ClientHash`, as the herald's window says when it opens.
- The Romanian has Campus Martius's lines. The template has 536 strings, and `ro.po` translates them
  all.
- Decision record 49 says why players go to Campus Martius by their herald, with a `Move`, are
  saved by them, and are sent home as it closes.

## 0.98.0 (2026-11-23)

- Campus Martius, a field for the factions, open for half an hour every day at 19:00 UTC: a fourth
  land, from the world's seed and 3000, with a clearing of 56 metres, a base for each faction forty
  metres out from the middle, and no gate. The look is a dusty field under a bronze light, and it
  greets a player in D minor.
- Each world's Campus Martius is another instance of it, on a separate server, two ports above
  the world's: `campus` on 7779 and `frost-campus` on 7789 in Compose, the world's server with
  `NANOMMO_CAMPUS=1`, which runs the field alone, while the world's instances run the other lands.
  It registers with Consul as `Ember-7779`, with `campus` and `closes` in the Meta; the login
  server's list and a world's handover leave it out, and `Consul::Campus` finds it by the world's
  name. An admin opens it outside the hours with `scripts/campus.sh Ember 10`, a key in Redis
  that runs out as the call ends. Nothing sends players there yet.
- `content/campus.txtpb`, with `campus.proto`, has the hours and the bases, which `ParseCampus` and
  `CheckContent` check: a base for each faction, on the field. Each faction `FIGHTS_IN` it in the
  content graph.
- Prometheus labels a Campus Martius `campus="1"`, and `WorldFallingBehind`, `WorldDown` and the
  ticks' error budget keep it apart from the world, which those ticks would otherwise hide.
- The Romanian has the land, Câmpul lui Marte. The template has 526 strings, and `ro.po`
  translates them all.
- Decision record 48 says why Campus Martius is an instance of the world, on another server, open
  on a schedule.

## 0.97.11 (2026-12-07)

- The tests of a world server's ports ask the system for a port a few times, as a server on port 0
  does, and say why when they can't bind one. On Windows, as in Docker, the number the system gives
  TCP is now and then one taken for UDP already, and Windows' CI failed on it with a single try.
- The README shows the GIF of the game under the introduction, from `docs/screens/`, in place of
  the two screens. 0.97.10 moved the GIF there and took the screens out, while the README, the API
  docs and the version still had the old places, which left the README's three pictures broken.

## 0.97.9 (2026-12-01)

- The README opens with a GIF of the game as it is now, from the login screen to Campus Martius,
  where the cover image was, and the API docs' main page shows it too.
- The README's list of the docs is gone. The pages are in `docs/`, and in the API docs' menu.

## 0.97.8 (2026-11-25)

- A world server on port 0, as the tests start them, listens on a TCP port the system picks and
  binds UDP on the same number, which could be one taken for UDP already. In Docker, the network's
  DNS holds a random UDP port, so now and then a test's server didn't start, as in CI for
  Dependabot's pull request #18. On port 0, it now closes both and asks for another, up to
  eight times. A port it's given is tried once, as before.
- The coverage report is in the API docs' look, light and dark. The first page has the totals, a
  trend across versions of the share of lines run and of the lines there are, and each folder with
  a bar, which opens to the files in it. Each file links to the code, as llvm-cov draws it, in the same
  colours now, under `coverage/files/`, so a link to one of llvm-cov's pages from before, under
  `coverage/coverage/`, is gone. CI keeps the trend's history, `history.json`, with the report,
  and adds each version it measures to the one it published last. The first points, in
  `scripts/coverage/history.json`, are episodes 28 and 29, 0.73.0, 0.80.0, 0.86.1 and 0.97.2.
- The README has a coverage badge beside the builds' badges, which shields.io draws from the
  report's `badge.json`.

## 0.97.7 (2026-11-25)

- The docs say what they mean in full sentences, without a colon to set up what follows, in every
  page, the decision records, the postmortem, their indexes and templates, and the README. A colon
  stays only in code, in the game's lines where they're quoted, and in other people's titles.
  The postmortem and the template have a heading for each part, such as Impact and Root causes,
  where they had a label. An accepted record and a written postmortem still never change what they
  say, and their indexes now allow a change to their wording.
- The island is a page under Worlds and lands, and the client in a browser one under Deployment,
  in the README's list and in the API docs' menu, where `docs/doxygen/filter.sh` files each under
  the parent. Worlds and lands links the island from the lands.
- Deployment lists the gateway, on port 8090, among what the internet reaches on a server, as
  the deploy starts it with the rest, and has a section on the client in a browser. Offline, a
  page needs a web server and nothing else. Online, it needs the gateway behind a reverse proxy
  with a public certificate, which the deploy doesn't set up. On a server, the gateway starts again
  after a crash or a reboot, as the other services do, and Deployment lists Pyroscope and
  ClickHouse among what listens on the server's localhost.
- The client in a browser's page no longer says a page can't reach the servers. It reaches them
  through the gateway, and plays offline without one. Content counts sixteen skills, as
  `content/skills.txtpb` has, where it said four.

## 0.97.6 (2026-11-25)

- On Windows, the build takes `patch` and `sh` from Git for Windows, from beside the `git` it
  finds, and never another on the PATH. GitHub's Windows runners have Strawberry Perl's patch 2.5.9
  on it, which stops at raylib's patch, so CI's first Windows job failed before it built anything.
- CI's Windows job keeps what vcpkg built in GitHub's cache even when the build or a test fails, so
  the run after a failed one doesn't build the MySQL client again.

## 0.97.5 (2026-11-25)

- CI builds the game on Windows too, with Visual Studio 2026's MSVC and vcpkg's libraries, and
  runs the tests there. The runner has no GPU, so the client's tests draw with Mesa's llvmpipe, as
  they do in Docker. A deploy waits for it, as for the other checks, and in a private repository
  it's one of the night's, as Windows' minutes cost twice as much.
- The `windows` preset builds it all and runs the tests from a Developer PowerShell for Visual
  Studio, with `VCPKG_ROOT` set to vcpkg's folder: `cmake --workflow --preset windows`.
  `vcpkg.json` names the MySQL client, libsodium and OpenSSL, which vcpkg installs into the build
  folder. On Windows, CMake takes the MySQL client and libsodium from vcpkg's CMake configs, as
  there's no pkg-config, and `patch` and `sh` from Git for Windows, so the PATH needs nothing but
  Visual Studio's tools.
- The README has a badge for each build: Linux, Windows, clang-tidy, the sanitizers and the
  fuzzers.

## 0.97.4 (2026-11-25)

- The client, the bots and the gateway look up the servers' IPv4 addresses alone, as the servers
  listen on IPv4 alone. On Windows, `localhost` was `::1` first, and Windows gives up on that only
  after two seconds, so a client logged in two seconds late and a bot never got into the world. Now
  both get in at once.
- On Windows, the client keeps the settings after the first save. It writes them to a new file and
  puts that in place of the old one, which POSIX's `rename` does over a file that's there, but
  Windows' doesn't, so every save after the first failed. On Windows, `MoveFileEx` does it now, and
  the settings' test saves twice. Nothing the client and the servers say to each other changes.

## 0.97.3 (2026-11-25)

- nanoMMO builds on Windows, with Visual Studio 2026's MSVC, and the tests pass there. CMake gives
  MSVC warning flags, UTF-8 sources and big object files, and builds protobuf with the C
  runtime as a DLL, as the rest of the game links it. asio's headers come from the `include` folder, since
  `asio/include` is a symbolic link, which Windows makes only in developer mode. Whatever brings in
  `windows.h` through asio goes without `min`, `max`, `Rectangle`, `CloseWindow` and the other
  names raylib has too. The settings, Redis's timeouts and the cinema's pipe to ffmpeg use
  Windows' calls where POSIX's are missing. The build runs `scripts/certificates.sh` with
  `sh`, and the civetweb patch reads the stop flag with civetweb's atomics, not GCC's. smollerGraph
  reads and writes the pages with POSIX's `pread` and `pwrite`, so Windows has no content graph,
  graph tests or `nanommo_graph`.
- `.gitattributes` checks text files out with LF, Windows included. Git for Windows checked them out
  with CRLF, and in a Linux container `#!/bin/sh` with a CR after it isn't found, so `docker build`
  stopped at `scripts/certificates.sh` there. A clone from before, without changes, gets
  LF with `git rm --cached -r -q . && git reset --hard`.
- On Windows, the libraries come from vcpkg: `vcpkg install openssl libsodium libmysql pkgconf`.
  vcpkg's libmysql has no `mysqlclient.pc`, so pkg-config needs one beside vcpkg's `libsodium.pc`.
- On Windows, `localhost` is `::1` first, where the servers don't listen, and Windows gives up on a
  connection there only after two seconds. So a client logs in two seconds late, and a bot never
  gets into the world, but `127.0.0.1` works. Nothing the client and the servers say to each other
  changes.

## 0.97.2 (2026-11-25)

- Flyway 13.13.0, ClickHouse 26.10.9.12 and Pyroscope 2.4.4 in `compose.yaml`, and FrankenPHP
  1.13.6 for the website.
- The top of the repo is tidier. The tools beside the game, `cheat`, `cinema`, `bench`, `fuzz`,
  `runner` and `patches`, are in `tools/`, and the scripts, `coverage.sh`, `deploy.sh`, `doctor.sh`,
  `handover.sh`, `release.sh`, `dependencies.py` and `certificates.sh`, from `tls/`, in `scripts/`,
  so it's `scripts/doctor.sh` and `scripts/certificates.sh` now. ClickHouse's table is
  `monitoring/clickhouse/events.sql`. Nothing else works differently, but a build folder from
  before has raylib and prometheus-cpp patched already, and CMake patches them again from
  `tools/patches/`, so delete them there once:
  `rm -rf build*/_deps/raylib-* build*/_deps/prometheus-cpp-*`.

## 0.97.1 (2026-11-25)

- The client builds for a browser again. Since 0.90.0, `content/CMakeLists.txt` made the content
  graph, which links smollerGraph, in every build, and a browser's build fetches no smollerGraph,
  so Emscripten's CMake stopped before it compiled anything. The graph, the graph tests and
  `nanommo_graph` are the servers' and the tools' now, as smollerGraph is.

## 0.97.0 (2026-11-23)

- Factions: Concordia, in sky blue, Fortuna, in gold, and Victoria, in crimson, named in Latin
  after the Roman gods of harmony, luck and victory, each with a herald in the Meadows, in a row to
  the west of where new players start. A new character is in none. A click on a herald opens their
  window, and Enlist, and then Swear, as it asks once more, swears you to their faction, for good:
  "You've joined Concordia." Asking again, at any herald, is "You're sworn to Concordia already."
  Factions mean nothing in a fight yet, and guilds have none, so guildmates can be in different
  ones.
- `content/factions.txtpb`, with `factions.proto`, has each faction's id, name, colour and herald,
  a kind of NPC. The NPCs file has the three heralds, kinds 7 to 9, in their factions' colours.
  `ParseFactions` refuses a faction with no colour or no herald, and two with one herald,
  `CheckContent` one whose herald isn't in the NPCs file, and the content graph has a faction the
  herald `ENLISTS` players in, so one whose herald stands nowhere is out of reach. The factions are
  in `ClientHash`.
- `Input` has `enlist`, 24, a herald's id, which `World::Enlist` checks as it does a trainer, and the
  offline world takes too. `Player` has `faction`, 18, which goes with the name, once a second, and
  `Arg` has `faction`, 11, for a faction in a server's sentence. This changes what the client and
  the servers say to each other, so the login server turns a 0.96.0 client away.
- A sworn player has a diamond in their faction's colour before their level and name, as does a
  herald before theirs, and their frame has their faction's name under it.
- A player's faction is saved with the rest of them, through Redis, and the saver writes it to
  `players.faction`, from V18, only where the row has none, so nothing switches it.
- The factions' names are translated, in the context `faction 1`, and stay as they are in Romanian,
  in the heralds' names too: "Vestitorul facțiunii Concordia". The template has 525 strings, and
  `ro.po` translates them all.
- The bots swear to a faction each, in turn by their numbers, at the herald, before their quests.
- Decision record 47 says why a faction is sworn to once, at the herald, why guilds have none, and
  why it means nothing in a fight yet.

## 0.96.0 (2026-11-23)

- What the servers say is in the player's language: a login server's errors, such as a name that's
  taken, and what a world says in the chat, the refusals, such as a bag that's full, a trade's, a
  duel's and a war's news, a guild's, what a monster dropped, a quest's progress and prizes, and a
  boss's fall, and the offline world's. Each goes as a `Message`: the English, with `$0` to `$9`,
  which is the key, as a client string's English is, and the args, numbers, names players gave,
  which stay as they are, the content's, by id, and phrases inside it, such as so much gold.
  The client translates it as it shows it, with the content's names in the player's language
  (`client/messages.h`).
- `Chat` has `message`, 4, in place of `text` for a line from nobody, and `npc`, 5, for an NPC who
  speaks, such as a storyteller, which the chat names in the player's language, over a story that
  stays English. `LoginReply` has `why`, 7, the `Message`, beside `error`, the English, which a
  client before 0.96.0 shows. This changes what the client and the servers say to each other, so
  the login server turns a 0.95.0 client away, in English.
- On the servers, `Msg` and `MsgN`, for a plural, make a sentence with the English
  (`protocol/messages.h`), and a refusal is a `Refusal`, a status with the English as the message
  and the sentence as the payload, so the logs and the tests read the English as before. A list is
  a sentence of "$0 and $1" and "$0, $1", so each language can join it differently, and so many of an
  item takes that item's plural, "a Bone" and "$0 Bones", in place of an s on the end.
- `scripts/po.py extract` takes the servers' sentences from `protocol/` and `server/`, with their
  translators' comments, and a plural for each item from the items file. The template has 512
  strings, and `ro.po` translates them all, without addressing the player. The quest window's "$0
  experience" is a plural, as a quest's prizes in the chat are, and Romanian counts it in points.
- The images, packages and libraries are at their newest versions, from Dependabot's pull
  requests of 22 November: Python 3.15 for the lint stage and the storyteller, transformers 5.23.0,
  FrankenPHP 1.13.5, Guzzle 8.5.2, PSR-7 3.5.0, Laravel 13.43.0 and Tinker 3.2.0 for the website,
  Flyway 13.12.2, ClickHouse 26.10.4.207, Mailpit 1.34.0, Loki 3.7.10 and Alloy 1.22.0 in
  `compose.yaml`, and rlImGui's newest commit, hiredis 1.5.1, cpp-httplib 0.67.0 and smollerGraph
  0.20.2, whose API docs link to their code.

## 0.95.0 (2026-11-22)

- The client speaks Romanian. The settings' Interface page has Language: English, Română, and
  Pseudo, each by the native name, and the interface changes as soon as one's picked. The client
  keeps it as `Interface.language`, 6, in `settings.txtpb`: none is English.
- Translations are gettext's PO files, in `po/`: the template, `nanommo.pot`, and `ro.po`, which
  translates all of it without addressing the player, as "tu" or as "dumneavoastră". The client
  reads them (`Catalog`, in `client/translations.h`), with contexts, plurals and fuzzy
  entries, and asks for each string in English, through `Tr`, `TrN` for a plural, `TrLabel` for an
  ImGui label, and `N_` to mark one in a table. What isn't translated shows in English. The build
  copies `po/` next to the client, and the web build preloads it.
- A plural takes as many forms as the language has, by the PO file's `Plural-Forms`, three in
  Romanian, "1 galben", "3 galbeni", "20 de galbeni", where the client used to put an s on the end.
  The sentences with a name or a number in them have placeholders, `$0` to `$9`, which
  `absl::Substitute` fills in, in the translation's order, in place of printf's and the pieces
  `absl::StrCat` glued together. A translation with a placeholder the English hasn't got shows in
  English.
- The content's names, and the quests' words, stay English in the content and in `ClientHash`, and
  the client translates each as it shows it, by kind and id, such as `item 8`
  (`client/names.h`). A widget keeps the English label as the ID, so a window doesn't move as the
  language changes.
- Cinzel, the titles' face, has no ș, ț or ă, so Alegreya Sans Bold is merged into it for the
  letters it lacks.
- Pseudo is made from the template: each string with the letters marked and a third longer, in
  brackets, so that one that isn't translated, or doesn't fit, shows on the screen.
- `scripts/po.py` writes the template from the client's sources and the content (`extract`), merges
  it into each language as msgmerge would, with what's changed fuzzy and what's gone obsolete
  (`update`), and checks them (`check`), which CI's lint stage runs: the template and each language
  up to date, each file readable, each plural with the language's forms, each translation with the
  English's placeholders, no `##`, and no ş or ţ for Romanian's ș and ț.
- The server's sentences, such as a login server's error or a world's line in the chat, stay
  English until 0.96.0.

## 0.94.2 (2026-11-22)

- The API docs link each class, function and file to the code, highlighted, at the line that
  defines it, and their menu links to the repository on GitHub. They have the gateway's, the
  cinema's and the red-team client's code too.
- The decision records were a list of pages after the docs, with their template among them. The
  index groups them by what they're about, on GitHub and in the API docs, where each group is a
  page under Decisions, with the records under it. Reliability and the postmortems, which the
  README lists, weren't in the API docs at all, and are now, each postmortem under Postmortems.
- The README's cover, in `.github`, wasn't copied into the API docs, so it didn't show.

## 0.94.1 (2026-11-22)

- You choose your shirt's colour as you make a character, from the six players' colours, with a
  swatch each under Hair colour, and Random picks one too. Before, the colour came from the
  character's id, which there isn't until Create, so the preview showed one colour and the
  character came out in another. `Looks` has an optional `shirt`, 5, which goes in `players`'
  `shirt`, from V17, nullable: a character from before has none, and their id still picks it.
  Adding to what the client and the servers say to each other isn't what a patch does, but
  this field is optional, and a 0.94.0 client leaves it out and draws as before.
- The bots at war wait at their side's camp, in lines of five 8 metres west (Red) or east (Blue) of
  where new players come in, until all their side is in the guild, or for a minute and a half, and
  then charge. Before, each fought as soon as it was in, where it came into the world, so a war of
  bots was one heap of them. `bench/chaos.sh war-replay`'s kills start once the guilds are full.
- How many characters an account can have in a world is one number now, `kCharactersPerWorld` in
  `protocol/limits.h`, which the login server and the client both read. Each had four separate ones
  before, so changing one would have left the client offering a character the server turns
  away, or hiding one it would make.

## 0.94.0 (2026-11-22)

- Character creation. Entering a world where you have nobody goes straight to making someone, and
  New character, under your characters while you have fewer than four there, opens it too. You
  name them, step through the builds, Slight and Broad, and the ways to wear the hair, from Short
  to Bald, and pick a skin and a hair colour from swatches, while they stand on the stage in the
  kit they'll start with, turning as you drag them. The screen starts with looks picked at random,
  so that new players don't all start out alike, Random picks again, and Create makes them.
- Looks are places in the rig's builds and in the figures file's skins, hair colours and ways to
  wear the hair, and builds and hairs have names, `Build.name` and `Hair.name`. `LoginRequest`'s
  `looks`, 13, a `Looks`, carries them. The login server has no content to count them by, so it
  keeps any up to 255 (`Characters::kMostLook`), and each client wraps each round to what the lists
  have: a look out of range draws as one there is, the same for everyone. They go in `players`'
  `build`, `skin`, `hair_color` and `hair`, from V16, nullable: a character from before 0.94.0 has
  none, and the id still picks the looks, so nobody wakes up as someone else. The bots and the
  red-team client send none.
- `CharacterListing`'s `looks`, 9, dress the characters' screen, and a world reads them from MySQL
  as the character enters it, and sends them in `Player`'s `looks`, 17, once a second with the
  name, as they never change.
- Once logged in, the worlds and the characters have no logo over them, and nothing's on the floor
  under the character picked. The buttons that do something are one height, and side by side one
  width: Enter the world and Delete, Delete and Keep, New character, Random and Create.
- Names over heads show while the pointer's on someone, or they're picked, and otherwise as the
  settings say. The settings' Interface page has "Names over heads": always over monsters, other
  players, NPCs or you, each off to begin with, and with their health, their level and a player's
  guild, each on (`Interface.nameplates`, 4, in `client/settings.proto`). An NPC with a quest for
  you shows the mark anyway. "Show the minimap", `Interface.minimap`, 5, can take the minimap off
  the screen, and the quest tracker moves up into that place. The minimap loses the plate with the
  land's name.
- O opens the settings, and H the help, with a page each for moving, fighting, items, quests,
  guilds and duels, chat, and the keys, which are the settings' list. The bag's count of slots used
  is gone, and the line on throwing things away and the map's on clicking to walk are in the help.
  The buttons in the bottom right are round, like the chat's, with nothing behind them, and have
  one for your quests and one for the help. The character window loses the ring of light on the
  floor, and the name, level and land under the figure.
- T opens your quests: those you're on, with a tick by each you've killed enough for, and those
  you've done, the highest id first, each with who gave it, what it asks for, how far you've got
  and what it gives. Give up asks whether you're sure, as what you've killed for it goes too, and
  sends `Input`'s `give_up`, 23, with the quest's id. The world takes it off you
  (`World::GiveUp`), and the giver offers it again. A quest you've turned in stays done.

## 0.93.0 (2026-11-21)

- Crafting, wherever you are. K opens the crafting window, with the recipes of your level and
  below, what each takes, as how many you have in your bag of how many it needs, what it makes and
  in how long, and a Craft button. A recipe takes from the bag, never from what you wear, nor from
  what you offer in a trade, and takes the seconds it says, with a bar over the hotbar. Moving, a swing or
  a skill, a blow, dying, a trade that opens, a duel you say yes to and leaving stop it, and you
  lose nothing. Once it's done, the world checks the bag again, and takes what it takes and gives
  what it makes, as one change to the bag, saved once.
- Recipes are content, in `content/recipes.txtpb`: twelve bones carve a Bone Buckler, from level 1,
  the sword and ten bones bind a Bone Sword, with 18 damage, from level 2, and a Bone Sword and
  twenty bones temper an Ash Blade, from level 4. The two new items are the Bone Buckler and the
  Bone Sword.
- The content graph needs all a recipe takes before a new player reaches it, in rounds that add
  `CRAFTS` until one adds nothing, and `Cycles` refuses an item that leads back to the same item through
  recipes. `nanommo_graph` prints both.
- `Input`'s `craft`, 22, starts or stops a recipe, three at once and then one a second, and `World`'s
  `crafting`, 29, says what you're making and how long you've been at it. The recipes are in
  `ClientHash`.
- Each thing made is an event for the analytics, `craft`, with the item and how many.

## 0.92.0 (2026-11-21)

- A war's score counts each kill once. Each kill has a unique id, and the saver inserts it as
  a row of `war_kills`, from V15, with `INSERT IGNORE`, so a batch it reads again, as one MySQL
  committed while Redis hung, adds nothing. A war's score is how many of those rows each side has.
  `guild_wars`' `challenger_kills` and `challenged_kills` aren't written any more, and stay for
  0.91.0's servers.
- A player scores for a war once every five minutes at most, whoever kills them, so that friends
  on either side can't farm a war's score. The kill still happens.
- While a guild is at war, nobody leaves it, nobody's removed from it, it can't be disbanded, and a
  character in it can't be deleted, until the war's over.
- The worlds count the war kills they hand the saver, `nanommo_war_kills_total`.
- `nanommo_bot` takes `war` after the transport, which sends half the bots into each of two
  guilds, Red and Blue, whose first bots found them, take them to war and ask the rest in. The two
  sides fight each other.
- `bench/chaos.sh war-replay` has Redis hang once the saver has a batch of war kills, and compares
  the kills the worlds counted with the scores. Before the fix, three runs out of three counted
  some twice: 196 kills scored 200, 264 scored 265, 267 scored 281.
- The red-team client's `farm` and `feed` farm a war's score: fifteen kills scored 15 to 0 in six
  minutes before, and seventeen scored 2 to 0 in six and a half after.

## 0.91.0 (2026-11-21)

- Guild wars. A guild's leader asks another guild in the world to war with `/war` and the name,
  and the other's leader asking back is a yes. For half an hour, the players of the two can hurt
  each other anywhere, and their blows kill, with the ten seconds' wait, and give no experience and
  drop nothing. A guild is in one war at a time, until the time is up. Wars are in MySQL, in
  `guild_wars`, from V14, and the asks in Redis, for a minute.
- The enemy guild's players have red names over their heads, and a click picks one as a duel
  opponent is picked. A skill that hits all around hits every enemy it reaches. The guild window
  shows the war: the enemy, the kills both ways and how long it has left.
- Each kill is a line in both guilds' chat, and goes into Redis's `war_kills` stream with the tick's
  save. The saver adds the kills to their wars' scores in MySQL, which the worlds read back every
  five seconds, as they do the wars.
- The protocol has `GuildAction`'s `war`, 11, and `Guild`'s `war`, 4, a `GuildWar`.

## 0.90.2 (2026-11-21)

- Walking diagonally is smooth again. The server walks a diagonal no faster than a straight line,
  but the client walked you with W and D as they were, about 41% faster, before the server
  answered, so each world it sent pulled you back. `WalkAlong`, which both use, keeps the direction
  to a length of one now, so the client's guess and the server come out the same.
- The windows' panels lose the gems at their top corners, as the website's did.

## 0.90.1 (2026-11-20)

- The game builds with a separate httplib again, 0.65.0, set up for ThreadSanitizer. smollerGraph's
  `sg` names httplib too, at 0.60.1, and was declared first, so that httplib won, and looked names up
  on a thread of glibc's that ThreadSanitizer can't follow, which crashed `Tracing.PostsToACollector`
  under it. smollerGraph is now declared after our httplib.
- The content graph's code passes clang-tidy: `Relationship` checks both names are in the graph, and
  `Names` and `Unreachable` check each cell has a value, before they use it.

## 0.90.0 (2026-11-20)

- The content is checked as a graph, in smollerGraph, the graph database from a separate series, which
  the build fetches at v0.20.0: the content tests fail when a new player can't get to a land, a
  monster, an NPC, a quest, an item or a skill, or a quest's monster is out of reach.
  `nanommo_graph` writes the graph for smollerGraph's `sg` to serve, with the explorer.

## 0.89.0 (2026-11-18)

- Redis and MySQL answer in time or count as down: 250 milliseconds for each Redis reply, a second
  to connect to MySQL and three for each read or write, and after a timeout, neither is asked again
  for a moment, a second for Redis, five for MySQL. A world that's more than a second behind lets the
  ticks it missed go, rather than running them back to back.
- The saver keeps each batch in Redis until MySQL has it, so a saver that dies mid-flush loses
  nothing.
- A trade that Redis can't save is called off: both sides leave, unsaved. Before, the one who stayed
  kept what they were given, and the one who'd left kept it too.
- A login gives up after five seconds, `kLoginDeadline`, in the client, the bots and the red-team
  client. The bots count their logins by result, `nanommo_bot_login_duration_seconds`, and the login
  server lists the worlds from the last half a minute when Consul doesn't answer.
- The first postmortem, in `docs/postmortems/`, of a chaos run that dropped every player in Ember.

## 0.88.0 (2026-11-18)

- Service level objectives, with error budgets: 99.9% of each world's ticks within their 50
  milliseconds, 99% of logins answered within five seconds, and MySQL no more than 30 seconds behind
  Redis 99.9% of the time. Prometheus records each every 30 seconds, and alerts on how fast a
  budget burns, over an hour and six hours, as a page, and over three days, as a ticket:
  `TicksBurningBudget`, `TicksDrainingBudget`, `LoginsBurningBudget`, `SavesBurningBudget`. A
  dashboard, nanoMMO reliability, shows each budget left this month and how fast it's going.
  Prometheus keeps 31 days, on a separate volume.
- The login server serves metrics on port 9467: how long it took to answer each request, by what
  came of it, `nanommo_login_duration_seconds`. The saver's `nanommo_saver_flushed_timestamp_seconds`
  is when the last good flush ended, and `nanommo_unsaved_players` how many wait. The worlds count
  the players they drop without saving them, `nanommo_players_dropped_total`, by why.
- `bench/chaos.sh`, chaos experiments in staging, one fault at a time, while bots play: Redis or
  MySQL frozen, stopped or slow, the saver killed mid-flush, the login server frozen, Consul stopped,
  Alloy frozen. It reports what the metrics, logs and traces saw as JSON, and refuses a deployment's
  stack.
- The bots log in again after losing their world, with a backoff that doubles, with jitter.

## 0.87.0 (2026-11-18)

- Distributed tracing. The login server, the worlds and the saver trace the work they do for a
  request, and send the spans in OpenTelemetry's protocol, OTLP, as JSON over HTTP, to the collector
  `NANOMMO_OTLP_ENDPOINT` names: Alloy, in Compose, which keeps the traces worth keeping and sends
  them to Tempo, at http://localhost:3200. Without it, a server traces nothing. The tracer is
  part of the servers, `server/tracing.h`, with W3C Trace Context's `traceparent`.
- A request to the login server is a trace, with checking or hashing the password as one of the
  spans. Entering a world is one trace across the login server and the world, as the token's record
  in Redis carries it, and so is a handover across the two instances of a world. A trade is one
  trace from the world, through the trades stream, which carries it too, to the saver. Each call to
  Redis, statement to MySQL and request to Consul made for a request is a span, which names what it
  asks, and leaves out the keys and values. The tick isn't traced, nor the client, nor going through a
  gate.
- The lines the servers print for a traced request end with the trace's id, `trace_id=`, which
  opens the trace from Grafana's logs, and a trace opens the lines. Alloy keeps every trace with an
  error, every one over 100 milliseconds, and a tenth of the rest.
- Grafana has Tempo as a data source, a dashboard of traces, nanoMMO traces, with who calls whom,
  and exemplars that open a metric's trace. Prometheus takes the metrics Tempo makes from the spans
  with the remote-write receiver, and anonymous visitors to Grafana can edit, as Explore is an
  editor's. The worlds and the saver count the spans they drop, `nanommo_spans_dropped_total`.
- A MySQL connection keeps the reads it's prepared, and runs one again in a round trip rather than
  two. The traces found it: with MySQL two milliseconds away, a player's hello took 19 milliseconds
  of the world's tick thread, and takes 9.9 now.

## 0.86.1 (2026-11-18)

- The weather's code passes clang-tidy again: what falls and what glows get the land from `Draw`,
  which checks there is one, and the crickets' chirps step through time in a `while` loop rather
  than a `for` loop over a `float`. They sound the same as before.
- The gateway's tests no longer race. The echo server they stand in for a world with closed the
  acceptor from the test's thread while the server's thread waited in `accept`, which ThreadSanitizer
  caught. A separate connection now lets that thread go.

## 0.86.0 (2026-11-17)

- Snow falls above 19 metres in the Meadows, where the ground is white. Ash tumbles over the
  Ashlands, and in a firestorm, embers fall, burst into sparks where they land, and spread rings of
  light on the lava, while the fire lights the smoke red.
- Fireflies over the Meadows' grass at night, wisps in the Crypt, and sparks rising off the
  Ashlands' lava.
- The weather and the time of day have their sounds, made as the game starts, which are rain, on
  the ground and on the water, wind, fire, lava, crickets, birds, owls, drips, and thunder that
  comes as long after the flash as sound takes to come that far. Where there are recordings in
  `assets/sounds/`, the rain, the fire and gusts of wind are real, and going through a gate
  sounds like a teleport.
- `nanommo_cinema` films the time of day and the weather, over a player's shoulder, with the game's
  sound and music under the shot, lists a land's peaks and shores, and draws as the game does unless
  a film asks for cel shading.

## 0.85.0 (2026-11-17)

- Day and night: the server sends each land's time of day with each world, `World.sky`, worked out
  from the wall clock, and a day takes 40 minutes. The sun rises in the east and sets in the west,
  the moon lights the night, and the stars come out. The Crypt's night stays.
- Weather: the server sends each land's weather too, in spells of 6 to 15 minutes, by each land's
  odds: rain, storms, cloud and morning mist in the Meadows, ash and fire in the Ashlands, and mist
  in the Crypt. The client greys the sky under the rain and the cloud, and pulls the fog in under
  the mist. Rain falls and splashes, and wets the ground, which the sun dries, and storms throw
  lightning that lights up the sky.
- The settings' Sky page is gone. Graphics has Weather and Day and night, to turn either off.

## 0.84.0 (2026-11-16)

- A world boss: the Bone Colossus, in the Meadows at 8, -44, four and a half metres tall, level
  10, with 6000 health and a leash of twenty metres. A kind of monster with `phases` in the
  monsters file is a boss, and each phase starts as the health falls to a share of the most, with
  a list of skills and adds it calls up. The Colossus slams and sweeps from full health, throws a
  Bone Lance too from 60%, calling up three Skeletons, and a Bone Storm from 30%, calling up three
  Ash Skeletons. The content refuses phases that don't go down the health from 100%, a skill the
  kind doesn't have, and adds of a kind that isn't there, or none.
- Each monster keeps a threat table, of the health each player's blows have taken, and goes for
  whoever's taken the most, not whoever hit it last. A boss that nobody who's hurt it is left
  within the leash of goes home, back at full health and in the first phase, and can't be hurt on
  the way. The adds go then, and fall with it as it dies.
- A boss's death is everyone's who took at least 5% of the health: each gets the experience, a
  roll of the loot and a kill for their quests. The land hears that it's fallen, and to whom,
  thirty seconds before it's back, and as it is, on a new channel, `CHANNEL_LAND`, which
  the chat shows in bold. A kind's `respawn_ms` is how long it lies dead, and the Colossus's is two
  minutes.
- A bar across the top of the screen follows the boss you've picked, or one within thirty metres
  of you: the name, the health, a mark where each phase starts, and the phase it's in, which each
  world sends as `Monster.phase`. The content's hash takes in where the phases start. A tall
  monster's name is over the head, and a click anywhere on it picks it.
- The bots go for a boss within sixty metres of them before anything else, and run out of a
  narrow cone by the side. A bot swings at a monster from six metres, which the server runs it in
  from, and thinks again from where it is once it's out of a skill, so that it keeps at a big
  monster that moves. A boss stands firm: a blow doesn't push or throw it, so a crowd can't
  shove it out of the leash.

## 0.83.0 (2026-11-16)

- Monsters' skills: big blows a monster telegraphs, in the monsters file as each kind's `skills`,
  a `CIRCLE` round it or a `CONE` in front of it, which shows on the ground for the
  `telegraph_ms`, and then lands on whoever's still in it, where it was aimed as it started. The
  Ash Skeleton's Ground Slam is a circle of three metres, for 30, after two seconds, and the Crypt
  Skeleton's Bone Sweep a cone 90 degrees wide and four metres long, for 35, after a second and a
  half. The content refuses a telegraph shorter than half a second, and a cooldown shorter than
  it.
- `Monster`'s `skill` and `lands_in` say which skill a monster's using, and how long until it
  lands, and the client draws the shape filling on the ground, in the skill's colour, with a bar under the
  monster's health and the skill's name. The monsters' skills' shapes are in the content's hash.
- The shadows and the rings on the ground are sent to the GPU before the depth mask's back on.
- The bots run out of a monster's skill on the way.

## 0.82.0 (2026-11-16)

- Lag compensation for duels: a blow on a duel opponent is checked against where the attacker's
  client drew them, a moment in the past, and not where they are as it lands, up to 200
  milliseconds back. Each World keeps where the players have been for the last second
  (`server/history.h`), and each numbered input says when the client was drawing everyone, as
  `Input`'s `drawn`. Monsters are hit where they are.
- `nanommo_cheat`'s `stale` says it drew the duel opponent a second before, and gets 200
  milliseconds of it. `duel` says what a client does, to compare with.

## 0.81.0 (2026-11-16)

- Duels: `/duel` and a name asks a player within ten metres, and `/duel yes`, or Duel on the
  question on their screen, says yes. After a countdown of three seconds, in the middle of both
  screens, each can pick the other, as they would a monster, and hit them with a swing or a skill,
  and nobody else can hit either of them. The blow that would leave one no health leaves them one,
  and they lose, and so does one who goes more than 25 metres from the flag, where the one who
  asked stood. Nobody dies in a duel.
- `Input`'s `duel` and `target_player`, `World`'s `duel` and `Player`'s `target_player` carry them,
  and the client gets the duel through the `Link`, in a browser too.

## 0.80.0 (2026-11-16)

- The client's page is `client/web/shell.html`, in place of Emscripten's: the canvas
  fills the window, and the page can't scroll, so Space, which scrolled Emscripten's page, reaches
  the game.
- `nanommo_gateway` takes browsers' pages' WebSockets on port 8090 and connects each to the login
  server (`/login`) or to a world Consul lists (`/world/<host>/<port>`) over TLS, carrying the
  game's messages as they are. It asks Consul for the worlds on another thread, and logs each
  page's connection. Compose runs it, and CI builds the image.
- A page opened with `?gateway=ws://localhost:8090` logs in and plays online, with the world over
  the WebSocket; opened without, it plays offline. `Inbox` files a world server's messages for
  `Connection` and `WebSocketLink` alike.

## 0.79.0 (2026-11-16)

- `nanommo_cheat`'s `twice` plays one character on both of a world's instances, with a token for
  each, and the second saved the bag from before a trade over the trade: three swords from two. A
  character plays on one instance at a time now, the one that has their lease in Redis, and the
  other turns them away. A handover hands each lease to the next instance first.
- An instance that loses a player's lease, as one that stalls for ten seconds does, can't save them
  any more, and drops them.
- Each item that doesn't stack has a unique serial, and each trade is on record, in MySQL's
  `trades` table, with what each side gave. The saver counts the serials that more than one item
  has, as `nanommo_duplicate_items`, and `ItemsDuplicated` fires when there are any.

## 0.78.0 (2026-11-16)

- `nanommo_client --offline` plays without the servers, in a world the client runs with the
  world's library, at the server's tick: the Meadows, with the monsters and NPCs, for one player,
  and nothing saved. Stories, guilds, trades and the other lands say in the chat that they're the
  servers'. A page can't reach the servers, so in a browser, the client plays offline from the
  start.
- raylib is patched (`patches/`) to hand WebGL the bones' matrices transposed, as raylib 6.2
  doesn't for an array of them, and people in a browser grew spindles.

## 0.77.0 (2026-11-16)

- The world's rules are a separate library, `nanommo_world`, without the database or the
  network: the world, the trades, what each player is shown of it, and what their inputs do. The
  server runs the worlds with it, as before.

## 0.76.0 (2026-11-16)

- The client builds for a browser, with Emscripten: `emcmake cmake --preset web`, then
  `cmake --build --preset web`, makes a page that draws with WebGL 2. It shows the login screen,
  and says it has no way to the servers yet.
- Each shader loads through `LoadGlsl`, which gives it WebGL 2's version line in a browser.

## 0.75.0 (2026-11-15)

- `nanommo_cheat` trades with a partner, who runs `take`. `swap` moves the sword it offered once
  the partner's ready, and `run` is ready and leaves at once, each to keep the sword it gives. Both
  made three swords from two, and neither does now.
- What's offered in a trade stays where it is until the trade's over: the server won't move, use,
  wear or throw it away. The trade gives nothing unless each place still has what was offered, and
  a ready is for the offers the player saw, so one that crosses a change to an offer does nothing.
- A trade saves both players at once, as it's done, and a player who leaves is saved as they go.
  Every save into Redis is one transaction.

## 0.74.0 (2026-11-15)

- Monsters drop gold, into their killer's bag, full or not, which shows it under the slots: one to
  five for a skeleton, three to nine for an Ash Skeleton, and six to fourteen for a Crypt Skeleton.
  It's part of the bag's message, and MySQL keeps it in `players.gold`, `V12__players_gold.sql`.
- Trading: `/trade` and a name in the chat asks a player within four metres, and once they ask
  back, a window opens on both screens. Drag items onto it from the bag, type the gold, and press
  Ready, and once both sides are ready, each gets what the other offered.
- This is the simple version of trading, which trusts that what's offered stays where it was.

## 0.73.0 (2026-11-15)

- `CMakePresets.json` names each way the game is built: `cmake --list-presets=all` lists them, and
  `cmake --workflow --preset asan` builds the game with the sanitizers and runs the tests. The
  Dockerfile and CI build with the presets, and the sanitized servers in Compose take `PRESET=tsan`
  where they took `SANITIZE=thread`.
- The game is C++23. The servers' timers hand their lambda to the timer again, without
  `std::function`, and the terrain's and the client's grids are read by row and column,
  `grid[j, i]`, with each index checked against the row or column.
- The sanitizers, the fuzzers, clang-tidy and coverage build with Clang 21, the version in Ubuntu 26.04, as
  Clang 18 crashes on the timers' lambdas.
- `./doctor.sh` checks the compiler can do the C++23 the game uses. On Ubuntu 24.04, that's GCC 14.

## 0.72.0 (2026-11-15)

- `nanommo_cheat`, the server's red-team client, tries what a modified client can: more inputs
  than ticks, a direction a thousand times too long or not a number, a swing from 20 metres, a
  skill sent ten times a tick, and a swing cut short to start the next sooner.
- A skill keeps the timings of the weapon it started with, so a swing whose blow has landed plays
  out when the weapon is put in the bag and back, and the next one doesn't start sooner. It did,
  about twice as often.

## 0.71.0 (2026-11-15)

- `docs/decisions` records why the game is built the way it is: a record for each choice that would
  be costly to undo, with what else we weighed and what it costs us.
- The images build from Ubuntu 26.04, and Compose runs MySQL 26.10 and the newest of the other
  services. The C++ libraries, the website's packages and the storyteller's are up to date too.
- A setting's path is moved rather than copied as it's returned, as clang-tidy asks.

## 0.70.0 (2026-11-14)

- Each world leaves out the players and monsters that haven't changed since the newest world the
  client has whole, and names them by their ids: 7.6 KB a second to each of forty bots, from 16.8.
- The bots send their keys each tick, as the client does.

## 0.69.0 (2026-11-14)

- Everyone else is drawn 100 milliseconds in the past, between two worlds, so they move smoothly when
  worlds come late, and carry on for a moment when one is lost.

## 0.68.0 (2026-11-14)

- Your keys walk you at once, and the server's answer corrects you: the client sends the keys each
  tick, numbered, and the server says which it applied.
- The round trip to the server shows under the minimap.
- How a player walks is a library, `nanommo_walking`, which the server and the client both link.

## 0.67.0 (2026-11-14)

- The guild window lists the guild's players, by rank, with their level and who's playing now.
- The leader makes members officers and officers members, removes anyone, and disbands the guild.
  Officers remove members.

## 0.66.0 (2026-11-14)

- Guilds: found one from the guild window, on G, ask players in by name, talk to it with `/g`, and
  leave it, the leader's place going to who's been in longest. The guild's name shows under each player's.
- Guilds are in MySQL, `V11__guilds.sql`, and invitations in Redis, for a minute.
- A MySQL statement waits two seconds at most for another's lock, and fails as `Aborted`.

## 0.65.0 (2026-11-13)

- `doctor.sh` checks the tools, the libraries, Docker, the ports and the certificates, and ends with
  one command that installs every missing package, with Homebrew or apt.
- The servers, the bots and the client find `tls/` and `content/` in the repository they were built
  from, so they run from any folder.
- A failed handshake says why: a certificate that doesn't name the host asked for, one from another
  authority, or one that's expired, with what to do. A world registered at `localhost`, reached from
  another machine, says to set `NANOMMO_PUBLIC_HOST`.
- `tls/certificates.sh` adds names it's given to the servers' certificate, from the same authority,
  and refuses an address where the folder goes.
- A second server on a machine says the metrics port is taken, where it crashed, and the worlds
  screen says to start one when none is up.
- Compose's MySQL, Redis, ClickHouse, Consul, storyteller and monitoring listen on 127.0.0.1 only.
- GCC builds without a warning for each field a designated initializer leaves out.
- [Getting started](docs/getting-started.md): from a clone to playing, a step at a time.

## 0.64.0 (2026-11-03)

- The hotbar's skills are in slots of brass, each icon in the skill's colour, and dragging one onto
  another swaps them. The client keeps the order in the settings.
- The chat closes into a button, which counts the lines that have come since.
- Items drag for real: the item follows the mouse, each slot lights green where the server would
  take it and red where it wouldn't, and one let go of over no window is thrown away once you say
  so. The client links the server's bag rules for that, and shows a move as soon as it's made,
  until the server's bag comes back.
- The character window lays out what you wear round you, on a lit stage.
- The login, the worlds and the characters are drawn over embers rising in the dark, under the
  game's name, with the character picked on a stage in the middle.
- Loading and dying are in the interface's look.

## 0.63.0 (2026-11-03)

- The interface has a custom look, in the game's colours and two fonts, Cinzel and Alegreya
  Sans, at a scale that follows the window's height, which can be dragged to any size, and a size
  the player sets, from 75 to 150 percent.
- Every window is a panel with the corners cut and the title in gold, and buttons are drawn to
  match.
- The menu bar is gone. Escape closes what's open, then lets go of the monster picked, then opens
  the game's menu, whose settings have a page for the interface, sound, graphics, the sky and the
  keys. Buttons in the bottom right open the character, the bag, the map and the menu.
- Your frame shows your face, and the monster you picked has a frame at the top in the middle.
- A compass along the top, with the monster you picked, the quest givers, the gates and where
  you're walking to on it.
- The minimap is round and in the top right, zooms, and can turn with the camera. The quests are
  under it.

## 0.62.0 (2026-11-03)

- A skill's strides carry the player along the way they faced as it started, on the server, so that
  everyone sees the dash.
- A blow can throw a monster up, keep it in the air, or dash it down. A monster's in the air for two
  seconds at most, and then stands firm for two more. The world message says how high each
  monster is, so a client of 0.61 can't read it, and the login server turns it away.
- Three more kinds of fx: copies left behind a fast move, a flash over the view of the player using
  a skill, and their camera going in.
- Five sword skills, from the trainer: Phantom Rush, Skyrend, Tempest Flurry, Cyclone and Severing
  Moon.

## 0.61.0 (2026-11-03)

- A skill can land more than once, each blow at a separate time and with a separate push, sharing the
  skill's damage out between them, and Whirlwind lands one each time round. Every blow knocks what it
  lands on back a little, over 0.2 seconds, where it used to jump there in one tick.
- A blow that lands holds the player and what it hit still for a moment, from 50 to 90 milliseconds
  and longer for one that pushes further, and they catch up after it. The monster lights up, and
  rocks back away from whoever hit it.
- Two more kinds of fx are the blade lit along the edge and cuts that hang in the air, each with a
  different sound. Thrust, Whirlwind and Earthsplitter light their blades, and Thrust and
  Earthsplitter cut the air.
- Space goes round a chain of three swings, Strike, Return Cut and Overhead Cut, each taking a share
  of the weapon's swing and of the damage, so that holding Space hurts as much over a second as
  before.

## 0.60.0 (2026-11-03)

- The people are built on a custom rig, in `content/rig.txtpb`, a skeleton of 24 joints, with an
  adult's proportions, in two builds, the second broader at the shoulders, and how a person stands,
  idles, walks, runs and dies. The client works out the motions as it loads, so there's nothing to
  download, and a fresh clone draws everyone as a person, never as a cube.
- The walk and the run come from where the feet go: a foot that's down stays where it was put down,
  as the server moves the body on, and the legs bend at the knee to reach it, so the feet don't
  slide.
- In the death, the person falls back, sits down hard and lies on the ground, never under it.
- The content's checks refuse a part of a figure, a way to wear the hair or an item on a joint the
  rig doesn't have, and the rig is in the clients' content hash.
- Mixamo's files, the Dockerfile's `characters` stage and `assets/tools`, which converted them, are
  gone.

## 0.59.0 (2026-11-03)

- The game has a version, one for the client and the servers. The login screen shows it in the
  corner, the client and the servers print it as they start, and the world servers' metrics carry
  it, as the label of `nanommo_build_info`.
- The login server turns away a client of another major or minor version, and says which version
  to get. A client from before versions is told it's too old.
- `dependencies.py` lists the C++ libraries `CMakeLists.txt` fetches, each with the version it's
  pinned to and the newest, and with `--update`, moves them on, each pinned by the SHA-256 of what it
  downloads.
- abseil 20260817.0, raylib 6.2, Dear ImGui 1.93.0, hiredis 1.5.0 and cpp-httplib 0.64.0. raylib
  6.2's `UnloadModel` frees a model's pose and bone matrices too, so the client stops freeing them
  after it.
- Once a week, Dependabot opens pull requests for the actions, the images, the website's PHP
  packages and the storyteller's Python ones, and a workflow opens one for the C++ libraries.
