"""nanoMMO's own types in gdb, which .gdbinit loads.

A player, a monster and a world print as a line each, where the structs would
fill the screen, and so do the client's interpolation, its snapshots and the
figures it draws. print/r prints the struct. A protobuf message prints as its
name, and pb prints it as text. $monster and $player find one in a world by its
id. The printers read memory and don't call into the program, so they work on
a core too.
"""

import gdb
import gdb.printing
import gdb.types


def name_of(value):
    """kWalk, for nanommo::Motion::kWalk."""
    return str(value).rsplit("::", 1)[-1]


def text(string):
    """A std::string, read as libstdc++ keeps it."""
    length = int(string["_M_string_length"])
    return string["_M_dataplus"]["_M_p"].string(length=length)


def size(tree):
    """How many a std::map or a std::set holds."""
    return int(tree["_M_t"]["_M_impl"]["_M_node_count"])


def length(vector):
    """How many a std::vector holds, read as libstdc++ keeps it."""
    impl = vector["_M_impl"]
    return int(impl["_M_finish"] - impl["_M_start"])


def units(id_map):
    """The ids and units of an IdMap, in id order, where they are in memory."""
    start = id_map["units_"]["_M_impl"]["_M_start"]
    for index in range(length(id_map["units_"])):
        pair = (start + index).dereference()
        yield int(pair["first"]), pair["second"]


def count(number, what, many=None):
    return f"{number} {what if number == 1 else many or what + 's'}"


def metres(coordinate):
    """A Coordinate, which keeps whole millimetres, in metres."""
    return int(coordinate["millimetres_"]) / 1000


def place(value):
    return f"({metres(value['x']):.3f}, {metres(value['z']):.3f})"


class PlayerPrinter:
    """arthur, 120 health, kIdle at (0.500, 0.500), target 7"""

    def __init__(self, player):
        self.player = player

    def to_string(self):
        player = self.player
        line = (f"{text(player['name']) or 'nameless'}, "
                f"{int(player['health'])} health, "
                f"{name_of(player['motion'])} at {place(player)}")
        if int(player["target"]) != 0:
            line += f", target {int(player['target'])}"
        return line


class MonsterPrinter:
    """kind 3, 33 of 40 health, kWalk at (12.400, -3.125), prey 14"""

    def __init__(self, monster):
        self.monster = monster

    def to_string(self):
        monster = self.monster
        line = (f"kind {int(monster['kind'])}, "
                f"{int(monster['health'])} of {int(monster['max_health'])} "
                f"health, {name_of(monster['motion'])} at {place(monster)}")
        if int(monster["prey"]) != 0:
            line += f", prey {int(monster['prey'])}"
        return line


class WorldPrinter:
    """41 players, 380 monsters, 9 NPCs, step 1234 at 61.70 s"""

    def __init__(self, world):
        self.world = world

    def to_string(self):
        world = self.world
        seconds = int(world["clock_"]["__r"]) / 1e9
        return (f"{count(length(world['players_']['ids_']), 'player')}, "
                f"{count(length(world['monsters_']['ids_']), 'monster')}, "
                f"{count(size(world['npcs_']), 'NPC')}, "
                f"step {int(world['steps_'])} at {seconds:.2f} s")


def items(container):
    """What a standard container holds, through libstdc++'s printer for it."""
    shown = gdb.default_visualizer(container)
    if shown is None:
        raise gdb.GdbError("libstdc++'s printers aren't loaded yet.")
    return [item for _, item in shown.children()]


class InterpolationPrinter:
    """14 snapshots, from 1734.10 to 1734.75 s"""

    def __init__(self, interpolation):
        self.interpolation = interpolation

    def to_string(self):
        snapshots = items(self.interpolation["snapshots_"])
        if not snapshots:
            return "no snapshots yet"
        return (f"{count(len(snapshots), 'snapshot')}, "
                f"from {float(snapshots[0]['sent']):.2f} "
                f"to {float(snapshots[-1]['sent']):.2f} s")


class SnapshotPrinter:
    """at 1734.75 s, 12 players, 30 monsters"""

    def __init__(self, snapshot):
        self.snapshot = snapshot

    def to_string(self):
        snapshot = self.snapshot
        return (f"at {float(snapshot['sent']):.2f} s, "
                f"{count(size(snapshot['players']), 'player')}, "
                f"{count(size(snapshot['monsters']), 'monster')}")


