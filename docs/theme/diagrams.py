"""SVG diagrams for the docs, the series' website and its live streams.

DIAGRAMS has the whole game and the parts of the client and the servers. Boxes are in columns from left to right and link to
their page. Lines turn on vertical tracks in the gap before a column, one track per target box, so lines
that share a track have the same target.

FLOWS has what they send each other over time, from top to bottom, with a lane for each side. A step is a
row of messages between lanes and of work in a lane, and its parts have the number of the step in data-step.

The SVG has classes and no colors. theme.css and the website style it, and their hover scripts read
data-id, data-group, data-a and data-b.

Standard library alone, since the website's scripts import this file from a checkout."""

from html import escape

W, H = 150, 52  # Size of a box.
PAD, LABEL = 10, 26  # Margin of a group around its boxes, and the height of its label.
R = 9  # Corner radius of the lines.
LANE = 44  # Height of the lane for lines above the columns.

GAME = {
    "label": "nanoMMO's architecture",
    "columns": ["Clients", "", "Servers", "", "", "Storage"],
    "gaps": [48, 56, 76, 52, 52],
    "height": 640,
    "nodes": [
        {"id": "desktop", "col": 0, "y": 92, "title": "Desktop client", "sub": "C++ and raylib", "page": "client.md"},
        {"id": "bots", "col": 0, "y": 158, "title": "Bots", "sub": "the load test", "page": "benchmarking.md"},
        {"id": "browser", "col": 0, "y": 324, "title": "Browser client", "sub": "WebAssembly, WebGL 2", "page": "web.md"},
        {"id": "gateway", "col": 1, "y": 324, "title": "Gateway", "sub": "WebSocket, port 8090", "page": "web.md#online-through-the-gateway"},
        {"id": "website", "col": 1, "y": 596, "title": "Website", "sub": "Laravel, port 8080", "page": "website.md"},
        {"id": "login", "col": 2, "y": 92, "title": "Login server", "sub": "accounts, port 7778", "page": "accounts.md"},
        {"id": "ember", "col": 2, "y": 192, "title": "Ember", "sub": "a world, port 7777", "page": "worlds.md", "group": "worlds"},
        {"id": "frost", "col": 2, "y": 258, "title": "Frost", "sub": "a world, port 7787", "page": "worlds.md", "group": "worlds"},
        {"id": "campus", "col": 2, "y": 324, "title": "Campus Martius", "sub": "a battle per world", "page": "factions.md#campus-martius", "group": "worlds"},
        {"id": "next", "col": 2, "y": 390, "title": "Next instance", "sub": "takes over at a deploy", "page": "deployment.md", "group": "worlds"},
        {"id": "mvgpt", "col": 2, "y": 478, "title": "mvGPT", "sub": "stories, port 8000", "url": "https://mvgpt.nenuadrian.com"},
        {"id": "smollergraph", "col": 2, "y": 544, "title": "smollerGraph", "sub": "checks the content", "url": "https://smollergraph.github.io"},
        {"id": "redis", "col": 3, "y": 283, "title": "Redis", "sub": "tokens, saves, streams", "page": "saving.md"},
        {"id": "consul", "col": 3, "y": 356, "title": "Consul", "sub": "the worlds that are up", "page": "worlds.md"},
        {"id": "saver", "col": 4, "y": 150, "title": "Saver", "sub": "Redis to MySQL", "page": "saving.md"},
        {"id": "recorder", "col": 4, "y": 350, "title": "Recorder", "sub": "events to ClickHouse", "page": "monitoring.md#analytics"},
        {"id": "mysql", "col": 5, "y": 150, "title": "MySQL", "sub": "the source of truth", "page": "saving.md"},
        {"id": "clickhouse", "col": 5, "y": 350, "title": "ClickHouse", "sub": "analytics", "page": "monitoring.md#analytics"},
        {"id": "prometheus", "col": 3, "y": 456, "title": "Prometheus", "sub": "metrics", "page": "monitoring.md", "group": "watching"},
        {"id": "alloy", "col": 3, "y": 518, "title": "Alloy", "sub": "gathers logs, traces", "page": "monitoring.md", "group": "watching"},
        {"id": "pyroscope", "col": 3, "y": 580, "title": "Pyroscope", "sub": "profiles", "page": "benchmarking.md", "group": "watching"},
        {"id": "alertmanager", "col": 4, "y": 456, "title": "Alertmanager", "sub": "emails the alerts", "page": "reliability.md", "group": "watching"},
        {"id": "loki", "col": 4, "y": 518, "title": "Loki", "sub": "logs", "page": "monitoring.md", "group": "watching"},
        {"id": "tempo", "col": 4, "y": 580, "title": "Tempo", "sub": "traces", "page": "monitoring.md#tracing", "group": "watching"},
        {"id": "grafana", "col": 5, "y": 518, "title": "Grafana", "sub": "dashboards", "page": "monitoring.md"},
    ],
    "groups": [
        {"id": "worlds", "title": "Worlds", "label": "Worlds", "page": "worlds.md"},
        {"id": "watching", "title": "Monitoring", "page": "monitoring.md"},
    ],
    "tracks": {
        "clients": (2, 26),
        "up": (3, 46),
        "redis": (3, 32),
        "consul": (3, 18),
        "workers": (4, 26),
        "right-mysql": (6, 42),
    },
    "edges": [
        {"a": "desktop", "b": "login", "track": "clients"},
        {"a": "desktop", "b": "worlds", "track": "clients"},
        {"a": "bots", "b": "login", "track": "clients"},
        {"a": "bots", "b": "worlds", "track": "clients"},
        {"a": "browser", "b": "gateway"},
        {"a": "gateway", "b": "login", "track": "clients"},
        {"a": "gateway", "b": "worlds", "track": "clients"},
        {"a": "login", "b": "mysql", "lane": ["up", "right-mysql"]},
        {"a": "worlds", "b": "mysql", "lane": ["up", "right-mysql"]},
        {"a": "website", "b": "mysql", "lane": ["up", "right-mysql"]},
        {"a": "login", "b": "redis", "track": "redis"},
        {"a": "worlds", "b": "redis", "track": "redis"},
        {"a": "website", "b": "redis", "track": "redis"},
        {"a": "login", "b": "consul", "track": "consul"},
        {"a": "worlds", "b": "consul", "track": "consul"},
        {"a": "worlds", "b": "mvgpt", "down": True},
        {"a": "worlds", "b": "smollergraph", "around": 12},
        {"a": "redis", "b": "saver", "track": "workers"},
        {"a": "redis", "b": "recorder", "track": "workers"},
        {"a": "saver", "b": "mysql"},
        {"a": "recorder", "b": "clickhouse"},
        {"a": "clickhouse", "b": "grafana", "down": True},
        {"a": "watching", "b": "grafana"},
    ],
}

