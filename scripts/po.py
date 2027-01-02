#!/usr/bin/env python3
"""Maintains the client's translations, gettext PO files in client/assets/po/.

  extract  writes the template nanommo.pot
  update   merges the template into each PO file, like msgmerge
  check    fails on outdated files, syntax errors and broken translations, for CI

  client/**                   Tr, TrN, TrLabel, N_, ... --+
  server/**, common/protocol  Msg, MsgN ------------------+--extract--> nanommo.pot
  data/*.txtpb                names, emotes --------------+                  |
                                                                          update
                                                                             v
                                                                       <language>.po

A changed string keeps the closest old translation, marked fuzzy. Removed ones
stay at the end of the file as obsolete."""

import argparse
import copy
import difflib
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
PO = ROOT / "client" / "assets" / "po"
TEMPLATE = PO / "nanommo.pot"

# Number of arguments to the 1-based positions of context, English and plural.
KEYWORDS = {
    "Tr": {1: (None, 1, None), 2: (1, 2, None)},
    "TrN": {3: (None, 1, 2), 4: (1, 2, 3)},
    "TrLabel": {1: (None, 1, None)},
    "N_": {1: (None, 1, None), 2: (1, 2, None)},
    "GameButton": {None: (None, 1, None)},
    "WarmButton": {None: (None, 1, None)},
    "BeginPanel": {None: (None, 1, None)},
    "BeginSheet": {None: (None, 1, None)},
    "Stepper": {None: (None, 1, None)},
    "Swatches": {None: (None, 1, None)},
    "FaceSwatches": {None: (None, 1, None)},
}
# The string is an ImGui label, of which the part before "##" is shown.
LABELS = {"TrLabel", "GameButton", "WarmButton", "BeginPanel", "BeginSheet"}

# Sentences from common/protocol/messages.h, made by the servers and the offline world.
SERVER_KEYWORDS = {
    "Msg": {None: (None, 1, None)},
    "MsgN": {None: (None, 1, 2)},
}

# File, list, and the context used by client/i18n/names.h.
CONTENT = [
    ("data/items.txtpb", "items", "item", "An item's name."),
    ("data/skills.txtpb", "skills", "skill", "A skill's name."),
    ("data/skills.txtpb", "parts", "part",
     "A part of the skills players design, a shape, an element or a "
     "modifier."),
    ("data/monsters.txtpb", "kinds", "monster",
     "A kind of monster's name."),
    ("data/npcs.txtpb", "kinds", "npc", "An NPC's name."),
    ("data/quests.txtpb", "quests", "quest", "A quest's name."),
    ("data/recipes.txtpb", "recipes", "recipe", "A recipe's name."),
    ("data/resources.txtpb", "resources", "resource",
     "A crystal or a plant in the wild, which players harvest."),
    ("data/factions.txtpb", "factions", "faction",
     "A faction's name, in Latin, which may stay as it is."),
    ("data/campus.txtpb", "points", "point",
     "A standard's name, in Campus Martius, which the chat has with \"the\"."),
    ("data/figures.txtpb", "hairs", "hair",
     "A way to wear the hair."),
    ("data/rig.txtpb", "builds", "build",
     "A build, a character's shape."),
]
LANDS = "data/world.txtpb"
EMOTES = "data/emotes.txtpb"

HEADER = """\
# nanoMMO's words in English, which each language's PO file translates.
msgid ""
msgstr ""
"Project-Id-Version: nanoMMO\\n"
"MIME-Version: 1.0\\n"
"Content-Type: text/plain; charset=UTF-8\\n"
"Content-Transfer-Encoding: 8bit\\n"
"Plural-Forms: nplurals=2; plural=(n != 1);\\n"
"""

# Minimum similarity in [0, 1] for a fuzzy match.
ALIKE = 0.6

# Romanian uses a comma below, not a cedilla.
MISTAKES = {"ro": {"ş": "ș", "ţ": "ț", "Ş": "Ș", "Ţ": "Ț"}}


