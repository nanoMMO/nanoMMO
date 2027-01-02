#!/usr/bin/env python3
"""Checks that the C++ files of a folder leave out the headers of the layers above it.

The lint stage of the Dockerfile runs it. Tests may include everything.
"""

import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent

# A folder, and the folders whose headers files in it may not include.
LAYERS = {
    "common": ["client", "gateway", "server", "tools"],
    "server": ["client", "gateway", "tools"],
    # The client runs these rules without a server.
    "server/world": ["server/login", "server/net", "server/storage", "server/telemetry"],
    "client": ["gateway", "tools"],
    "client/physics": ["client/app", "client/net", "client/ui"],
    "client/scenery": ["client/app", "client/net", "client/ui"],
    "client/figures": ["client/app", "client/net", "client/ui"],
    "client/sound": ["client/app", "client/net", "client/ui"],
    "client/render": ["client/app", "client/ui"],
    "client/ui": ["client/app"],
}

INCLUDE = re.compile(r'^#include "([^"]+)"', re.MULTILINE)


def misplaced(folder, above):
    """The includes of a folder that reach above it, as lines to print."""
    for path in sorted((ROOT / folder).rglob("*")):
        if path.suffix not in {".cc", ".h"} or path.stem.endswith("_test"):
            continue
        text = path.read_text()
        for include in INCLUDE.finditer(text):
            header = include.group(1)
            if any(header.startswith(f"{layer}/") for layer in above):
                line = text.count("\n", 0, include.start()) + 1
                yield f"{path.relative_to(ROOT)}:{line}: {folder}/ can't include {header}"


def main():
    found = [line for folder, above in LAYERS.items() for line in misplaced(folder, above)]
    print("\n".join(found), end="\n" if found else "")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
