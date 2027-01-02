"""gdb pretty printers for nanoMMO, loaded by .gdbinit.

Player, Monster, World, Interpolation, the snapshots in it and Figure print as one line
each, and print/r prints the struct. Protobuf messages print as their type name,
and pb prints them as text. $monster and $player look up a unit by id. The
printers don't call into the process, so they also work on core dumps.
"""

import gdb
import gdb.printing
import gdb.types


def name_of(value):
    """Enumerator without the scope, such as kWalk."""
    return str(value).rsplit("::", 1)[-1]


def text(string):
    """Content of a libstdc++ std::string."""
    length = int(string["_M_string_length"])
    return string["_M_dataplus"]["_M_p"].string(length=length)


def size(tree):
    """Size of a libstdc++ std::map or std::set."""
    return int(tree["_M_t"]["_M_impl"]["_M_node_count"])


def length(vector):
    """Size of a libstdc++ std::vector."""
    impl = vector["_M_impl"]
    return int(impl["_M_finish"] - impl["_M_start"])


def units(id_map):
    """(id, unit) pairs of an IdMap by id, as lvalues."""
    start = id_map["units_"]["_M_impl"]["_M_start"]
    for index in range(length(id_map["units_"])):
        pair = (start + index).dereference()
        yield int(pair["first"]), pair["second"]


def count(number, what, many=None):
    return f"{number} {what if number == 1 else many or what + 's'}"


def metres(coordinate):
    """Coordinate in meters. It stores integer millimeters."""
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
        scene = world["scene_"]
        npcs = world["townsfolk_"]["npcs_"]
        seconds = int(scene["clock_"]["__r"]) / 1e9
        return (f"{count(length(scene['players_']['ids_']), 'player')}, "
                f"{count(length(world['monsters_']['ids_']), 'monster')}, "
                f"{count(size(npcs), 'NPC')}, "
                f"step {int(world['steps_'])} at {seconds:.2f} s")


def items(container):
    """Elements of a standard container, from libstdc++'s printer."""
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

messages = {}


def is_message(struct):
    """True if a class derives from protobuf's Message. Cached by name."""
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
            return MessagePrinter(str(value.dynamic_type.unqualified()))
        return None


gdb.printing.register_pretty_printer(None, Printers(), replace=True)


class Pb(gdb.Command):
    """Print a protobuf message as text. Usage: pb MESSAGE

Calls DebugString() in the process, so it doesn't work on a core dump."""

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
        # Skip the goo.gle/debugproto line that newer protobuf versions print first.
        if said.startswith("goo.gle/"):
            said = said.partition("\n")[2]
        gdb.write(said or "(nothing set)\n")


Pb()


def find(owner, field, wanted):
    """Unit with an id in an IdMap of a World or a Scene, as an lvalue."""
    for id, unit in units(owner[field]):
        if id == wanted:
            return unit
    raise gdb.GdbError(f"There's no {wanted} in {field}.")


class MonsterIn(gdb.Function):
    """$monster(WORLD, ID) is the monster with that id.

It is an lvalue, as in watch -l $monster(*this, 7).health."""

    def __init__(self):
        super().__init__("monster")

    def invoke(self, world, wanted):
        return find(world, "monsters_", int(wanted))


class PlayerIn(gdb.Function):
    """$player(WORLD, ID) is the player with that id, as an lvalue."""

    def __init__(self):
        super().__init__("player")

    def invoke(self, world, wanted):
        return find(world["scene_"], "players_", int(wanted))


MonsterIn()
PlayerIn()