CLIENT = {
    "label": "The client's architecture",
    "columns": ["Way in", "Its world", "A frame", "Drawn and played", "On screen"],
    "gaps": [48, 48, 76, 52],
    "height": 380,
    "nodes": [
        {"id": "session", "col": 0, "y": 72, "title": "Session", "sub": "login, entering, moves", "page": "accounts.md#logging-in-from-the-client"},
        {"id": "connection", "col": 0, "y": 190, "title": "Connection", "sub": "TLS, worlds over UDP", "page": "networking.md#packet-loss-over-tcp-and-udp", "group": "link"},
        {"id": "websocket", "col": 0, "y": 256, "title": "WebSocket link", "sub": "to the gateway", "page": "web.md#online-through-the-gateway", "group": "link"},
        {"id": "local", "col": 0, "y": 322, "title": "Local world", "sub": "offline, in the client", "page": "web.md#offline", "group": "link"},
        {"id": "prediction", "col": 1, "y": 190, "title": "Prediction", "sub": "you, before the server", "page": "networking.md#your-own-moves-before-the-server-answers"},
        {"id": "interpolation", "col": 1, "y": 256, "title": "Interpolation", "sub": "others, two ticks back", "page": "networking.md#everyone-else-a-moment-in-the-past"},
        {"id": "reload", "col": 2, "y": 72, "title": "Hot reload", "sub": "content and shaders", "page": "content.md#editing-with-the-game-open"},
        {"id": "app", "col": 2, "y": 223, "title": "App", "sub": "a frame at a time", "page": "frame.md#a-frame-of-the-client"},
        {"id": "platform", "col": 2, "y": 322, "title": "Platform", "sub": "window, keys, touch", "page": "phones.md"},
        {"id": "scenery", "col": 3, "y": 90, "title": "Scenery", "sub": "ground, sea, sky, towns", "page": "graphics.md#drawn-from-code"},
        {"id": "figures", "col": 3, "y": 156, "title": "Figures", "sub": "rigs, moves, fx", "page": "figures.md#characters"},
        {"id": "interface", "col": 3, "y": 256, "title": "Interface", "sub": "HUD and windows", "page": "interface.md#the-interface"},
        {"id": "sound", "col": 3, "y": 322, "title": "Sound", "sub": "music and effects", "page": "sound.md#music"},
        {"id": "renderer", "col": 4, "y": 90, "title": "Renderer", "sub": "camera, light, shadows", "page": "shaders.md#shaders"},
        {"id": "post", "col": 4, "y": 156, "title": "Post-processing", "sub": "the whole frame", "page": "shaders.md#post-processing"},
        {"id": "translations", "col": 4, "y": 256, "title": "Translations", "sub": "from the PO files", "page": "translations.md"},
    ],
    "groups": [
        {"id": "link", "title": "Link", "label": "Link", "page": "networking.md"},
    ],
    # Track name to (following column, distance before it).
    "tracks": {
        "app": (2, 22),
        "scenery": (3, 60),
        "sound": (3, 48),
        "figures": (3, 34),
        "interface": (3, 20),
        "renderer": (4, 22),
    },
    "edges": [
        {"a": "session", "b": "link", "down": True},
        {"a": "link", "b": "prediction"},
        {"a": "link", "b": "interpolation"},
        {"a": "prediction", "b": "app", "track": "app"},
        {"a": "interpolation", "b": "app", "track": "app"},
        {"a": "reload", "b": "app", "down": True},
        {"a": "app", "b": "platform", "down": True},
        {"a": "app", "b": "scenery", "track": "scenery"},
        {"a": "app", "b": "figures", "track": "figures"},
        {"a": "app", "b": "interface", "track": "interface"},
        {"a": "app", "b": "sound", "track": "sound"},
        {"a": "scenery", "b": "renderer"},
        {"a": "figures", "b": "renderer", "track": "renderer"},
        {"a": "renderer", "b": "post", "down": True},
        {"a": "interface", "b": "translations"},
    ],
}

SERVERS = {
    "label": "The servers' architecture",
    "columns": ["Way in", "Tick", "Worlds", "Out", "Services"],
    "gaps": [56, 52, 84, 64],
    "height": 576,
    "nodes": [
        {"id": "login", "col": 0, "y": 112, "title": "Login server", "sub": "accounts, tokens", "page": "accounts.md"},
        {"id": "session", "col": 0, "y": 230, "title": "Session", "sub": "a client, over TLS", "page": "networking.md"},
        {"id": "datagrams", "col": 0, "y": 296, "title": "Datagrams", "sub": "worlds over UDP", "page": "networking.md#packet-loss-over-tcp-and-udp"},
        {"id": "inputs", "col": 1, "y": 230, "title": "Inputs", "sub": "keys at their tick", "page": "networking.md#your-own-moves-before-the-server-answers"},
        {"id": "interest", "col": 1, "y": 362, "title": "Interest", "sub": "32 m cells", "page": "networking.md#what-each-player-gets", "group": "broadcast"},
        {"id": "remembered", "col": 1, "y": 428, "title": "Remembered", "sub": "what a client has", "page": "networking.md#only-whats-changed", "group": "broadcast"},
        {"id": "budget", "col": 1, "y": 494, "title": "Budget", "sub": "48 KB a second", "page": "networking.md#a-budget-for-each-client", "group": "broadcast"},
        {"id": "world", "col": 2, "y": 230, "title": "World", "sub": "fights, trades, quests", "page": "gameplay.md", "group": "copies"},
        {"id": "monsters", "col": 2, "y": 296, "title": "Monsters", "sub": "slower where unwatched", "page": "monsters.md", "group": "copies"},
        {"id": "storyteller", "col": 2, "y": 526, "title": "Storyteller", "sub": "stories, on its threads", "page": "ai/storyteller.md"},
        {"id": "players", "col": 3, "y": 130, "title": "Players", "sub": "loaded and saved", "page": "saving.md"},
        {"id": "leases", "col": 3, "y": 196, "title": "Leases", "sub": "one instance at a time", "page": "saving.md#one-instance-at-a-time"},
        {"id": "chat", "col": 3, "y": 262, "title": "Chat", "sub": "between instances", "page": "chat.md#between-instances"},
        {"id": "events", "col": 3, "y": 328, "title": "Events", "sub": "a Redis stream", "page": "monitoring.md#analytics"},
        {"id": "heartbeat", "col": 3, "y": 394, "title": "Heartbeat", "sub": "on another thread", "page": "worlds.md"},
        {"id": "metrics", "col": 3, "y": 460, "title": "Metrics", "sub": "Prometheus, Tempo", "page": "monitoring.md"},
        {"id": "mysql", "col": 4, "y": 112, "title": "MySQL", "sub": "the source of truth", "page": "saving.md"},
        {"id": "redis", "col": 4, "y": 196, "title": "Redis", "sub": "tokens, saves, streams", "page": "saving.md"},
        {"id": "consul", "col": 4, "y": 394, "title": "Consul", "sub": "the worlds that are up", "page": "worlds.md"},
        {"id": "mvgpt", "col": 4, "y": 526, "title": "mvGPT", "sub": "stories, port 8000", "url": "https://mvgpt.nenuadrian.com"},
    ],
    "groups": [
        {"id": "broadcast", "title": "Broadcast", "label": "Broadcast", "page": "networking.md#what-each-player-gets"},
        {"id": "copies", "title": "Copies", "label": "Copies", "page": "worlds.md#lands"},
    ],
    "tracks": {
        "up": (1, 40),
        "broadcast": (1, 26),
        "copies": (2, 22),
        "players": (3, 62),
        "metrics": (3, 54),
        "leases": (3, 46),
        "heartbeat": (3, 38),
        "events": (3, 30),
        "mysql": (4, 46),
        "redis": (4, 32),
        "right-mysql": (5, -42),
        "right-redis": (5, -28),
        "right-consul": (5, -14),
    },
    "edges": [
        {"a": "login", "b": "mysql", "lane": ["up", "right-mysql"]},
        {"a": "login", "b": "redis", "lane": ["up", "right-redis"]},
        {"a": "login", "b": "consul", "lane": ["up", "right-consul"]},
        {"a": "session", "b": "inputs"},
        {"a": "session", "b": "broadcast", "track": "broadcast"},
        {"a": "datagrams", "b": "broadcast", "track": "broadcast"},
        {"a": "inputs", "b": "copies"},
        {"a": "broadcast", "b": "copies", "track": "copies", "by": 230},
        {"a": "copies", "b": "storyteller", "down": True},
        {"a": "copies", "b": "players", "track": "players", "ay": 262},
        {"a": "copies", "b": "leases", "track": "leases", "ay": 262},
        {"a": "copies", "b": "chat", "ay": 262},
        {"a": "copies", "b": "events", "track": "events", "ay": 262},
        {"a": "copies", "b": "heartbeat", "track": "heartbeat", "ay": 262},
        {"a": "copies", "b": "metrics", "track": "metrics", "ay": 262},
        {"a": "players", "b": "mysql", "track": "mysql"},
        {"a": "players", "b": "redis", "track": "redis"},
        {"a": "leases", "b": "redis", "track": "redis"},
        {"a": "chat", "b": "redis", "track": "redis"},
        {"a": "events", "b": "redis", "track": "redis"},
        {"a": "heartbeat", "b": "consul"},
        {"a": "storyteller", "b": "mvgpt"},
    ],
}

