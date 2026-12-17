# Reinforcement learning

A spider of eight legs learns to walk by reinforcement learning, in `common/reinforcement-learning`
and `tools/reinforcement-learning`. The game's spiders walked this way in 0.118.0 to 0.118.2, and
since 0.118.3 they walk on a controller written by hand ([Spiders](../spiders.md)), while the learning
stays in the repository as tooling. MuJoCo, a physics engine, simulates the body, and a small neural
network, its policy, sets the angle that each of its 24 joints pulls towards, 50 times a second, from
what the body feels and the command it's following. The policy was trained with Hades Neural Engine
(HNE), a C++ library for reinforcement learning, with PPO, on ten spiders at a time.

The tools build as `nanommo_rl_view`, `nanommo_rl_walk` and, with the `rl` preset, `nanommo_rl_train`,
from the `nanommo_rl` library, which `nanommo_rl_tests` tests.

```sh
cmake --preset release && cmake --build --preset release
./build/bin/nanommo_rl_view tools/reinforcement-learning/policy.json    # W A S D to walk, Q E to turn, R to reset
./build/bin/nanommo_rl_walk tools/reinforcement-learning/policy.json    # how each leg takes part, and each command
```

Training needs LibTorch, which HNE finds through a Python that has PyTorch, so build it with that
Python first on the path, in a build folder of its own.

```sh
python3 -m venv .venv && .venv/bin/pip install torch
PATH=$PWD/.venv/bin:$PATH cmake --preset rl && cmake --build --preset rl
./build-rl/bin/nanommo_rl_train runs/mine 50000000   # 21 minutes on an M4 Pro
./build-rl/bin/nanommo_rl_walk runs/mine/policy.json
```

The trainer writes the policy each two million steps (`runs/mine/02M.json` and on) and at the end
(`policy.json`), with its progress in `training.csv`. On a Mac with Homebrew's PyTorch installed as
well, CMake can find Homebrew's LibTorch first, and the trainer then needs
`DYLD_LIBRARY_PATH=$PWD/.venv/lib/python3.12/site-packages/torch/lib` to load the one it was built
against.

## The body

The model is MuJoCo's XML, which `common/reinforcement-learning/model.cc` builds from a table of where
each leg meets the body. The body is two ellipsoids, 1.4 kg together, and each leg is a hip that swings
it forward and back, a femur 16 cm long that lifts it, and a tibia 24 cm long that bends at the knee,
with a position actuator on each joint, a spring of 15 newton metres a radian with a damper, up to 3
newton metres. A touch sensor on each foot tells when it presses on the ground. The ground is a height
field, flat until something writes heights into it. MuJoCo steps the world 5 ms at a time, and
`SpiderBody` takes four of those steps a control step, with an action from -1 to 1 for each joint, half
a radian a unit from the middle of its range.

MuJoCo comes in through FetchContent, built as a static library by `tools/patches/mujoco-static.patch`,
and without its threads, which in a browser need headers GitHub Pages can't send. It fetches its own
libraries with git.

## What the policy sees

Each control step, the policy gets 87 numbers (`common/reinforcement-learning/observation.cc`), each
scaled to be about one at most. They are which way is down, how fast the body moves and turns in its
own frame, each joint's angle and speed, the action it took last, the command (metres a second forward
and to its left, and radians a second of turn), how high the body is above the ground under it, and the
gait's clock, as the sine and cosine of its phase. Training and the game build them with the same
function, so a policy sees the same numbers in both. `SpiderWalker` runs a policy on a flat ground,
with HNE's `PolicyNet`, which needs no LibTorch.

## The gait

The walk the reward asks for is an alternating tetrapod, as most spiders walk
(`common/reinforcement-learning/gait.cc`). L1, R2, L3 and R4 swing while the other four hold the body
up, then they trade, twice a second, with a moment between the halves when all eight are down. A
swinging foot rises 3.5 cm at the middle of its swing. Asked to stand still, all eight stay down.

## Training

`SpiderEnvironment` (`tools/reinforcement-learning/environment.cc`) gives a spider a command, a new one
after four seconds, within 0.6 m/s forward, 0.2 back, 0.3 to the side and a radian a second of turn, a
tenth of the time standing still, on ground that's bumpy half the time, with bumps of up to 4 cm. An
episode lasts 20 seconds, or until the spider falls. The trainer runs ten of them on ten threads, with
an actor and a critic of two layers each, 256 and 128 wide, observations and rewards scaled by their
running averages, and the critic's guess standing in for what's left of an episode the clock ended.

The reward is where the work was. Each of these was a run of its own, kept at the step it was made in
(`ep117/step-2` to `ep117/step-5`), with its policy and its progress in `tools/spider/`, the folder's
name at those tags.

| Reward | What the spider learned |
|---|---|
| Follow the command, less bobbing, tilting, twitching, straining and sinking | Follows each command closely, on its four corner legs at 7.5 steps a second, the other four held up |
| And the gait, each foot down or up as planned and all of them near their planned heights | The gait, at two steps a second, while walking nowhere, at 0.02 m/s |
| Following the command first, worth three, and the gait one | Walks at the speed asked for, on L1, L4, R3 and R4, and turns at a third of the rate |
| Each foot scored alone, and the gait worth five once it walks | Walks on all eight, at the speed asked for, and falls in none of the tests |

The last is the policy in `tools/reinforcement-learning/policy.json`. Walking ahead at 0.4 m/s, each
foot is down for between 7% and 60% of the time, and comes down from 1.7 to 4 times a second, L2 and R2
the least. It walks at 0.43 m/s when asked for 0.4 and 0.60 for 0.6, on flat ground and on bumps, and
turns at 0.68 radians a second when asked for 0.8. Sideways and backwards it reaches about two thirds
of what it's asked for.

Why it took four runs is in [decision 64](../decisions/0064-the-spider-walks-with-a-policy-trained-by-ppo-in-mujoco-with-hne-and-run-without-libtorch.md).

## Monsters that learn

Another of the questions the [README](https://github.com/nenuadrian/nanoMMO#readme) asks is whether
reinforcement learning can train monsters to act in the world, with a process for it that others can
learn from and repeat, and this part is a plan that isn't built yet. A monster's environment would wrap
`World::Step` (`server/world/world.h`), which the offline client already runs without a server, with
the policy choosing where a monster moves and which skill it uses, from what it sees within its sight,
and trained against bots or against other policies. The policy would run in the world server through
`PolicyNet`, which needs no LibTorch, inside the time a tick of 50 ms leaves.