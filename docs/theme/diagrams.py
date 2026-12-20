"""The diagrams of the client and the servers, which the docs show on their overview pages (client.md
and servers.md, through hooks.py) and the series' website under its diagram of the whole game, from
the same boxes and lines here.

A diagram is drawn left to right in columns, like a CI run's graph, with each box a link to the page
that explains it. A line leaves a box at its side and turns on a track in the gap before the next
column, with a track of its own for each box the lines run to, which keeps a shared stretch meaning
"these go to the same box". The SVG carries classes alone, which the docs' theme.css and the website
style in their own looks, and the hover that lights a box's lines reads its data-id, data-group,
data-a and data-b.

It needs the standard library alone, which lets the website's scripts run it from a checkout of the
game."""

from html import escape

W, H = 150, 52  # A box.
PAD, LABEL = 10, 26  # A group's margin round its boxes, and the room its label takes over them.
R = 9  # How far a corner is rounded.
LANE = 44  # The height of a line that runs over the top of the columns.

CLIENT = {
    "label": "The client's architecture",
    "columns": ["Way in", "Its world", "A frame", "Drawn and played", "On screen"],
    "gaps": [48, 48, 76, 52],
    "height": 380,
    "nodes": [
        {"id": "session", "col": 0, "y": 72, "title": "Session", "sub": "login, entering, moves", "page": "accounts.md#logging-in-from-the-client"},
        {"id": "connection", "col": 0, "y": 190, "title": "Connection", "sub": "TLS, worlds over UDP", "page": "networking.md#packet-loss-over-tcp-and-udp", "group": "link"},
        {"id": "websocket", "col": 0, "y": 256, "title": "WebSocket link", "sub": "to the gateway", "page": "web.md#online-through-the-gateway", "group": "link"},
        {"id": "local", "col": 0, "y": 322, "title": "Own world", "sub": "offline, in the client", "page": "web.md#offline", "group": "link"},
        {"id": "prediction", "col": 1, "y": 190, "title": "Prediction", "sub": "you, before the server", "page": "networking.md#your-own-moves-before-the-server-answers"},
        {"id": "interpolation", "col": 1, "y": 256, "title": "Interpolation", "sub": "others, two ticks back", "page": "networking.md#everyone-else-a-moment-in-the-past"},
        {"id": "reload", "col": 2, "y": 72, "title": "Hot reload", "sub": "content and shaders", "page": "content.md#editing-with-the-game-open"},
        {"id": "app", "col": 2, "y": 223, "title": "App", "sub": "a frame at a time", "page": "graphics.md#a-frame-of-the-client"},
        {"id": "platform", "col": 2, "y": 322, "title": "Platform", "sub": "window, keys, touch", "page": "phones.md"},
        {"id": "scenery", "col": 3, "y": 90, "title": "Scenery", "sub": "ground, sea, sky, towns", "page": "graphics.md#drawn-from-code"},
        {"id": "figures", "col": 3, "y": 156, "title": "Figures", "sub": "rigs, moves, fx", "page": "graphics.md#characters"},
        {"id": "interface", "col": 3, "y": 256, "title": "Interface", "sub": "HUD and windows", "page": "graphics.md#the-interface"},
        {"id": "sound", "col": 3, "y": 322, "title": "Sound", "sub": "music and effects", "page": "graphics.md#music"},
        {"id": "renderer", "col": 4, "y": 90, "title": "Renderer", "sub": "camera, light, shadows", "page": "graphics.md#shaders"},
        {"id": "post", "col": 4, "y": 156, "title": "Post-processing", "sub": "the whole frame", "page": "graphics.md#post-processing"},
        {"id": "translations", "col": 4, "y": 256, "title": "Translations", "sub": "from the PO files", "page": "translations.md"},
    ],
    "groups": [
        {"id": "link", "title": "Link", "label": "Link", "page": "networking.md"},
    ],
    # The x of a track, as the column it comes before and how far before it.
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
    "height": 550,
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
        {"id": "storyteller", "col": 2, "y": 494, "title": "Storyteller", "sub": "stories, on its threads", "page": "ai/storyteller.md"},
        {"id": "players", "col": 3, "y": 130, "title": "Players", "sub": "loaded and saved", "page": "saving.md"},
        {"id": "leases", "col": 3, "y": 196, "title": "Leases", "sub": "one instance at a time", "page": "saving.md#one-instance-at-a-time"},
        {"id": "events", "col": 3, "y": 262, "title": "Events", "sub": "a Redis stream", "page": "monitoring.md#analytics"},
        {"id": "heartbeat", "col": 3, "y": 328, "title": "Heartbeat", "sub": "on a thread of its own", "page": "worlds.md"},
        {"id": "metrics", "col": 3, "y": 394, "title": "Metrics", "sub": "Prometheus, Tempo", "page": "monitoring.md"},
        {"id": "mysql", "col": 4, "y": 112, "title": "MySQL", "sub": "the source of truth", "page": "saving.md"},
        {"id": "redis", "col": 4, "y": 196, "title": "Redis", "sub": "tokens, saves, events", "page": "saving.md"},
        {"id": "consul", "col": 4, "y": 328, "title": "Consul", "sub": "the worlds that are up", "page": "worlds.md"},
        {"id": "mvgpt", "col": 4, "y": 494, "title": "mvGPT", "sub": "stories, port 8000", "url": "https://mvgpt.nenuadrian.com"},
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
        "mysql": (4, 46),
        "redis": (4, 32),
        # Past the services, on their right, where the login server's lines come down.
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
        {"a": "copies", "b": "events", "ay": 262},
        {"a": "copies", "b": "heartbeat", "track": "heartbeat", "ay": 262},
        {"a": "copies", "b": "metrics", "track": "metrics", "ay": 262},
        {"a": "players", "b": "mysql", "track": "mysql"},
        {"a": "players", "b": "redis", "track": "redis"},
        {"a": "leases", "b": "redis", "track": "redis"},
        {"a": "events", "b": "redis", "track": "redis"},
        {"a": "heartbeat", "b": "consul"},
        {"a": "storyteller", "b": "mvgpt"},
    ],
}

