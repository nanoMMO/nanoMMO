---
template: home.html
title: nanoMMO documentation
hide:
  - navigation
  - toc
actions:
  - label: Play or build
    page: getting-started.md
  - label: How it plays
    page: gameplay.md
  - label: Why it's built this way
    page: decisions/README.md
  - label: Watch the series
    url: https://www.youtube.com/playlist?list=PLJcOiy0pkaG4
paths:
  - title: I want to play
    summary: Download a client or build the game, then create a character and explore.
    links:
      - label: Get started
        page: getting-started.md
      - label: Learn how to play
        page: gameplay.md
  - title: I want to understand the game
    summary: See the world, and read how the systems behind it work.
    links:
      - label: See the island
        page: island.md
      - label: Read how the networking works
        page: networking.md
      - label: Read the design decisions
        page: decisions/README.md
  - title: I want to contribute
    summary: Build the project, read its code and run the checks that CI runs.
    links:
      - label: Build locally
        page: getting-started.md
      - label: Code style and checks
        page: checks.md
      - label: Visit the repository
        url: https://github.com/nenuadrian/nanoMMO
  - title: I want to run a server
    summary: Start a world locally, then learn how to deploy and monitor it.
    links:
      - label: Start the servers locally
        page: getting-started.md
      - label: Deploy a server
        page: deployment.md
      - label: Monitor the game
        page: monitoring.md
screen:
  src: screens/game.gif
  alt: A party runs through the Meadows, the town comes into view at sunset, Morgan faces the Brood Mother and Whirlwind scatters a circle of skeletons
---

Learn how a Massive Multiplayer Online Role-Playing Game brings together the most fundamental and
advanced techniques and algorithms to drive a persistent world as a distributed-system simulation at
scale. nanoMMO is an open-source MMORPG (attempt) that I'm building from scratch in C++ (and other
languages), alongside a devlog on YouTube, with the mission of a project as professional as possible,
which works and is representative of what you might find yourself facing as a senior software
engineer in the industry, even in the age of AI.