SERVICES = {
    "label": "The services of a world server",
    "columns": ["Way in", "Server", "Services", "Shared", "Way out"],
    "gaps": [48, 58, 74, 56],
    "height": 540,
    "nodes": [
        {"id": "session", "col": 0, "y": 222, "title": "Session", "sub": "a client, over TLS", "page": "networking.md"},
        {"id": "server", "col": 1, "y": 222, "title": "Server", "sub": "logins and the tick", "page": "services.md#the-order-of-a-tick"},
        {"id": "chat", "col": 2, "y": 90, "title": "ChatService", "sub": "channels, whispers", "page": "chat.md", "group": "handlers"},
        {"id": "guilds", "col": 2, "y": 156, "title": "GuildService", "sub": "guilds and their wars", "page": "guilds.md", "group": "handlers"},
        {"id": "friends", "col": 2, "y": 222, "title": "FriendService", "sub": "lists, who comes online", "page": "friends.md", "group": "handlers"},
        {"id": "parties", "col": 2, "y": 288, "title": "PartyService", "sub": "invites, party frames", "page": "parties.md", "group": "handlers"},
        {"id": "actions", "col": 2, "y": 354, "title": "PlayerActions", "sub": "NPCs, items, trades", "page": "trading.md", "group": "handlers"},
        {"id": "campus", "col": 2, "y": 420, "title": "CampusMartius", "sub": "opens the battlefield", "page": "factions.md#campus-martius", "group": "handlers"},
        {"id": "masters", "col": 2, "y": 486, "title": "GameMasters", "sub": "commands, reports", "page": "game-masters.md", "group": "handlers"},
        {"id": "storage", "col": 3, "y": 90, "title": "StorageThread", "sub": "MySQL, off the tick", "page": "saving.md"},
        {"id": "feed", "col": 3, "y": 156, "title": "ChatFeed", "sub": "from other instances", "page": "chat.md#between-instances"},
        {"id": "copies", "col": 3, "y": 222, "title": "Copies", "sub": "lands and who's there", "page": "worlds.md#lands"},
        {"id": "held", "col": 4, "y": 156, "title": "HeldPlayers", "sub": "saves to Redis, leases", "page": "saving.md#one-instance-at-a-time"},
        {"id": "snapshots", "col": 4, "y": 222, "title": "Snapshots", "sub": "units in view, UDP", "page": "networking.md#what-each-player-gets"},
        {"id": "updates", "col": 4, "y": 288, "title": "Updates", "sub": "bags, quests, trades", "page": "networking.md"},
        {"id": "clients", "col": 4, "y": 387, "title": "Clients", "sub": "sends over TCP", "page": "networking.md"},
    ],
    "groups": [
        {"id": "handlers", "title": "The services that take messages", "page": "services.md#what-the-services-do"},
    ],
    "tracks": {"out": (4, 28)},
    "edges": [
        {"a": "session", "b": "server"},
        {"a": "server", "b": "handlers", "by": 222},
        {"a": "handlers", "b": "storage"},
        {"a": "handlers", "b": "feed"},
        {"a": "handlers", "b": "copies"},
        {"a": "handlers", "b": "clients"},
        {"a": "copies", "b": "held", "track": "out"},
        {"a": "copies", "b": "snapshots"},
        {"a": "copies", "b": "updates", "track": "out"},
        {"a": "updates", "b": "clients", "down": True},
    ],
}

CODE = "https://github.com/nanoMMO/nanoMMO/blob/main/"

