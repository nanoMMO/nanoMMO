# 65. The API reference is made from the headers into the docs site, by a generator of our own

## Status

Accepted

## Context

From its first patch of API docs, the game had two sites. The guide was MkDocs with Material, at
the docs site's root, while Doxygen's HTML, restyled with doxygen-awesome, sat under `api/` with a
navigation, a search and a look of its own. A search on the docs site didn't find a class, the
guide's pages named functions such as `World::Hurt` in backticks without linking them, and
`EXTRACT_ALL` put each symbol in the reference, with or without a comment, which made it long and
hard to read. Doxygen also needed a stage of the C++ build image to run in.

The question came up in patch 0.118.9, after the stream of 15 December 2026, once the README and the
website had moved their getting-started pages into the docs.

## Decision

The reference is part of the docs site. As the build starts, `docs/theme/hooks.py` runs Doxygen over
the headers of `common`, `server`, `gateway`, `client`, `tools/bot`, `tools/cheat` and
`tools/cinema`, for XML alone, and `docs/theme/api.py` turns it into a page for each area of the
code that `docs/theme/api.yml` names, such as The world, Rendering or Saving. A page lists each
class, function, constant and enum that has a comment, header by header in the order the area gives
them, with its signature as the code writes it and a link to its line on GitHub, and links back to
the guide page that explains the area.

The guide joins the reference in three ways. A guide page that an area names ends with an In the
code table of the area's headers and their main types, a qualified name in backticks such as
`Players::Save` links to its entry when one entry has that name, and a link such as
`[the world](api:server/world/world.h)` names an entry outright.

The build fails, under `mkdocs build --strict`, when an `api:` link names an entry that's gone, when
a header is in none of the areas or in two, or when an area's guide page isn't in the navigation.
The Docker stage `docs-site` installs Doxygen, and the C++ build image no longer does.

## Alternatives considered

- **Doxygen's HTML in the docs' colours.** A stylesheet and a header would make the two look alike,
  for an afternoon's work. They would still be two sites, with two searches and no links between
  the guide and the code, which is what this decision is about.
- **Sphinx with Breathe.** The usual way to put a C++ API into written docs, from the same XML. It
  would mean moving the guide, about 40 pages with its theme and its hooks, from MkDocs to Sphinx,
  to get what a generator of a few hundred lines gives in MkDocs.
- **mkdoxy.** A MkDocs plugin that does this from Doxygen's XML. Its pages follow Doxygen's own
  layout, a page per class and per file, and its templates would be ours to override to match the
  guide's areas and style, with the strict build depending on a plugin's version.
- **Writing the reference by hand.** It would read best, and drift from the code the first time
  someone changed a header without it.

## Consequences

- The reference covers what has a comment. A class without one shows by its documented members
  alone, and one without either is left out, which makes a missing comment visible as a gap.
- Doxygen's source browser is gone. Each entry links to its line on GitHub, at `main`, which is
  what the docs site is published from.
- A new header needs a line in `docs/theme/api.yml`, or the docs' build fails and says which.
- Addresses of the old Doxygen pages, such as `api/classnanommo_1_1_world.html`, no longer exist,
  while `api/` is the reference's index as before.