class Error(Exception):
    pass


class Entry:
    """One message of a PO file."""

    def __init__(self, id, context=None, plural=None):
        self.context = context
        self.id = id
        self.plural = plural
        self.strings = [""] * (2 if plural is not None else 1)
        # Lines of "# ", "#. ", "#: " and "#, ".
        self.comments = []
        self.extracted = []
        self.references = []
        self.flags = []
        self.obsolete = False

    def key(self):
        return (self.context, self.id)

    def translated(self):
        return all(self.strings) and "fuzzy" not in self.flags


# Minimal C++ lexer, enough to find the calls and their string literals.

CPP_TOKEN = re.compile(
    r"""(?P<comment>//[^\n]*|/\*.*?\*/)
      | (?P<raw>R"(?P<delimiter>[^(\s]*)\((?:.|\n)*?\)(?P=delimiter)")
      | (?P<string>"(?:[^"\\\n]|\\.)*")
      | (?P<char>'(?:[^'\\\n]|\\.)*')
      | (?P<name>[A-Za-z_]\w*)
      | (?P<number>\d[\w.']*)
      | (?P<space>\s+)
      | (?P<punct>::|->|.)""",
    re.VERBOSE | re.DOTALL,
)
ESCAPES = {"n": "\n", "t": "\t", "r": "\r", '"': '"', "'": "'", "\\": "\\"}


def unescape(body, where):
    text = []
    i = 0
    while i < len(body):
        if body[i] != "\\":
            text.append(body[i])
            i += 1
            continue
        if i + 1 >= len(body) or body[i + 1] not in ESCAPES:
            raise Error(f"{where}: an escape there isn't: {body[i:i + 2]}")
        text.append(ESCAPES[body[i + 1]])
        i += 2
    return "".join(text)


def cpp_tokens(text, path):
    """(kind, value, line) without whitespace. String values are still escaped."""
    tokens = []
    line = 1
    for match in CPP_TOKEN.finditer(text):
        kind = match.lastgroup
        value = match.group()
        if kind == "string":
            value = value[1:-1]
        if kind == "comment" and value.startswith("//"):
            value = value[2:].strip()
        if kind != "space":
            tokens.append((kind, value, line))
        line += match.group().count("\n")
    return tokens


def arguments(tokens, start):
    """Arguments of a call as lists of tokens. start is the token after the "("."""
    args = [[]]
    depth = 0
    for i in range(start, len(tokens)):
        kind, value, _ = tokens[i]
        if kind == "punct" and value in "([{":
            depth += 1
        elif kind == "punct" and value in ")]}":
            if depth == 0:
                return args if args != [[]] else []
            depth -= 1
        elif kind == "punct" and value == "," and depth == 0:
            args.append([])
            continue
        args[-1].append(tokens[i])
    return None


def literal(arg, path):
    """Value of an argument made of adjacent string literals, else None."""
    if arg and all(kind == "string" for kind, _, _ in arg):
        return "".join(unescape(value, f"{path}:{line}")
                       for _, value, line in arg)
    return None


def literals(arg, path):
    """Possible values of an argument, a literal or both branches of a ?:."""
    whole = literal(arg, path)
    if whole is not None:
        return [whole]
    found = []
    side = []
    for token in arg + [("punct", ":", 0)]:
        if token[0] == "punct" and token[1] in "?:":
            if literal(side, path) is not None:
                found.append(literal(side, path))
            side = []
        else:
            side.append(token)
    return found