SOUND = {
    "label": "How a frame turns into sound",
    "columns": ["Moves", "Fights", "Takes", "Shots", "Speakers"],
    "gaps": [16, 60, 48, 48],
    "height": 330,
    "nodes": [
        {"id": "footsteps", "col": 0, "y": 90, "title": "Footsteps", "sub": "a step on the ground", "url": CODE + "client/sound/soundscape.h", "group": "heard"},
        {"id": "leap", "col": 0, "y": 156, "title": "Leap", "sub": "a step on landing", "url": CODE + "client/figures/animator.h", "group": "heard"},
        {"id": "rush", "col": 0, "y": 222, "title": "Rush", "sub": "air past a dash", "url": CODE + "client/figures/animator.h", "group": "heard"},
        {"id": "stow", "col": 0, "y": 288, "title": "Stow", "sub": "a weapon's slide", "url": CODE + "client/figures/slings.h", "group": "heard"},
        {"id": "casts", "col": 1, "y": 90, "title": "Casts", "sub": "a swing or a skill", "page": "sound.md#how-a-fight-sounds", "group": "heard"},
        {"id": "contacts", "col": 1, "y": 156, "title": "Contacts", "sub": "an impact or a hit", "page": "sound.md#hits-on-hard-materials", "group": "heard"},
        {"id": "reports", "col": 1, "y": 222, "title": "Reports", "sub": "a liftoff or a boom", "page": "sound.md#fireworks", "group": "heard"},
        {"id": "takes", "col": 2, "y": 156, "title": "Takes", "sub": "synthesized on demand", "url": CODE + "client/sound/takes.h"},
        {"id": "shot", "col": 3, "y": 156, "title": "Shot", "sub": "a take, by its place", "url": CODE + "client/sound/mixer.h"},
        {"id": "mixer", "col": 4, "y": 156, "title": "Mixer", "sub": "28 voices at once", "page": "sound.md#the-mix"},
        {"id": "callback", "col": 4, "y": 222, "title": "Audio callback", "sub": "of the device", "url": CODE + "client/sound/audio.cc"},
    ],
    "groups": [
        {"id": "heard", "title": "What a frame has to sound", "label": "Of a frame", "page": "sound.md#sound-effects"},
    ],
    "tracks": {},
    "edges": [
        {"a": "heard", "b": "takes"},
        {"a": "takes", "b": "shot"},
        {"a": "shot", "b": "mixer"},
        {"a": "mixer", "b": "callback", "down": True},
    ],
}

VIOLIN = {
    "label": "How the violin is synthesized",
    "columns": ["Score", "Player", "Strings", "Body", "Square"],
    "gaps": [48, 48, 48, 48],
    "height": 196,
    "nodes": [
        {"id": "notes", "col": 0, "y": 72, "title": "Notes", "sub": "of a waltz", "url": CODE + "client/sound/tune.cc"},
        {"id": "hands", "col": 1, "y": 72, "title": "Hands", "sub": "pitch, force, speed", "url": CODE + "client/sound/bowing.h"},
        {"id": "strings", "col": 2, "y": 72, "title": "4 strings", "sub": "stick-slip on the bow", "url": CODE + "client/sound/violin.cc"},
        {"id": "bridge", "col": 2, "y": 150, "title": "Bridge", "sub": "back to all strings", "url": CODE + "client/sound/violin.cc"},
        {"id": "body", "col": 3, "y": 72, "title": "Body", "sub": "127 resonances", "url": CODE + "client/sound/violin.cc"},
        {"id": "ratchet", "col": 3, "y": 150, "title": "Ratchet", "sub": "the clockwork's clicks", "url": CODE + "client/sound/violin.cc"},
        {"id": "echo", "col": 4, "y": 72, "title": "Echo", "sub": "25 reflections, a tail", "url": CODE + "client/sound/violin.cc"},
        {"id": "loop", "col": 4, "y": 150, "title": "Loop", "sub": "88.69 s long", "page": "sound.md#loops-at-a-place"},
    ],
    "groups": [],
    "tracks": {"echo": (4, 24)},
    "edges": [
        {"a": "notes", "b": "hands"},
        {"a": "hands", "b": "strings"},
        {"a": "strings", "b": "bridge", "down": True},
        {"a": "strings", "b": "body"},
        {"a": "body", "b": "echo"},
        {"a": "ratchet", "b": "echo", "track": "echo"},
        {"a": "echo", "b": "loop", "down": True},
    ],
}

LUTE = {
    "label": "How the lute is synthesized",
    "columns": ["Score", "Player", "Strings", "Body", "Courtyard"],
    "gaps": [48, 48, 48, 48],
    "height": 282,
    "nodes": [
        {"id": "tune", "col": 0, "y": 102, "title": "Tune", "sub": "in two voices", "url": CODE + "client/sound/tune.cc"},
        {"id": "plucks", "col": 1, "y": 102, "title": "Plucks", "sub": "the bass 22 ms ahead", "url": CODE + "client/sound/lute.cc"},
        {"id": "delay", "col": 2, "y": 102, "title": "Delay", "sub": "a period long", "url": CODE + "client/sound/lute.cc", "group": "string"},
        {"id": "lowpass", "col": 2, "y": 168, "title": "Low pass", "sub": "at 6.5 kHz", "url": CODE + "client/sound/lute.cc", "group": "string"},
        {"id": "loss", "col": 2, "y": 234, "title": "Loss", "sub": "back into the delay", "url": CODE + "client/sound/lute.cc", "group": "string"},
        {"id": "body", "col": 3, "y": 102, "title": "Body", "sub": "8 resonances", "url": CODE + "client/sound/lute.cc"},
        {"id": "echo", "col": 4, "y": 102, "title": "Echo", "sub": "7 reflections", "url": CODE + "client/sound/lute.cc"},
        {"id": "level", "col": 4, "y": 168, "title": "Level", "sub": "evens out the peaks", "url": CODE + "client/sound/lute.cc"},
        {"id": "loop", "col": 4, "y": 234, "title": "Loop", "sub": "46.08 s long", "page": "sound.md#loops-at-a-place"},
    ],
    "groups": [
        {"id": "string", "title": "A string, as a loop", "label": "Round and round", "url": CODE + "client/sound/lute.cc"},
    ],
    "tracks": {},
    "edges": [
        {"a": "tune", "b": "plucks"},
        {"a": "plucks", "b": "string"},
        {"a": "delay", "b": "lowpass", "down": True},
        {"a": "lowpass", "b": "loss", "down": True},
        {"a": "string", "b": "body"},
        {"a": "body", "b": "echo"},
        {"a": "echo", "b": "level", "down": True},
        {"a": "level", "b": "loop", "down": True},
    ],
}

FIREWORKS = {
    "label": "From the launch of a shell to the frame",
    "columns": ["Start", "Flight", "Of a frame", "Seen and heard"],
    "gaps": [56, 76, 56],
    "height": 304,
    "nodes": [
        {"id": "launch", "col": 0, "y": 156, "title": "Launch", "sub": "a Rocket, by its kind", "url": CODE + "client/scenery/fireworks.h"},
        {"id": "shells", "col": 1, "y": 156, "title": "Shells", "sub": "aged by the game clock", "url": CODE + "client/scenery/fireworks.h"},
        {"id": "gather", "col": 2, "y": 62, "title": "Gather", "sub": "stars as strokes", "url": CODE + "client/scenery/fireworks.cc"},
        {"id": "lights", "col": 2, "y": 128, "title": "Lights", "sub": "under bright bursts", "url": CODE + "client/scenery/fireworks.cc"},
        {"id": "shine", "col": 2, "y": 194, "title": "Shine", "sub": "a flash in the air", "url": CODE + "client/scenery/fireworks.cc"},
        {"id": "reports", "col": 2, "y": 260, "title": "TakeReports", "sub": "what went off", "url": CODE + "client/scenery/fireworks.cc"},
        {"id": "frame", "col": 3, "y": 62, "title": "Draw", "sub": "reflections and frame", "page": "frame.md#a-frame-of-the-client"},
        {"id": "ground", "col": 3, "y": 128, "title": "GlowMap", "sub": "light on the ground", "page": "shaders.md#shaders"},
        {"id": "sky", "col": 3, "y": 194, "title": "Atmosphere", "sub": "sky, clouds, ambient", "page": "sky.md#the-sky"},
        {"id": "sound", "col": 3, "y": 260, "title": "Soundboard", "sub": "a liftoff or a boom", "page": "sound.md#fireworks"},
    ],
    "groups": [],
    "tracks": {"gather": (2, 52), "lights": (2, 30), "shine": (2, 30), "reports": (2, 52)},
    "edges": [
        {"a": "launch", "b": "shells"},
        {"a": "shells", "b": "gather", "track": "gather"},
        {"a": "shells", "b": "lights", "track": "lights"},
        {"a": "shells", "b": "shine", "track": "shine"},
        {"a": "shells", "b": "reports", "track": "reports"},
        {"a": "gather", "b": "frame"},
        {"a": "lights", "b": "ground"},
        {"a": "shine", "b": "sky"},
        {"a": "reports", "b": "sound"},
    ],
}

