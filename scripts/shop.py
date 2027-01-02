#!/usr/bin/env python3
"""Check the website shop's items against the game and the prices against the Merchant."""

import re
import sys

from po import ROOT, Error, field, read_text_format

ITEMS = "data/items.txtpb"
NPCS = "data/npcs.txtpb"
SHOP = "web/config/shop.php"

# One entry per line in the PHP array. An unfamiliar row is an error, so a
# change to the format can't silently skip an item.
ENTRY = re.compile(
    r"(\d+)\s*=>\s*\[\s*'name'\s*=>\s*'((?:[^'\\]|\\.)*)'\s*,\s*"
    r"'price'\s*=>\s*(\d+)\s*,?\s*\]\s*,?(?:\s*//.*)?"
)


def messages(fields, name):
    """A repeated field in text format can also be written as a list."""
    for key, value in fields:
        if key == name and value:
            if isinstance(value[0], list):
                yield from value
            else:
                yield value


def number(value, where):
    # Both text format and PHP read a leading zero as octal.
    try:
        return int(value, 8 if value and re.fullmatch("0[0-7]+", value) else 0)
    except (TypeError, ValueError):
        raise Error(f"{where}: expected an item id or price, got {value!r}")


def check(root):
    names = {number(field(item, "id"), ITEMS): field(item, "name")
             for item in messages(read_text_format(root / ITEMS), "items")}
    kinds = messages(read_text_format(root / NPCS), "kinds")
    merchant = next((npc for npc in kinds if field(npc, "name") == "Merchant"), None)
    if merchant is None:
        raise Error(f"{NPCS}: no Merchant")
    prices = {number(field(ware, "item"), NPCS): number(field(ware, "price"), NPCS)
              for ware in messages(merchant, "sells")}

    seen = set()
    lines = (root / SHOP).read_text(encoding="utf-8").splitlines()
    for line_number, line in enumerate(lines, 1):
        line = line.strip()
        if not line or line.startswith(("//", "#")) or line in ("<?php", "return [", "];"):
            continue
        where = f"{SHOP}:{line_number}"
        match = ENTRY.fullmatch(line)
        if not match:
            raise Error(f"{where}: can't read shop entry {line!r}")
        item, name, price = match.groups()
        item, price = number(item, where), number(price, where)
        # In a single-quoted PHP string only quotes and backslashes are escaped.
        name = re.sub(r"\\(['\\])", r"\1", name)
        if item in seen:
            raise Error(f"{where}: duplicate item {item}")
        seen.add(item)
        if item not in names:
            raise Error(f"{where}: item {item} ({name}) is missing from {ITEMS}")
        if name != names[item]:
            raise Error(f"{where}: item {item} is {name!r}, {names[item]!r} in {ITEMS}")
        if item in prices and price != prices[item]:
            raise Error(f"{where}: item {item} ({name}) costs {price}, "
                        f"the Merchant asks {prices[item]} in {NPCS}")


if __name__ == "__main__":
    try:
        check(ROOT)
    except (Error, OSError) as error:
        sys.exit(f"shop.py: {error}")