def from_source(path, keywords=KEYWORDS):
    """Entries for the translatable strings of a source file, in order. A
    "Translators:" comment goes to the first string of the next statement."""
    text = (ROOT / path).read_text(encoding="utf-8")
    tokens = cpp_tokens(text, path)
    found = []
    note = None
    for i, (kind, value, line) in enumerate(tokens):
        if kind == "comment":
            if value.startswith("Translators:"):
                note = value[len("Translators:"):].strip()
            elif note is not None and tokens[i - 1][0] == "comment":
                note += " " + value
            continue
        if kind == "punct" and value in ";}":
            note = None
            continue
        if kind != "name" or value not in keywords:
            continue
        if i + 1 >= len(tokens) or tokens[i + 1][1] != "(":
            continue
        # Skip members and other namespaces, such as ImGui::Begin.
        before = [token[1] for token in tokens[max(i - 2, 0):i]]
        if before[-1:] in (["::"], ["."], ["->"]) and \
                before != ["nanommo", "::"]:
            continue
        args = arguments(tokens, i + 2)
        if args is None:
            continue
        spec = keywords[value].get(len(args), keywords[value].get(None))
        if spec is None:
            continue
        context_at, id_at, plural_at = spec
        if id_at > len(args):
            continue
        context = literal(args[context_at - 1], path) if context_at else None
        plural = literal(args[plural_at - 1], path) if plural_at else None
        if (context_at and context is None) or (plural_at and plural is None):
            continue
        ids = ([literal(args[id_at - 1], path)] if plural_at
               else literals(args[id_at - 1], path))
        for id in ids:
            if id is None:
                continue
            if value in LABELS:
                id = id.split("##")[0]
            if not id:
                continue
            entry = Entry(id, context, plural)
            entry.references = [path]
            if note:
                entry.extracted = [note]
                note = None
            found.append(entry)
    return found


# Minimal parser for protobuf's text format.

TEXT_TOKEN = re.compile(
    r"""(?P<comment>\#[^\n]*)
      | (?P<string>"(?:[^"\\\n]|\\.)*"|'(?:[^'\\\n]|\\.)*')
      | (?P<word>[-+]?[\w.]+)
      | (?P<space>\s+)
      | (?P<punct>.)""",
    re.VERBOSE,
)


def read_message(tokens, at, path):
    """Parses fields from tokens[at] to a "}" or the end. Returns the (name, value)
    pairs, nested for messages, and the index where it stopped."""
    fields = []
    while at < len(tokens) and tokens[at] != ("punct", "}"):
        kind, name = tokens[at]
        if kind != "word":
            raise Error(f"{path}: expected a field's name, not {name!r}")
        at += 1
        if tokens[at] == ("punct", ":"):
            at += 1
        value, at = read_value(tokens, at, path)
        fields.append((name, value))
        if at < len(tokens) and tokens[at] in (("punct", ","), ("punct", ";")):
            at += 1
    return fields, at


def read_value(tokens, at, path):
    kind, value = tokens[at]
    if (kind, value) in (("punct", "{"), ("punct", "<")):
        fields, at = read_message(tokens, at + 1, path)
        return fields, at + 1
    if (kind, value) == ("punct", "["):
        values = []
        at += 1
        while tokens[at] != ("punct", "]"):
            item, at = read_value(tokens, at, path)
            values.append(item)
            if tokens[at] == ("punct", ","):
                at += 1
        return values, at + 1
    if kind == "string":
        text = ""
        while at < len(tokens) and tokens[at][0] == "string":
            text += unescape(tokens[at][1][1:-1], path)
            at += 1
        return text, at
    return value, at + 1


def read_text_format(path):
    text = (ROOT / path).read_text(encoding="utf-8")
    tokens = [
        (m.lastgroup, m.group())
        for m in TEXT_TOKEN.finditer(text)
        if m.lastgroup not in ("space", "comment")
    ]
    fields, _ = read_message(tokens, 0, path)
    return fields


def field(fields, name, default=None):
    return next((value for key, value in fields if key == name), default)


def many_of(name):
    """"Bones", and "Lilies". Must match Many() in common/protocol/messages.cc."""
    if name.endswith("y") and name[-2:-1] not in tuple("aeiou"):
        return f"{name[:-1]}ies"
    return f"{name}s"