BLADE = {
    "label": "How the blade of a skeleton finds its target",
    "columns": ["Server", "Target", "Figure", "Rig", "Pose"],
    "gaps": [48, 48, 48, 48],
    "height": 112,
    "nodes": [
        {"id": "world", "col": 0, "y": 66, "title": "World", "sub": "the yaw of a monster", "page": "monsters.md"},
        {"id": "animator", "col": 1, "y": 66, "title": "Animator", "sub": "the player ahead of it", "url": CODE + "client/figures/animator.h"},
        {"id": "aim", "col": 2, "y": 66, "title": "Figure.aim", "sub": "a point on the ground", "url": CODE + "client/figures/animator.h"},
        {"id": "characters", "col": 3, "y": 66, "title": "Characters", "sub": "in the rig's frame", "url": CODE + "client/figures/characters.cc"},
        {"id": "rigging", "col": 4, "y": 66, "title": "Rigging", "sub": "feet, arm, then wrist", "url": CODE + "client/figures/rigged.h"},
    ],
    "groups": [],
    "tracks": {},
    "edges": [
        {"a": "world", "b": "animator"},
        {"a": "animator", "b": "aim"},
        {"a": "aim", "b": "characters"},
        {"a": "characters", "b": "rigging"},
    ],
}

DIAGRAMS = {
    "game": GAME,
    "client": CLIENT,
    "servers": SERVERS,
    "services": SERVICES,
    "sound": SOUND,
    "violin": VIOLIN,
    "lute": LUTE,
    "fireworks": FIREWORKS,
    "blade": BLADE,
}

