---
template: home.html
title: nanoMMO, an MMORPG built from scratch in C++
description: Learn how an MMORPG brings together the techniques and algorithms that drive a persistent world at scale, from one being built from scratch in C++.
hide:
  - navigation
  - toc
tagline: A nano-MMO built from scratch in C++, with a focus on the under-the-hood engineering and techniques.
actions:
  - label: LIVE Web Client
    url: https://nanommo-live.nenuadrian.com/play/
  - label: LIVE Website
    url: https://nanommo-live.nenuadrian.com/
  - label: Get started
    page: getting-started.md
  - label: Watch the series
    url: https://www.youtube.com/playlist?list=PLJcOiy0pkaG4
paths:
  - title: I want to play
    summary: Download a client or build the game, then create a character and explore.
    links:
      - label: Play in your browser
        url: https://nanommo-live.nenuadrian.com/play/
      - label: Get started
        page: getting-started.md
      - label: Learn how to play
        page: gameplay.md
      - label: See what's in the game
        url: https://nanommo.github.io/catalogue/
  - title: I want to understand the game
    summary: See the world, and read how the systems behind it work.
    links:
      - label: See the island
        page: island.md
      - label: Read how the networking works
        page: networking.md
      - label: Read the design decisions
        page: decisions/README.md
      - label: Try the trained models
        page: ai/models.md
  - title: I want to contribute
    summary: Build the project, read the code and run the checks that CI runs.
    links:
      - label: Build locally
        page: getting-started.md
      - label: Set it up with a coding agent
        page: getting-started.md
        anchor: with-a-coding-agent
      - label: Code style and checks
        page: checks.md
      - label: Design guide
        page: design.md
      - label: Ask on Discord
        url: https://discord.gg/VN4FYCXth5
      - label: Ask on Reddit
        url: https://www.reddit.com/r/nanoMMO/
  - title: I want to run a server
    summary: Start a world locally, then learn how to deploy and monitor it.
    links:
      - label: Start the servers locally
        page: getting-started.md
      - label: Deploy a server
        page: deployment.md
      - label: Monitor the game
        page: monitoring.md
diagram: game
# The website puts the newest three in their place (compose.py in nanoMMO/nanommo.github.io).
episodes:
  - id: ep118-spiders-in-the-game
    title: Spiders that walk by reinforcement learning in our C++ MMORPG
  - id: ep117-spider-learns-to-walk
    title: Teaching a spider to walk with reinforcement learning in C++
  - id: ep100-factions-at-war
    title: Faction PvP battles with a kill scoreboard in an MMO
---

Learn how a Massive Multiplayer Online Role-Playing Game brings together the most fundamental and
advanced [techniques and algorithms](algorithms.md) to drive a persistent world as a distributed-system
simulation at scale. nanoMMO is an [open-source MMORPG](https://github.com/nanoMMO/nanoMMO) (attempt)
with a [devlog on YouTube](https://www.youtube.com/playlist?list=PLJcOiy0pkaG4).