def counted_item(name):
    """Singular and plural msgid of an item, "a Bone" and "$0 Bones", or "a pair of
    Leather Boots". Must match Counted() in common/protocol/messages.cc."""
    if name.endswith("s"):
        return f"a pair of {name}", f"$0 pairs of {name}"
    article = "an" if name and name[0] in "AEIOU" else "a"
    return f"{article} {name}", f"$0 {many_of(name)}"


def from_content():
    """Names in the content, with the contexts of client/i18n/names.cc."""
    found = []

    def add(path, context, id, note, plural=None):
        entry = Entry(id, context, plural)
        entry.references = [path]
        entry.extracted = [note]
        found.append(entry)

    counted = {
        field(field(quest, "kill", []), "monster")
        for key, quest in read_text_format("data/quests.txtpb")
        if key == "quests"
    }
    for key, spawn in read_text_format("data/npcs.txtpb"):
        if key == "spawns" and field(spawn, "where"):
            add("data/npcs.txtpb", f"npc {field(spawn, 'kind')}",
                field(spawn, "where"),
                "Where someone stands, after their name.")
    for key, cinematic in read_text_format("data/cinematics.txtpb"):
        context = f"cinematic {field(cinematic, 'id')}"
        lines = [line for name, shot in cinematic if name == "shots"
                 for name, line in shot if name == "lines"]
        for line in lines:
            if field(line, "who"):
                add("data/cinematics.txtpb", context, field(line, "who"),
                    "Who speaks in a cinematic.")
            add("data/cinematics.txtpb", context, field(line, "text"),
                "A line of a cinematic.")
    for path, list_field, kind, note in CONTENT:
        for key, each in read_text_format(path):
            if key != list_field:
                continue
            name = field(each, "name", "")
            if not name:
                continue
            id = field(each, "id")
            context = f"{kind} {id}" if id is not None else kind
            add(path, context, name, note)
            if kind == "item":
                one, many = counted_item(name)
                add(path, context, one,
                    "So many of an item, as the servers say it: $0 is how "
                    "many.", plural=many)
            if kind == "monster" and id in counted:
                add(path, context, f"$0 {name}",
                    "So many of a kind of monster, as a quest asks for: $0 "
                    "is how many.", plural=f"$0 {many_of(name)}")
            if kind == "monster":
                for key, skill in each:
                    if key == "skills" and field(skill, "name"):
                        add(path, f"{context} skill {field(skill, 'id')}",
                            field(skill, "name"), "A monster's skill.")
            if kind == "quest" and field(each, "text"):
                add(path, context, field(each, "text"),
                    "What a quest's giver says, giving it.")
            if kind == "quest":
                for key, meet in each:
                    if key != "meet":
                        continue
                    for part, page in meet:
                        if part == "text":
                            add(path, context, page,
                                "What someone says once the quest's player "
                                "comes to meet them.")
                for key, visit in each:
                    if key == "visit" and field(visit, "where"):
                        add(path, context, field(visit, "where"),
                            "A place that a quest asks to visit.")
                if field(each, "thanks"):
                    add(path, context, field(each, "thanks"),
                        "What a quest's giver says once it's done.")
            if kind == "npc":
                for key, line in each:
                    if key == "lines" and field(line, "text"):
                        add(path, context, field(line, "text"),
                            "What an NPC says, over the quests.")
    return found


def from_lands():
    """Names of the lands, towns and crossings in the world file, which are also map keys."""
    found = []
    for key, land in read_text_format(LANDS):
        if key != "lands":
            continue
        entry = Entry(field(land, "name", ""), "land")
        entry.references = [LANDS]
        entry.extracted = ["A land's name, which \"The $0\" makes a title."]
        found.append(entry)
        town = field(field(land, "town", []), "name", "")
        if town:
            entry = Entry(town, "town")
            entry.references = [LANDS]
            entry.extracted = ["A town's name."]
            found.append(entry)
        for key, stage in land:
            if key == "stages" and field(stage, "goal"):
                entry = Entry(field(stage, "goal"), "stage")
                entry.references = [LANDS]
                entry.extracted = [
                    "What the players in a dungeon have to do next."]
                found.append(entry)
        crossing = field(field(land, "crossing", []), "name", "")
        if crossing:
            entry = Entry(crossing, "crossing")
            entry.references = [LANDS]
            entry.extracted = [
                "A stone circle with the gates to other lands. The tall "
                "stones have fires on top, like candles."]
            found.append(entry)
    return found