class FigurePrinter:
    """you (14), MOTION_WALK at (3.1, 0.4, -7.2), as the client draws one"""

    def __init__(self, figure):
        self.figure = figure

    def to_string(self):
        figure = self.figure
        who = "you" if figure["you"] else text(figure["name"]) or "nameless"
        at = figure["position"]
        return (f"{who} ({int(figure['id'])}), {name_of(figure['to'])} at "
                f"({float(at['x']):.1f}, {float(at['y']):.1f}, "
                f"{float(at['z']):.1f})")


class MessagePrinter:
    """<nanommo.protocol.World, pb to see it>, for any protobuf message."""

    def __init__(self, name):
        self.name = name

    def to_string(self):
        return f"<{self.name.replace('::', '.')}, pb to see it>"


OURS = {
    "nanommo::Player": PlayerPrinter,
    "nanommo::Monster": MonsterPrinter,
    "nanommo::World": WorldPrinter,
    "nanommo::Interpolation": InterpolationPrinter,
    "nanommo::Interpolation::Snapshot": SnapshotPrinter,
    "nanommo::Figure": FigurePrinter,
}

MESSAGES = {"google::protobuf::Message", "google::protobuf::MessageLite"}

# Whether each class is a message, by its name, once it's been looked at.
messages = {}


def is_message(struct):
    """Whether a class derives from protobuf's Message, by its bases."""
    if struct.tag not in messages:
        messages[struct.tag] = struct.tag in MESSAGES or any(
            field.is_base_class and is_message(field.type.strip_typedefs())
            for field in struct.fields())
    return messages[struct.tag]


class Printers(gdb.printing.PrettyPrinter):
    def __init__(self):
        super().__init__("nanommo")

    def __call__(self, value):
        struct = gdb.types.get_basic_type(value.type)
        if struct.code != gdb.TYPE_CODE_STRUCT or struct.tag is None:
            return None
        if struct.tag in OURS:
            return OURS[struct.tag](value)
        if is_message(struct):
            # The message it is, where it's passed as a Message.
            return MessagePrinter(str(value.dynamic_type.unqualified()))
        return None


gdb.printing.register_pretty_printer(None, Printers(), replace=True)


class Pb(gdb.Command):
    """Print a protobuf message as text, with its own DebugString: pb MESSAGE.

It runs DebugString in the program, so the program has to be running, and
stops it for as long as that takes. A core is only memory."""

    def __init__(self):
        super().__init__("pb", gdb.COMMAND_DATA, gdb.COMPLETE_EXPRESSION)

    def invoke(self, argument, from_tty):
        connection = gdb.selected_inferior().connection
        if connection is None or connection.type == "core":
            raise gdb.GdbError(
                "pb runs DebugString in the program, which needs it running. "
                "On a core, print the message's fields.")
        message = gdb.parse_and_eval(argument)
        if message.type.strip_typedefs().code == gdb.TYPE_CODE_PTR:
            message = message.dereference()
        if message.address is None:
            raise gdb.GdbError(f"{argument} isn't in the program's memory.")
        message = message.cast(message.dynamic_type)
        said = text(gdb.parse_and_eval(
            f"(({message.type} *) {int(message.address)})->DebugString()"))
        # protobuf starts it with a line of its own, goo.gle/debugproto, so
        # that nobody parses it as text format. It's for people, and so is pb.
        if said.startswith("goo.gle/"):
            said = said.partition("\n")[2]
        gdb.write(said or "(nothing set)\n")


Pb()


def find(world, field, wanted):
    """The unit at an id in one of the world's IdMaps, where it is in
    memory."""
    for id, unit in units(world[field]):
        if id == wanted:
            return unit
    raise gdb.GdbError(f"There's no {wanted} in {field}.")


class MonsterIn(gdb.Function):
    """$monster(WORLD, ID), the world's monster with that id, as it is in
memory, so that watch -l $monster(*this, 7).health watches its health."""

    def __init__(self):
        super().__init__("monster")

    def invoke(self, world, wanted):
        return find(world, "monsters_", int(wanted))


class PlayerIn(gdb.Function):
    """$player(WORLD, ID), the world's player with that id, as it is in
memory."""

    def __init__(self):
        super().__init__("player")

    def invoke(self, world, wanted):
        return find(world, "players_", int(wanted))


MonsterIn()
PlayerIn()