# "spread" is the distance between lanes.
FLOWS = {
    "skill": {
        "label": "What happens when you use a skill",
        "page": "skills.md#using-a-skill",
        "spread": 280,
        "lanes": [
            {"id": "client", "title": "Your client", "sub": "a key goes down", "page": "client.md"},
            {"id": "world", "title": "World server", "sub": "20 ticks a second", "page": "servers.md"},
            {"id": "others", "title": "Other clients", "sub": "in the cells around you", "page": "networking.md#what-each-player-gets"},
        ],
        "steps": [
            [{"from": "client", "to": "world", "title": "Input", "sub": "skill and target, over TCP"}],
            [{"at": "world", "title": "The next tick", "sub": "checks cooldown and reach"}],
            [
                {"from": "world", "to": "client", "title": "World", "sub": "your motion, over UDP"},
                {"from": "world", "to": "others", "title": "World", "sub": "your motion, over UDP"},
            ],
            [
                {"at": "client", "title": "Draws the move", "sub": "as the world arrives"},
                {"at": "others", "title": "Draw the move", "sub": "60 to 150 ms in the past"},
            ],
            [{"at": "world", "title": "The blow lands", "sub": "partway through the cast"}],
            [
                {"from": "world", "to": "client", "title": "Event", "sub": "who hit whom, over TCP"},
                {"from": "world", "to": "others", "title": "Event", "sub": "who hit whom, over TCP"},
            ],
            [
                {"at": "client", "title": "The damage rises", "sub": "over the target"},
                {"at": "others", "title": "The damage rises", "sub": "smaller than for their blows"},
            ],
        ],
    },
    "moves": {
        "label": "How your moves reach the server and the other clients",
        "page": "networking.md#your-own-moves-before-the-server-answers",
        "spread": 280,
        "lanes": [
            {"id": "client", "title": "Your client", "sub": "a key is held", "page": "client.md"},
            {"id": "world", "title": "World server", "sub": "20 ticks a second", "page": "servers.md"},
            {"id": "others", "title": "Other clients", "sub": "in the cells around you", "page": "networking.md#what-each-player-gets"},
        ],
        "steps": [
            [{"at": "client", "title": "Walks you at once", "sub": "by the server's rules"}],
            [{"from": "client", "to": "world", "title": "Input 41", "sub": "the keys of a tick, over TCP"}],
            [{"at": "world", "title": "Applies input 41", "sub": "one input a tick"}],
            [
                {"from": "world", "to": "client", "title": "World, acked 41", "sub": "where you are, over UDP"},
                {"from": "world", "to": "others", "title": "World", "sub": "where you are, over UDP"},
            ],
            [
                {"at": "client", "title": "Replays 42 and 43", "sub": "from the server's place"},
                {"at": "others", "title": "Draw you walking", "sub": "60 to 150 ms in the past"},
            ],
        ],
    },
    "login": {
        "label": "How a login reaches a world",
        "page": "accounts.md",
        "spread": 216,
        "lanes": [
            {"id": "client", "title": "Client", "sub": "the login screen", "page": "accounts.md#logging-in-from-the-client"},
            {"id": "login", "title": "Login server", "sub": "accounts, port 7778", "page": "accounts.md"},
            {"id": "mysql", "title": "MySQL", "sub": "the source of truth", "page": "saving.md"},
            {"id": "redis", "title": "Redis", "sub": "sessions and tokens", "page": "saving.md"},
            {"id": "world", "title": "World server", "sub": "Ember, port 7777", "page": "worlds.md"},
        ],
        "steps": [
            [{"from": "client", "to": "login", "title": "Name and password", "sub": "over TLS 1.3"}],
            [{"from": "login", "to": "mysql", "title": "SELECT the account", "sub": "with its Argon2id hash"}],
            [{"from": "login", "to": "redis", "title": "SET session:<hex>", "sub": "for 30 minutes of quiet"}],
            [{"from": "login", "to": "client", "title": "Session", "sub": "characters and worlds"}],
            [{"from": "client", "to": "login", "title": "Session, character", "sub": "in place of the password"}],
            [{"from": "login", "to": "redis", "title": "SET token:<hex>", "sub": "for 30 seconds and one use"}],
            [{"from": "login", "to": "client", "title": "Token", "sub": "and where the world is"}],
            [{"from": "client", "to": "world", "title": "Hello", "sub": "with the token, TCP and UDP"}],
            [{"from": "world", "to": "redis", "title": "GETDEL token:<hex>", "sub": "and the lease"}],
            [{"from": "world", "to": "mysql", "title": "SELECT the character", "sub": "then its newer state in Redis"}],
            [{"from": "world", "to": "client", "title": "World", "sub": "20 a second, over UDP"}],
        ],
    },
    "saving": {
        "label": "How a player is saved and loaded again",
        "page": "saving.md",
        "spread": 250,
        "lanes": [
            {"id": "world", "title": "World server", "sub": "20 ticks a second", "page": "servers.md"},
            {"id": "redis", "title": "Redis", "sub": "the newest state", "page": "saving.md"},
            {"id": "saver", "title": "Saver", "sub": "Redis to MySQL", "page": "saving.md"},
            {"id": "mysql", "title": "MySQL", "sub": "the source of truth", "page": "saving.md#migrations"},
        ],
        "steps": [
            [{"at": "world", "title": "A tick ends", "sub": "some players changed"}],
            [{"from": "world", "to": "redis", "title": "HSET player:<id>", "sub": "all in one script"}],
            [{"from": "redis", "to": "saver", "title": "The unsaved players", "sub": "once per 5 seconds"}],
            [{"from": "saver", "to": "mysql", "title": "UPDATE players", "sub": "500 in a statement"}],
            [{"from": "mysql", "to": "world", "title": "The row, at the next login", "sub": "up to 5 seconds old"}],
            [{"from": "redis", "to": "world", "title": "The newer state", "sub": "goes on top of the row"}],
        ],
    },
    "handover": {
        "label": "How a deploy moves the players to the next instance",
        "page": "deployment.md#deploying-without-downtime",
        "spread": 250,
        "lanes": [
            {"id": "old", "title": "This instance", "sub": "gets a SIGTERM", "page": "deployment.md#deploying-without-downtime"},
            {"id": "redis", "title": "Redis", "sub": "players, tokens, leases", "page": "saving.md#one-instance-at-a-time"},
            {"id": "client", "title": "Client", "sub": "in the world", "page": "client.md"},
            {"id": "next", "title": "Next instance", "sub": "the new release", "page": "worlds.md"},
        ],
        "steps": [
            [{"at": "old", "title": "Stops ticking", "sub": "and asks Consul who's next"}],
            [{"from": "old", "to": "redis", "title": "HSET player:<id>", "sub": "each player's state"}],
            [{"from": "old", "to": "redis", "title": "SET token:<hex>", "sub": "one per player"}],
            [{"from": "old", "to": "redis", "title": "EVAL kPass", "sub": "the lease to the next one"}],
            [{"from": "old", "to": "client", "title": "Move", "sub": "host, port and token, over TCP"}],
            [{"from": "client", "to": "next", "title": "Hello", "sub": "with the token"}],
            [{"from": "next", "to": "redis", "title": "GETDEL token:<hex>", "sub": "and loads the player"}],
            [{"from": "next", "to": "client", "title": "World", "sub": "and the play goes on"}],
        ],
    },
    "relay": {
        "label": "How a guild line reaches the members on another instance",
        "page": "chat.md#between-instances",
        "spread": 250,
        "lanes": [
            {"id": "world", "title": "World server", "sub": "where it's said", "page": "servers.md"},
            {"id": "redis", "title": "Redis", "sub": "chat:<world>:live", "page": "chat.md#between-instances"},
            {"id": "campus", "title": "Campus Martius", "sub": "another instance", "page": "factions.md#campus-martius"},
            {"id": "member", "title": "Client", "sub": "a guild member there", "page": "client.md"},
        ],
        "steps": [
            [{"at": "world", "title": "ChatService::GuildSay", "sub": "a line to the guild"}],
            [{"from": "world", "to": "redis", "title": "LPUSH and XADD", "sub": "in one transaction"}],
            [{"from": "redis", "to": "campus", "title": "XREAD BLOCK", "sub": "from the last id it saw"}],
            [{"at": "campus", "title": "ChatService::Hear", "sub": "on the game's thread"}],
            [{"from": "campus", "to": "member", "title": "World", "sub": "with the line, over TCP"}],
        ],
    },
    "blow": {
        "label": "How the server decides on a jump over a low blow",
        "page": "movement.md#jumping-over-a-blow",
        "spread": 480,
        "lanes": [
            {"id": "client", "title": "Your client", "sub": "a moment in the past", "page": "client.md"},
            {"id": "world", "title": "World server", "sub": "20 ticks a second", "page": "servers.md"},
        ],
        "steps": [
            [{"at": "world", "title": "A low blow lands", "sub": "and waits for your answer"}],
            [{"from": "world", "to": "client", "title": "World", "sub": "the moment of the blow, over UDP"}],
            [{"at": "client", "title": "Shows that moment", "sub": "with you in the air, or not"}],
            [{"from": "client", "to": "world", "title": "Input", "sub": "what you had seen by then, over TCP"}],
            [{"at": "world", "title": "Judges the jump", "sub": "within 200 ms of the blow"}],
        ],
    },
    "story": {
        "label": "How a story is written",
        "page": "ai/storyteller.md#how-a-story-is-told",
        "spread": 280,
        "lanes": [
            {"id": "client", "title": "Your client", "sub": "words for an NPC", "page": "client.md"},
            {"id": "world", "title": "World server", "sub": "20 ticks a second", "page": "servers.md"},
            {"id": "teller", "title": "Storyteller", "sub": "a language model", "page": "ai/storyteller.md"},
        ],
        "steps": [
            [{"from": "client", "to": "world", "title": "Input", "sub": "drake helm ash, over TCP"}],
            [{"at": "world", "title": "Checks the request", "sub": "4 m, one story per 10 s"}],
            [{"from": "world", "to": "teller", "title": "POST /v1/completions", "sub": "Words: drake, helm, ash"}],
            [{"at": "teller", "title": "Picks the next token", "sub": "from the 50 likeliest"}],
            [{"at": "teller", "title": "Adds it and goes on", "sub": "for 100 tokens at most"}],
            [{"from": "teller", "to": "world", "title": "The story", "sub": "as JSON"}],
            [{"at": "world", "title": "Cuts it into lines", "sub": "of up to 200 bytes"}],
            [{"from": "world", "to": "client", "title": "Chat", "sub": "to you alone, over TCP"}],
        ],
    },
    "learning": {
        "label": "How a creature learns to walk",
        "page": "ai/reinforcement-learning.md#the-algorithm",
        "spread": 280,
        "lanes": [
            {"id": "policy", "title": "Policy", "sub": "a neural network", "page": "ai/reinforcement-learning.md#what-the-policy-sees"},
            {"id": "body", "title": "MuJoCo", "sub": "ten bodies at a time", "page": "ai/reinforcement-learning.md#the-bodies"},
            {"id": "ppo", "title": "PPO", "sub": "Hades Neural Engine", "page": "ai/reinforcement-learning.md#the-algorithm"},
        ],
        "steps": [
            [{"from": "policy", "to": "body", "title": "Action", "sub": "an angle for each joint"}],
            [{"at": "body", "title": "Moves the body", "sub": "for 20 ms"}],
            [{"from": "body", "to": "policy", "title": "Observation", "sub": "joints, speed and command"}],
            [{"from": "body", "to": "ppo", "title": "10,240 steps", "sub": "with their rewards"}],
            [{"at": "ppo", "title": "Compares the actions", "sub": "with what the critic expected"}],
            [{"from": "ppo", "to": "policy", "title": "New weights", "sub": "a clipped change"}],
        ],
    },
}