def from_emotes():
    """Chat lines of the emotes. The servers send them like Msg, without a context."""
    found = []
    for key, emote in read_text_format(EMOTES):
        if key != "emotes" or not field(emote, "says"):
            continue
        entry = Entry(field(emote, "says"))
        entry.references = [EMOTES]
        entry.extracted = ["What the players nearby read as a player strikes "
                           "an emote, where $0 is the name of the player."]
        if field(emote, "needs_pet"):
            entry.extracted.append("$1 is the name of their pet.")
        found.append(entry)
    return found


def sources_in(*patterns):
    return sorted(
        str(path.relative_to(ROOT))
        for pattern in patterns
        for path in ROOT.glob(pattern)
        if not path.name.endswith("_test.cc")
    )


def extract():
    """Entries of the template, without duplicates. The first occurrence counts."""
    client = [e for path in sources_in("client/**/*.cc", "client/**/*.h")
              for e in from_source(path)]
    servers = [e for path in sources_in("common/protocol/*.cc",
                                        "common/protocol/*.h",
                                        "server/**/*.cc", "server/**/*.h")
               for e in from_source(path, SERVER_KEYWORDS)]
    entries = {}
    for entry in (client + servers + from_lands() + from_emotes() +
                  from_content()):
        known = entries.get(entry.key())
        if known is None:
            entries[entry.key()] = entry
            continue
        if known.plural != entry.plural:
            raise Error(f"{entry.id!r} is a plural in one place and not in "
                        f"another: {known.references[0]}, "
                        f"{entry.references[0]}")
        known.references = sorted(set(known.references + entry.references))
        known.extracted += [
            e for e in entry.extracted if e not in known.extracted]
    return list(entries.values())


def quote(text):
    return '"' + (text.replace("\\", "\\\\").replace('"', '\\"')
                  .replace("\n", "\\n").replace("\t", "\\t")
                  .replace("\r", "\\r")) + '"'


def po_string(keyword, text):
    """A keyword with a string, split after each line break like gettext does."""
    lines = text.splitlines(keepends=True)
    if len(lines) < 2:
        return [f"{keyword} {quote(text)}"]
    return [f'{keyword} ""'] + [quote(line) for line in lines]


def write_entry(entry):
    lines = [f"# {c}" if c else "#" for c in entry.comments]
    lines += [f"#. {c}" for c in entry.extracted]
    if entry.references:
        lines.append("#: " + " ".join(entry.references))
    if entry.flags:
        lines.append("#, " + ", ".join(entry.flags))
    body = []
    if entry.context is not None:
        body += po_string("msgctxt", entry.context)
    body += po_string("msgid", entry.id)
    if entry.plural is None:
        body += po_string("msgstr", entry.strings[0])
    else:
        body += po_string("msgid_plural", entry.plural)
        for i, text in enumerate(entry.strings):
            body += po_string(f"msgstr[{i}]", text)
    if entry.obsolete:
        body = [f"#~ {line}" for line in body]
    return "\n".join(lines + body) + "\n"


def write_po(header, entries):
    return "\n".join([header] + [write_entry(e) for e in entries])