DIAGRAMS = {"client": CLIENT, "servers": SERVERS}


def _layout(d):
    """The columns' x, each box's and group's rectangle as (x, y, w, h), and the tracks' x."""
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
    # A track can come before a column past the last, as if it stood 56 further on.
    edge = [*xs, xs[-1] + W + 56]
    tracks = {name: edge[col] - back for name, (col, back) in d["tracks"].items()}
    return xs, box, tracks


def _route(e, box, tracks, groups):
    """The corners of a line, from the side of a to the side of b."""
    a, b = box[e["a"]], box[e["b"]]
    if e.get("down"):
        # Down the middle of the narrower, from a's bottom to b's top.
        x = (a[0] + a[2] / 2) if a[2] <= b[2] else (b[0] + b[2] / 2)
        return [(x, a[1] + a[3]), (x, b[1])]
    ya = e.get("ay", a[1] + a[3] / 2)
    yb = e.get("by", b[1] + b[3] / 2)
    if "track" not in e and "lane" not in e:
        # Straight across, at the height of the end that's a box, as a group's side is long.
        y = yb if e["a"] in groups and e["b"] not in groups else ya
        return [(a[0] + a[2], y), (b[0], y)]
    start = (a[0] + a[2], ya)
    if "lane" in e:
        up, down = (tracks[t] for t in e["lane"])
        # Over the top and down past b, into its right side.
        return [start, (up, ya), (up, LANE), (down, LANE), (down, yb), (b[0] + b[2], yb)]
    x = tracks[e["track"]]
    return [start, (x, ya), (x, yb), (b[0], yb)]


def _num(v):
    return f"{v:g}"


def _path(pts):
    """A path through the points with its corners rounded, as far as the shorter side allows."""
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
    """A box's outline with its corners cut, as the game's panels have."""
    x, y, w, h = b
    pts = [(x + c, y), (x + w - c, y), (x + w, y + c), (x + w, y + h - c), (x + w - c, y + h), (x + c, y + h), (x, y + h - c), (x, y + c)]
    return " ".join(f"{_num(px)},{_num(py)}" for px, py in pts)


def _href(thing, link):
    return thing["url"] if "url" in thing else link(thing["page"])


def svg(name, link):
    """The diagram as an SVG, with link turning a page of the docs, as networking.md#anchor, into
    where its box goes. The boxes link through xlink:href, which browsers follow as they do href,
    because Material's instant navigation reassigns the href of each element that has one to resolve
    it, and the href of an SVG link can be read but not set, which threw once per box."""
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
            f'<a class="group" xlink:href="{escape(_href(g, link))}" data-id="{g["id"]}" aria-label="{escape(g["title"])}">'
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
            f'<a class="node" xlink:href="{escape(_href(n, link))}" data-id="{n["id"]}"{group} '
            f'aria-label="{escape(n["title"])}, {escape(n["sub"])}">'
            f'<polygon class="face" points="{_cut(b, 6)}"/>'
            f'<text class="title" x="{_num(b[0] + 14)}" y="{_num(n["y"] - 2)}">{escape(n["title"])}</text>'
            f'<text class="sub" x="{_num(b[0] + 14)}" y="{_num(n["y"] + 14)}">{escape(n["sub"])}</text></a>'
        )
    out.append("</svg>")
    return "".join(out)


def columns(name, link):
    """The boxes by column, for a list in place of the diagram on a phone."""
    d = DIAGRAMS[name]
    return [
        {
            "name": column,
            "items": [{"title": n["title"], "sub": n["sub"], "href": _href(n, link)} for n in d["nodes"] if n["col"] == i],
        }
        for i, column in enumerate(d["columns"])
    ]


def html(name, link):
    """The diagram as the docs show it, the SVG with the list beside it that a phone shows."""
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