def _layout(d):
    """Returns the x of the columns, (x, y, w, h) per box and group, and the x of the tracks."""
    xs = [0]
    for gap in d["gaps"]:
        xs.append(xs[-1] + W + gap)
    box = {n["id"]: (xs[n["col"]], n["y"] - H / 2, W, H) for n in d["nodes"]}
    for g in d["groups"]:
        inside = [box[n["id"]] for n in d["nodes"] if n.get("group") == g["id"]]
        x0 = min(b[0] for b in inside) - PAD
        x1 = max(b[0] + b[2] for b in inside) + PAD
        y0 = min(b[1] for b in inside) - (LABEL if g.get("label") else PAD)
        y1 = max(b[1] + b[3] for b in inside) + PAD
        box[g["id"]] = (x0, y0, x1 - x0, y1 - y0)
    # A virtual column after the last, for tracks to its right.
    edge = [*xs, xs[-1] + W + 56]
    tracks = {name: edge[col] - back for name, (col, back) in d["tracks"].items()}
    return xs, box, tracks


def _route(e, box, tracks, groups):
    """Corner points of a line from box a to box b."""
    a, b = box[e["a"]], box[e["b"]]
    if e.get("down"):
        x = (a[0] + a[2] / 2) if a[2] <= b[2] else (b[0] + b[2] / 2)
        return [(x, a[1] + a[3]), (x, b[1])]
    if "around" in e:  # Down past the boxes between the two, on their left.
        x, y = a[0] + a[2] / 2, a[1] + a[3]
        side, middle = b[0] - e["around"], b[1] + b[3] / 2
        return [(x, y), (x, y + e["around"]), (side, y + e["around"]), (side, middle), (b[0], middle)]
    ya = e.get("ay", a[1] + a[3] / 2)
    yb = e.get("by", b[1] + b[3] / 2)
    if "track" not in e and "lane" not in e:
        # Horizontal line at the height of the box, since a group's side spans a range.
        y = yb if e["a"] in groups and e["b"] not in groups else ya
        return [(a[0] + a[2], y), (b[0], y)]
    start = (a[0] + a[2], ya)
    if "lane" in e:
        up, down = (tracks[t] for t in e["lane"])
        return [start, (up, ya), (up, LANE), (down, LANE), (down, yb), (b[0] + b[2], yb)]
    x = tracks[e["track"]]
    return [start, (x, ya), (x, yb), (b[0], yb)]


def _num(v):
    return f"{v:g}"


def _path(pts):
    """SVG path with rounded corners. The radius is limited by the shorter segment."""
    clean = [p for i, p in enumerate(pts) if i == 0 or p != pts[i - 1]]
    d = f"M{_num(clean[0][0])},{_num(clean[0][1])}"
    for i in range(1, len(clean) - 1):
        p0, p1, p2 = clean[i - 1], clean[i], clean[i + 1]
        l1 = ((p1[0] - p0[0]) ** 2 + (p1[1] - p0[1]) ** 2) ** 0.5
        l2 = ((p2[0] - p1[0]) ** 2 + (p2[1] - p1[1]) ** 2) ** 0.5
        r = min(R, l1 / 2, l2 / 2)
        a = (p1[0] - (p1[0] - p0[0]) / l1 * r, p1[1] - (p1[1] - p0[1]) / l1 * r)
        b = (p1[0] + (p2[0] - p1[0]) / l2 * r, p1[1] + (p2[1] - p1[1]) / l2 * r)
        d += f" L{_num(a[0])},{_num(a[1])} Q{_num(p1[0])},{_num(p1[1])} {_num(b[0])},{_num(b[1])}"
    return d + f" L{_num(clean[-1][0])},{_num(clean[-1][1])}"


def _cut(b, c):
    """Outline of a box with cut corners, like the game's panels."""
    x, y, w, h = b
    pts = [(x + c, y), (x + w - c, y), (x + w, y + c), (x + w, y + h - c), (x + w - c, y + h), (x + c, y + h), (x, y + h - c), (x, y + c)]
    return " ".join(f"{_num(px)},{_num(py)}" for px, py in pts)


def _href(thing, link):
    return thing["url"] if "url" in thing else link(thing["page"])


def svg(name, link):
    """Renders a diagram. link maps a docs page such as networking.md#anchor to a URL.

    Uses xlink:href, because Material's instant navigation assigns to href, which is read-only on
    SVG links and throws."""
    d = DIAGRAMS[name]
    xs, box, tracks = _layout(d)
    groups = {g["id"] for g in d["groups"]}
    lines = [(e, _route(e, box, tracks, groups)) for e in d["edges"]]
    left = min(-24, *(b[0] - 12 for b in box.values()))
    right = max(xs[-1] + W + 24, *(x + 12 for _, pts in lines for x, _ in pts))
    out = [
        f'<svg class="graph" viewBox="{_num(left)} 0 {_num(right - left)} {d["height"]}" '
        f'role="group" aria-label="{escape(d["label"])}">'
    ]
    for i, column in enumerate(d["columns"]):
        out.append(f'<text class="col" x="{_num(xs[i] + W / 2)}" y="18" text-anchor="middle">{escape(column)}</text>')
    for g in d["groups"]:
        b = box[g["id"]]
        label = f'<text x="{_num(b[0] + 12)}" y="{_num(b[1] + 17)}">{escape(g["label"])}</text>' if g.get("label") else ""
        out.append(
            f'<a class="group" role="link" xlink:href="{escape(_href(g, link))}" data-id="{g["id"]}" aria-label="{escape(g["title"])}">'
            f'<polygon points="{_cut(b, 8)}"/>{label}</a>'
        )
    out.append('<g class="edges">')
    for e, pts in lines:
        out.append(f'<path class="edge" d="{_path(pts)}" data-a="{e["a"]}" data-b="{e["b"]}"/>')
    out.append("</g>")
    ports = dict.fromkeys(p for _, pts in lines for p in (pts[0], pts[-1]))
    out.append('<g class="ports">' + "".join(f'<circle cx="{_num(x)}" cy="{_num(y)}" r="3.2"/>' for x, y in ports) + "</g>")
    for n in d["nodes"]:
        b = box[n["id"]]
        group = f' data-group="{n["group"]}"' if n.get("group") else ""
        out.append(
            f'<a class="node" role="link" xlink:href="{escape(_href(n, link))}" data-id="{n["id"]}"{group}>'
            f'<polygon class="face" points="{_cut(b, 6)}"/>'
            f'<text class="title" x="{_num(b[0] + 14)}" y="{_num(n["y"] - 2)}">{escape(n["title"])}</text>'
            f'<text class="sub" x="{_num(b[0] + 14)}" y="{_num(n["y"] + 14)}">{escape(n["sub"])}</text></a>'
        )
    out.append("</svg>")
    return "".join(out)