def read_po(path):
    """Returns the header's text, the header entry, and all other entries in file order,
    obsolete ones included."""
    entries = []
    # last is the string that a quoted line continues.
    entry = Entry(None)
    entry.strings = []
    last = None
    for number, line in enumerate(path.read_text(encoding="utf-8")
                                  .splitlines(), 1):
        where = f"{path.name}:{number}"
        line = line.strip()
        obsolete = line.startswith("#~")
        if obsolete:
            line = line[2:].strip()
        if not line:
            continue
        # A comment or a new key after the strings starts the next entry.
        if entry.strings and line.startswith(("#", "msgctxt ", "msgid ")):
            entries.append(entry)
            entry = Entry(None)
            entry.strings = []
            last = None
        started = entry.id is not None or entry.context is not None
        if line.startswith("#"):
            if started:
                raise Error(f"{where}: a comment in the middle of an entry")
            kind, rest = line[:2], line[2:].strip()
            if kind == "#.":
                entry.extracted.append(rest)
            elif kind == "#:":
                entry.references += rest.split()
            elif kind == "#,":
                entry.flags += [f.strip() for f in rest.split(",")]
            elif kind != "#|":
                entry.comments.append(line[1:].strip())
            continue
        if line.startswith('"'):
            if last is None:
                raise Error(f"{where}: a string that follows no keyword")
            if isinstance(last, int):
                entry.strings[last] += unquote(line, where)
            else:
                setattr(entry, last,
                        getattr(entry, last) + unquote(line, where))
            continue
        keyword, _, rest = line.partition(" ")
        value = unquote(rest.strip(), where)
        after_id = entry.id is not None and entry.plural is None
        if keyword == "msgctxt" and not started:
            entry.context, last = value, "context"
        elif keyword == "msgid" and entry.id is None:
            entry.id, last = value, "id"
        elif keyword == "msgid_plural" and after_id:
            entry.plural, last = value, "plural"
        elif keyword == "msgstr" and after_id and not entry.strings:
            entry.strings, last = [value], 0
        elif (entry.plural is not None
              and keyword == f"msgstr[{len(entry.strings)}]"):
            entry.strings.append(value)
            last = len(entry.strings) - 1
        else:
            raise Error(f"{where}: {keyword} where it can't be")
        entry.obsolete = obsolete
    if entry.id is not None and not entry.strings:
        raise Error(f"{path.name}: the last entry has no msgstr")
    if entry.strings:
        entries.append(entry)
    if not entries or entries[0].key() != (None, ""):
        raise Error(f"{path.name}: the header, msgid \"\", isn't first")
    header = entries.pop(0)
    return write_entry(header), header, entries


def unquote(text, where):
    if len(text) < 2 or text[0] != '"' or text[-1] != '"':
        raise Error(f"{where}: expected a string in quotes")
    body = text[1:-1]
    if re.search(r'(?<!\\)(?:\\\\)*"', body):
        raise Error(f"{where}: a quote that isn't escaped")
    return unescape(body, where)


def header_field(header, name):
    for line in header.strings[0].splitlines():
        if line.startswith(name + ":"):
            return line[len(name) + 1:].strip()
    return None


def forms_of(header):
    match = re.search(r"nplurals\s*=\s*(\d+)",
                      header_field(header, "Plural-Forms") or "")
    if not match:
        raise Error("a header without Plural-Forms: nplurals=")
    return int(match.group(1))


def merge(template, header, old):
    """Merges the translations in old into the template's entries."""
    forms = forms_of(header)
    by_key = {e.key(): e for e in old}
    used = set()
    merged = []
    for t in template:
        entry = Entry(t.id, t.context, t.plural)
        entry.extracted = list(t.extracted)
        entry.references = list(t.references)
        entry.strings = [""] * (forms if t.plural is not None else 1)
        had = by_key.get(t.key())
        if had is not None and (had.plural is None) == (t.plural is None):
            used.add(had.key())
            entry.comments = had.comments
            entry.flags = [f for f in had.flags if f == "fuzzy"]
            entry.strings = (had.strings + entry.strings)[:len(entry.strings)]
        elif (near := nearest(t, old)) is not None:
            used.add(near.key())
            entry.comments = near.comments
            entry.flags = ["fuzzy"]
            entry.strings = list(near.strings)
        merged.append(entry)
    # Keep removed translations as obsolete entries, in case the string returns.
    gone = []
    for e in old:
        if e.key() not in used and any(e.strings):
            e = copy.copy(e)
            e.obsolete = True
            e.extracted, e.references = [], []
            gone.append(e)
    return merged + gone


