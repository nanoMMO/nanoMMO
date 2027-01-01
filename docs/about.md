---
template: essay.html
title: About
description: What nanoMMO is, why it is being built from scratch in C++ on YouTube, and what I would like it to become.
hide:
  - navigation
  - toc
---

# About

Learn how a Massive Multiplayer Online Role-Playing Game brings together the most fundamental and advanced
techniques and algorithms to drive a persistent world as a distributed-system simulation at scale. nanoMMO is
an open-source MMORPG (attempt) being built from scratch in C++ (and other languages), with a [devlog on
YouTube](https://www.youtube.com/playlist?list=PLJcOiy0pkaG4) that documents many of the decisions and much of
the programming it takes to engineer a project this complex, from the client that draws the world to the
servers that keep it running.

The inspiration comes from games such as the good old Cabal Online, World of Warcraft and Guild Wars.

The mission of the project is to be as professional as possible, a game that works and is representative of
what you might find yourself facing if you went to work as a senior software engineer in the industry, even in
the age of AI. To get there, I use AI throughout the development, including in making the videos. However, I
do it with attention to detail and care, improving things as I go, with little left to chance. I would like
anyone who digs into the project even a little bit, or watches even one video, to feel like they have learnt
something.

We build both the client and the server, and quite a bit of the time goes into the engineering around them,
such as Docker and deployment, CI, benchmarking, Prometheus and Grafana, MySQL and Redis, networking,
security, testing and profiling. These are the parts that decide whether a game server holds up once players
arrive, and they're the parts tutorials tend to skip. What broke along the way, and what was hard to get
right, I've written up in [a post on my
website](https://nenuadrian.com/blog/why-im-building-an-mmo-from-scratch-in-cpp), with the episodes it
happened in.

## What I'd like it to become

I should say first that it might not scale in the end, for one reason or another.

What interests me is dynamic intelligence, and a world that evolves. I'd like to end up with something like
Sword Art Online, in the sense of a world that can adapt without being told to. Later on, perhaps, an AI agent
could generate quests on the fly, made for a specific player, and items too. And there are features I'd like
to see exist even if they're impractical for most games, such as a system for players to create skills
.

The first small step is already there. In [episode 25](https://nanommo.github.io/ep025-storyteller/), a
storyteller NPC writes you a story from a few words, with [mvGPT](https://mvgpt.nenuadrian.com), the small GPT
from my other series, served next to the game.

The other thing I'm striving for is code driving the entire graphics pipeline, which means the characters with
their animations, the buildings, the weapons and the rest of the game's assets are made by maths and C++ in
the repository, in place of models, textures and animations made in an editor and downloaded. The game started
on Mixamo's characters and a sword and a skeleton by Quaternius, and all three have been replaced by code (the
swords still keep the proportions of that first one). Today a sword is its blade, guard and grip as a few
numbers, a person is a rig of joints with limbs between them, and a town is its palisade, campfires and lake,
all turned into meshes as the game loads. I think this is worth doing because a change to how the game looks
becomes a diff you can review and test like the rest of the code, and a look made of numbers is one an AI
agent could write for a world while it runs. The fonts, the icons, the music and the weather's sound effects
are the files that are left, and the [graphics docs](graphics.md#drawn-from-code) list what's made from code
and where.

## Who it's for

It's for anyone curious about how the pieces of an online service fit together, from one end to the other, in
a codebase small enough to read. You don't need to have made a game before, or to write software for a living.
Some C++ helps, and every change is typed out on screen, with the reasons behind it.

## The code

The game's code is [on GitHub](https://github.com/nanoMMO/nanoMMO), under the MIT licence. Every step of every
episode is a tag in the repository, so you can check out the code at any point in a video, build it and run it
yourself. Each episode's page lists its steps, with links to browse the code at each one and to see what
changed since the step before. Why the game is built the way it is, and what we weighed and turned down, is
written up in its [decision records](decisions/README.md).

## Reading around it

1. E. Gamma, R. Helm, R. Johnson and J. Vlissides. [*Design Patterns: Elements of Reusable Object-Oriented Software*](https://en.wikipedia.org/wiki/Design_Patterns). Addison-Wesley, 1994.
2. R. Nystrom. [*Game Programming Patterns*](https://gameprogrammingpatterns.com/). Genever Benning, 2014.
3. T. Winters, T. Manshreck and H. Wright. [*Software Engineering at Google: Lessons Learned from Programming Over Time*](https://abseil.io/resources/swe-book). O'Reilly, 2020.
4. B. Beyer, C. Jones, J. Petoff and N. R. Murphy (eds.). [*Site Reliability Engineering: How Google Runs Production Systems*](https://sre.google/sre-book/table-of-contents/). O'Reilly, 2016.
5. R. Sedgewick and K. Wayne. [*Algorithms*](https://algs4.cs.princeton.edu/home/), 4th edition. Addison-Wesley, 2011.

## What's in the game { #in-the-game }

The characters, skills, items, monsters, NPCs and lands are in [the
catalogue](https://nanommo.github.io/catalogue/), drawn by the client from the same files the servers read,
with the skills in motion.

## Following along

New episodes go up on [YouTube](https://www.youtube.com/@adrian-m-nenu), and this site has an [RSS
feed](https://nanommo.github.io/rss.xml) for them. You can also browse the episodes [by
topic](https://nanommo.github.io/episodes/).
