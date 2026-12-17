"""Checks what nanommo.py's printers say against what a test made, in gdb.

ctest runs it in a debug build, where gdb is installed, as

  gdb -batch -nx -x scripts/gdb/check.py --args <tests> --gtest_filter=<test>

and it stops in the test, prints what it made, and quits with 1 if the
printers say otherwise, for the server's tests and the client's.
"""

import os
import re

import gdb

gdb.execute(f"source {os.path.dirname(os.path.abspath(__file__))}/nanommo.py")

wrong = []


def shown(expression):
    value = gdb.parse_and_eval(expression)
    if value.type.code == gdb.TYPE_CODE_REF:
        value = value.referenced_value()
    return str(value)


def expect(expression, wanted, said=None):
    said = shown(expression) if said is None else said
    if not re.fullmatch(wanted, said, re.DOTALL):
        wrong.append(f"{expression} is {said!r}, not {wanted!r}")


def server():
    # World.KillsMonstersForTheirExperienceAndTheyComeBack: a player with a
    # sword of 15 damage kills a monster of 10 at (1, 0), which has hurt them
    # by then. The kill's experience takes them up a level, to 120 health.
    gdb.execute("break nanommo::World::Hurt")
    gdb.execute("run")
    expect("monster", r"kind 1, 10 of 10 health, kAttack at "
           r"\(1\.000, 0\.000\), prey 1")
    expect("$monster(*this, monster_id)", re.escape(shown("monster")))
    expect("player", r"nameless, 95 health, kSkill at \(0\.000, 0\.000\), "
           r"target 1")
    expect("$player(*this, id)", re.escape(shown("player")))
    expect("*this", r"1 player, 1 monster, 0 NPCs, step 18 at 0\.95 s")
    expect("*player.stats.weapon", r"<nanommo\.items\.Weapon, pb to see it>")
    expect("pb *player.stats.weapon",
           r"reach: 1\.6\nswing_ms: 2000\nhit_ms: 900\ndamage: 15\n",
           gdb.execute("pb *player.stats.weapon", to_string=True))
    expect("print/r monster", r".* health = 10, max_health = 10, .*",
           gdb.execute("print/r monster", to_string=True))
    monster = int(gdb.parse_and_eval("monster_id"))
    gdb.execute("finish")
    expect(f"$monster(*this, {monster})", r"kind 1, 0 of 10 health, .*")
    expect("player", r"nameless, 120 health, .*")


def client():
    # Interpolation.DrawsOthersBetweenTheWorldsAMomentAgo: three worlds, sent
    # 50 ms apart from 5 s on the server's clock, each with two players.
    gdb.execute("break nanommo::Interpolation::Shown")
    gdb.execute("run")
    expect("*this", r"3 snapshots, from 5\.00 to 5\.10 s")
    expect("snapshots_.back()", r"at 5\.10 s, 2 players, 0 monsters")
    expect("snapshots_.size()", r"3")


CHECKS = {"nanommo_server_tests": server, "nanommo_client_tests": client}

CHECKS[os.path.basename(gdb.current_progspace().filename)]()
gdb.execute("kill")
if wrong:
    gdb.write("\n".join(wrong) + "\n", gdb.STDERR)
    gdb.execute("quit 1")
gdb.write("The printers say what the test made.\n")