def nearest(t, old):
    """Most similar translated entry with the same context, or None below ALIKE."""
    best, alike = None, ALIKE
    for e in old:
        if e.context != t.context or (e.plural is None) != (t.plural is None):
            continue
        if not any(e.strings):
            continue
        ratio = difflib.SequenceMatcher(None, e.id, t.id).ratio()
        if ratio >= alike:
            best, alike = e, ratio
    return best


def languages():
    return sorted(PO.glob("*.po"))


# Plural rules, evaluated like in client/i18n/translations.cc.

PLURAL_TOKEN = re.compile(r"\s*(\|\||&&|==|!=|<=|>=|[<>%?:()n]|\d+)")


class Plural:
    """Recursive descent parser for a Plural-Forms expression of n. Supports ?:, ||,
    &&, comparisons, %, numbers and parentheses."""

    def __init__(self, expression):
        self.tokens = []
        at = 0
        while at < len(expression.rstrip()):
            match = PLURAL_TOKEN.match(expression, at)
            if not match:
                raise Error(f"a plural rule that can't be read: {expression}")
            self.tokens.append(match.group(1))
            at = match.end()
        self.expression = expression

    def form(self, n):
        self.n, self.at = n, 0
        value = self.ternary()
        if self.at != len(self.tokens):
            raise Error(f"a plural rule that can't be read: {self.expression}")
        return value

    def take(self, *tokens):
        if self.at < len(self.tokens) and self.tokens[self.at] in tokens:
            self.at += 1
            return self.tokens[self.at - 1]
        return None

    def expect(self, token):
        if not self.take(token):
            raise Error(f"a plural rule that can't be read: {self.expression}")

    def ternary(self):
        condition = self.either()
        if not self.take("?"):
            return condition
        then = self.ternary()
        self.expect(":")
        otherwise = self.ternary()
        return then if condition else otherwise

    def either(self):
        value = self.both()
        while self.take("||"):
            right = self.both()
            value = int(bool(value) or bool(right))
        return value

    def both(self):
        value = self.equality()
        while self.take("&&"):
            right = self.equality()
            value = int(bool(value) and bool(right))
        return value

    def equality(self):
        value = self.comparison()
        while (op := self.take("==", "!=")):
            right = self.comparison()
            value = int(value == right if op == "==" else value != right)
        return value

    def comparison(self):
        value = self.remainder()
        while (op := self.take("<=", ">=", "<", ">")):
            right = self.remainder()
            value = int({"<=": value <= right, ">=": value >= right,
                         "<": value < right, ">": value > right}[op])
        return value

    def remainder(self):
        value = self.primary()
        while self.take("%"):
            by = self.primary()
            if by == 0:
                raise Error(
                    f"a plural rule that divides by 0: {self.expression}")
            value %= by
        return value

    def primary(self):
        if self.take("("):
            value = self.ternary()
            self.expect(")")
            return value
        if self.take("n"):
            return self.n
        if self.at < len(self.tokens) and self.tokens[self.at].isdigit():
            self.at += 1
            return int(self.tokens[self.at - 1])
        raise Error(f"a plural rule that can't be read: {self.expression}")


def plural_forms(header):
    """Number of plural forms. Fails if the rule yields an index out of range."""
    forms = header_field(header, "Plural-Forms") or ""
    match = re.fullmatch(r"nplurals\s*=\s*(\d+)\s*;\s*plural\s*=\s*(.+?)\s*;?",
                         forms)
    if not match:
        raise Error(f"Plural-Forms without nplurals= and plural=: {forms!r}")
    count, rule = int(match.group(1)), Plural(match.group(2))
    for n in range(1000):
        if not 0 <= rule.form(n) < count:
            raise Error(f"the plural rule picks form {rule.form(n)} for {n}, "
                        f"of {count}")
    return count