WORK, TALL = 184, 44  # Size of a box for work in a lane.
HEAD = 30  # Middle of the boxes on top of the lanes.


def _rows(d):
    """The height of each step's middle, and of the end of the lanes."""
    y, ys = HEAD + H / 2 + 16, []
    for step in d["steps"]:
        half = 30 if any("at" in part for part in step) else 27
        ys.append(y + half)
        y += 2 * half
    return ys, y + 6


def flow(name, link):
    """Renders a flow, with the classes of svg() and those of its lanes, steps and arrows."""
    d = FLOWS[name]
    side = (WORK if any("at" in part for step in d["steps"] for part in step) else W) / 2
    x = {lane["id"]: side + i * d["spread"] for i, lane in enumerate(d["lanes"])}
    ys, end = _rows(d)
    margin = 14
    width = max(x.values()) + side + 2 * margin
    out = [
        f'<svg class="graph flow" viewBox="{-margin} 0 {_num(width)} {_num(end + 4)}" role="group" aria-label="{escape(d["label"])}">',
        '<g class="lives">' + "".join(f'<path class="life" d="M{_num(at)},{HEAD + H / 2:g} V{_num(end)}"/>' for at in x.values()) + "</g>",
        '<g class="edges">',
    ]
    for i, (step, y) in enumerate(zip(d["steps"], ys), 1):
        for part in step:
            if "from" in part:
                a, b = x[part["from"]], x[part["to"]]
                way = 1 if b > a else -1
                out.append(f'<path class="edge" d="M{_num(a)},{_num(y)} H{_num(b - 9 * way)}" data-step="{i}" data-a="{part["from"]}" data-b="{part["to"]}"/>')
    out.append("</g>")
    for i, (step, y) in enumerate(zip(d["steps"], ys), 1):
        counts = {}
        out.append(f'<g class="step" data-step="{i}">')
        for part in step:
            title, sub = escape(part["title"]), escape(part["sub"])
            if "at" in part:
                left, top = x[part["at"]] - WORK / 2, y - TALL / 2
                out.append(
                    f'<g class="work" data-at="{part["at"]}"><polygon class="face" points="{_cut((left, top, WORK, TALL), 6)}"/>'
                    f'<text class="title" x="{_num(left + 18)}" y="{_num(y - 3)}">{title}</text>'
                    f'<text class="sub" x="{_num(left + 18)}" y="{_num(y + 13)}">{sub}</text></g>'
                )
                counts[left] = None
                continue
            a, b = x[part["from"]], x[part["to"]]
            way = 1 if b > a else -1
            # Centered on the gap beside the sender, off the lanes that a long line crosses.
            middle = a + way * d["spread"] / 2
            out.append(
                f'<polygon class="tip" points="{_num(b - way)},{_num(y)} {_num(b - 11 * way)},{_num(y - 5)} {_num(b - 11 * way)},{_num(y + 5)}"/>'
                f'<text class="title" x="{_num(middle)}" y="{_num(y - 7)}" text-anchor="middle">{title}</text>'
                f'<text class="sub" x="{_num(middle)}" y="{_num(y + 16)}" text-anchor="middle">{sub}</text>'
            )
            counts[a] = None
        for at in counts:
            out.append(f'<circle class="count" cx="{_num(at)}" cy="{_num(y)}" r="9.5"/><text class="number" x="{_num(at)}" y="{_num(y + 3.8)}" text-anchor="middle">{i}</text>')
        out.append("</g>")
    for lane in d["lanes"]:
        b = (x[lane["id"]] - W / 2, HEAD - H / 2, W, H)
        out.append(
            f'<a class="node" role="link" xlink:href="{escape(_href(lane, link))}" data-id="{lane["id"]}">'
            f'<polygon class="face" points="{_cut(b, 6)}"/>'
            f'<text class="title" x="{_num(b[0] + 14)}" y="{HEAD - 2}">{escape(lane["title"])}</text>'
            f'<text class="sub" x="{_num(b[0] + 14)}" y="{HEAD + 14}">{escape(lane["sub"])}</text></a>'
        )
    out.append("</svg>")
    return "".join(out)


def steps(name):
    """The steps of a flow as (where, title, sub) per part, for the list shown on phones."""
    d = FLOWS[name]
    title = {lane["id"]: lane["title"] for lane in d["lanes"]}
    return [
        [(title[part["at"]] if "at" in part else f'{title[part["from"]]} to {title[part["to"]]}', part["title"], part["sub"]) for part in step]
        for step in d["steps"]
    ]


def columns(name, link):
    """Boxes by column, for the list shown on phones."""
    d = DIAGRAMS[name]
    listed = []
    for i, column in enumerate(d["columns"]):
        items = [{"title": n["title"], "sub": n["sub"], "href": _href(n, link)} for n in d["nodes"] if n["col"] == i]
        if column or not listed:
            listed.append({"name": column, "items": items})
        else:  # A column without a name goes with the one before it.
            listed[-1]["items"] += items
    return listed


def html(name, link):
    """HTML for the docs, the SVG plus the list for phones."""
    if name in FLOWS:
        rows = "".join(
            "<li>" + "".join(f"<span><b>{escape(title)}</b>, {escape(sub)}<small>{escape(where)}</small></span>" for where, title, sub in step) + "</li>"
            for step in steps(name)
        )
        return (
            f'<div class="docs-diagram" data-diagram="{name}"><div class="docs-diagram-scroll">{flow(name, link)}</div>'
            f'<ol class="docs-diagram-list docs-diagram-steps">{rows}</ol></div>'
        )
    items = "".join(
        f'<li><span class="docs-diagram-col">{escape(c["name"])}</span><span class="docs-diagram-chips">'
        + "".join(f'<a href="{escape(i["href"])}">{escape(i["title"])}<small>{escape(i["sub"])}</small></a>' for i in c["items"])
        + "</span></li>"
        for c in columns(name, link)
    )
    return (
        f'<div class="docs-diagram" data-diagram="{name}"><div class="docs-diagram-scroll">{svg(name, link)}</div>'
        f'<ol class="docs-diagram-list">{items}</ol></div>'
    )
