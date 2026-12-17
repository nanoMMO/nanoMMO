# 64. The spider walks with a policy trained by PPO in MuJoCo, with HNE, and run without LibTorch

## Status

Accepted

## Context

Episode 117 gives the game a spider of eight legs, which should walk as a spider does, on whatever
ground is under it, wherever the server sends it. The game's figures move by clips on a rig of a
person's bones (`client/figures/characters.cc`), which has two legs, and a walk made by hand
for eight legs slides its feet as soon as the speed or the ground differs from the one it was made
for.

Before writing the episode, a proof outside the game trained a spider in MuJoCo with
Stable-Baselines3 in Python, then with Hades Neural Engine in C++, about 2.6 times as fast on the
same machine, and walked the trained policy with MuJoCo built for each of the client's platforms. A
minute of walking costs about 90 µs a control step on a Mac, 120 µs in Safari as WebAssembly, which is
the iPhone's engine, and 290 µs on Android's emulator, which is half a per cent of a core to one and a
half per spider. It fell in none of them.

## Decision

The spider's body is simulated by MuJoCo 4.1.0 (`common/spider/body.cc`), and a policy chooses the
angle each of its 24 joints pulls towards, 50 times a second, from 87 numbers about its body, the
command and the gait's clock (`common/spider/observation.cc`). The policy is trained by PPO with
Hades Neural Engine (`tools/spider/train.cc`), on ten spiders at a time, and kept as HNE's JSON in
`tools/spider/policy.json`. The game runs it with HNE's `PolicyNet`, in plain C++.

The reward follows the command, with the gait we want, an alternating tetrapod, scored foot by foot,
and worth more once the spider walks (`tools/spider/environment.cc`). Each change to the reward is a
step of its own, with the policy it trained.

MuJoCo is a static library on each platform (`tools/patches/mujoco-static.patch`) and without its
threads. HNE's training, which needs LibTorch, builds when `NANOMMO_SPIDER_TRAINING` is on.

## Alternatives considered

- **Clips on a rig of eight legs.** Made by hand or in a tool, as the people's are. They play the
  same whatever the ground, so the feet slide or sink on a slope and at speeds between the clips',
  and a new rig and clips for each creature is work an artist would do better than we would.
- **Legs placed by inverse kinematics.** Each foot steps to a point on the ground ahead, on a pattern,
  which is how games usually walk a spider, and costs less than a physics step. It's a good fallback,
  and it may yet be what spiders far from the player use. It places feet without weighing balance,
  so a body it carries walks on where a real one would stumble and catch itself.
- **Training in Python with Stable-Baselines3.** It trained the proof's first spider to the same
  result, in 45 minutes where HNE took 16, and it would leave the trainer in another language from
  the game's, with the environment written twice.
- **LibTorch in the client.** It runs all kinds of networks, with a library of about 400 MB on a
  Mac and none built for the browser. A policy of two small layers needs a matrix product and an
  activation, which `PolicyNet` does in a hundred lines.
- **A reward for the command alone.** The first run, which walks on four legs and holds four up.
  Each later run is in `docs/ai/reinforcement-learning.md`, with what it taught.

## Consequences

- The client links MuJoCo and HNE's core, about 3.7 MB of WebAssembly in the browser's build before
  compression.
- The reward is the design. Each of its first three versions trained a spider that did what it was
  rewarded for and not what we meant, on four legs, stepping in place, or on four legs again, which the
  episode keeps as steps of their own.
- A policy belongs to its observation. A change to what the spider sees, or to the model, means
  training again, 21 minutes on an M4 Pro.
- Two runs can find different shortcuts. The proof's first run, with the first reward, walked on
  three legs, and the episode's on four.