def placeholders(text):
    """Placeholders of absl::Substitute, $0 to $9. $$ is a literal dollar."""
    return {m for m in re.findall(r"\$(\$|\d)", text) if m != "$"}


def listed(found):
    return " ".join(f"${p}" for p in sorted(found)) or "none"


def problems_in(path, template):
    """List of problems in a PO file."""
    name = path.relative_to(ROOT)
    header_text, header, entries = read_po(path)
    problems = []
    if header_field(header, "Language") != path.stem:
        problems.append(f"{name}: the header says it's Language: "
                        f"{header_field(header, 'Language')}")
    forms = plural_forms(header)
    if write_po(header_text, merge(template, header, entries)) != \
            path.read_text(encoding="utf-8"):
        problems.append(f"{name} isn't merged with the template: run "
                        "scripts/po.py update")
    for e in entries:
        if e.obsolete or not any(e.strings):
            continue
        where = f"{name}: {e.id!r}"
        if e.context:
            where += f" in {e.context!r}"
        english = placeholders(e.id) | placeholders(e.plural or "")
        if e.plural is not None and len(e.strings) != forms:
            problems.append(f"{where} has {len(e.strings)} forms, of {forms}")
        used = set()
        for text in e.strings:
            used |= placeholders(text)
            if e.plural is None and text and placeholders(text) != english:
                problems.append(f"{where} has {listed(placeholders(text))}, "
                                f"for {listed(english)}")
            if "##" in text:
                problems.append(
                    f"{where} has ##, where ImGui would cut it off")
            for wrong, right in MISTAKES.get(path.stem, {}).items():
                if wrong in text:
                    problems.append(f"{where} has {wrong}, for {right}")
        # A form may omit the count, but together the forms need all placeholders of the English.
        if e.plural is not None and all(e.strings) and used != english:
            problems.append(
                f"{where} has {listed(used)}, for {listed(english)}")
    live = [e for e in entries if not e.obsolete]
    done = sum(e.translated() for e in live)
    fuzzy = sum("fuzzy" in e.flags for e in live)
    print(f"{name}: {done} of {len(live)} translated, {fuzzy} fuzzy")
    return problems


def command_extract(_):
    entries = extract()
    TEMPLATE.write_text(write_po(HEADER, entries), encoding="utf-8")
    print(f"{TEMPLATE.relative_to(ROOT)}: {len(entries)} strings")


def command_update(_):
    _, _, template = read_po(TEMPLATE)
    for path in languages():
        header_text, header, old = read_po(path)
        merged = merge(template, header, old)
        path.write_text(write_po(header_text, merged), encoding="utf-8")
        live = [e for e in merged if not e.obsolete]
        done = sum(e.translated() for e in live)
        print(f"{path.relative_to(ROOT)}: {done} of {len(live)} translated")


def command_check(_):
    problems = []
    if TEMPLATE.read_text(encoding="utf-8") != write_po(HEADER, extract()):
        problems.append(f"{TEMPLATE.relative_to(ROOT)} is out of date: run "
                        "scripts/po.py extract")
    _, _, template = read_po(TEMPLATE)
    for path in languages():
        try:
            problems += problems_in(path, template)
        except Error as error:
            problems.append(f"{path.relative_to(ROOT)}: {error}")
    for problem in problems:
        print(problem, file=sys.stderr)
    if problems:
        sys.exit(1)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    commands = parser.add_subparsers(required=True)
    commands.add_parser(
        "extract", help="write the template from the sources",
    ).set_defaults(run=command_extract)
    commands.add_parser(
        "update", help="merge the template into each language",
    ).set_defaults(run=command_update)
    commands.add_parser(
        "check", help="say what's out of date or wrong",
    ).set_defaults(run=command_check)
    args = parser.parse_args()
    try:
        args.run(args)
    except Error as error:
        sys.exit(f"po.py: {error}")


if __name__ == "__main__":
    main()
