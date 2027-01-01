# Reinforcement learning

A spider of eight legs, the four-legged Bone Hound and a skeleton on two legs learn to walk by reinforcement
learning, in `machine-learning/`. The spiders in the game walk on a controller written by hand
([Spiders](spiders.md)), and the learning stays in the repository as tooling. [MuJoCo](https://github.com/google-deepmind/mujoco), a physics engine, simulates the body, and a
small neural network, its policy, sets the angle that each of its joints pulls towards, 50 times a second,
from what the body feels and the command it's following. The policies were trained with [Hades Neural Engine](https://github.com/nenuadrian/hades-neural-engine) (HNE),
a C++ library for reinforcement learning ([docs](https://nenuadrian.github.io/hades-neural-engine/)),
by [PPO](#the-algorithm), on ten bodies at a time.

The policies are in the folder of their creature in `machine-learning/`, and on the Hugging Face Hub as
[nanoMMO-creatures](https://huggingface.co/nenuadrian/nanoMMO-creatures), which also runs them in Python
([Trained models](models.md#the-creatures)).

The game builds without this folder. The option `NANOMMO_MACHINE_LEARNING`, which the preset
`machine-learning` turns on, fetches MuJoCo and HNE and adds the tools with their tests.

```sh
cmake --preset machine-learning && cmake --build --preset machine-learning
./build-machine-learning/bin/nanommo_rl_view machine-learning/bone-hound/policy.json    # W A S D to walk, Q E to turn, R to reset
./build-machine-learning/bin/nanommo_rl_walk machine-learning/spider/policy.json        # how each leg takes part, and each command
ctest --preset machine-learning
```

Training needs LibTorch, which HNE finds through a Python that has PyTorch. The preset `training`
builds the trainer too, in a separate build folder, with that Python first on the path.

```sh
python3 -m venv .venv && .venv/bin/pip install torch
PATH=$PWD/.venv/bin:$PATH cmake --preset training && cmake --build --preset training
./build-training/bin/nanommo_rl_train runs/mine 50000000   # 21 minutes on an M4 Pro
./build-training/bin/nanommo_rl_walk runs/mine/policy.json
./build-training/bin/nanommo_rl_train runs/hound 50000000 bone-hound
```

The third argument names the creature of a new run, which is the spider by default. The policy files carry its name
under `creature`, from which the tools know the body, and a file without that name is the spider's.

| File in `runs/mine` | What it has |
|---|---|
| `00M.json` | The untrained policy, with the statistics of the first 10,240 observations |
| `02M.json`, `04M.json` and on | The policy each two million steps |
| `resume.pt` | The networks, the state of Adam, the normalization and the step count, replaced each two million steps |
| `training.csv` | The steps, the reward and length of an episode, and the seconds, a line per update |
| `policy.json` | The policy at the end |

A run that was stopped goes on when the same command starts again, from the last multiple of two million
steps, which costs at most a minute of training. The lines of `training.csv` after that point are dropped,
since those steps train again. A finished run goes on with a higher number of steps, while a run from the start takes
a new folder.

On a Mac with Homebrew's PyTorch installed as well, CMake can find Homebrew's LibTorch first, and the
trainer then needs `DYLD_LIBRARY_PATH=$PWD/.venv/lib/python3.12/site-packages/torch/lib` to load the one it
was built against.

## The wall of checkpoints

`nanommo_rl_wall` shows a run while it trains, or once it has ended. It reads the folder of the run once a
second, and walks up to eight checkpoints side by side under the same commands.

```sh
./build-machine-learning/bin/nanommo_rl_wall runs/mine
./build-machine-learning/bin/nanommo_rl_wall runs/mine 6                          # six checkpoints
./build-machine-learning/bin/nanommo_rl_wall runs/mine 8 --picture wall.png 11    # a picture after 11 seconds of walking
```

![Eight checkpoints of a spider, untrained and from 2 to 30 million steps, above the curves of its reward, speed and legs](../screens/training-wall.webp)

The title names the creature, with the steps of the run and the hours that they last at 50 steps a second. The
untrained policy and the newest checkpoint are there at all times, and the others are spaced by ratio, since a
policy changes most early in a run. A green foot is on the ground, a red one is in the air, and the line on
the floor is the way that the creature came. W A S D, Q and E steer all of them.

| Curve | What it shows |
|---|---|
| Reward per episode | The mean from `training.csv`, averaged into 250 points |
| Speed when asked for 0.4 m/s, or 0.8 for the hound and the skeleton | Measured once per checkpoint, over four seconds on flat ground |
| Legs that step | The legs that land at least once a second in the same four seconds |

Eight spiders take about a quarter of a core on an M4 Pro, drawing included.

## The bodies

A `Creature` (`machine-learning/creature.h`) describes a body with the numbers that its gait, its commands
and its reward depend on. Its model is MuJoCo's XML, in `spider.cc`, `bone_hound.cc` and
`skeleton.cc`, to which `ModelXml` adds the parts that all share.

| | Spider | Bone Hound | Skeleton |
|---|---|---|---|
| Legs and joints | 8 and 24 | 4 and 12 | 2 and 10 |
| Joints of a leg | Yaw and lift at the hip, knee | Out and forward at the hip, knee | Turn, out and forward at the hip, knee, ankle |
| Weight | 1.9 kg | 11 kg | 21 kg |
| Height of the body's origin | 12 cm | 46 cm | 84 cm |
| Spring of a joint, and its limit | 15 N m a radian, 3 N m | 80 N m a radian, 40 N m | 180 N m a radian, 120 N m |
| Gait | Alternating tetrapod, 2 Hz | Trot, 2 Hz | Walk, 1.25 Hz |
| Lift of a foot | 3.5 cm | 7 cm | 9 cm |
| Commands forward, back, to the side | 0.6, 0.2 and 0.3 m/s | 1.2, 0.4 and 0.4 m/s | 1.2, 0.4 and 0.3 m/s |

The spider's body is two ellipsoids, with a femur of 16 cm and a tibia of 24 cm per leg. The hound has the
proportions of its rig in the game (`hound-rig` in `data/monsters.txtpb`), where the part of a leg below the
knee is stiff with the bend of its ankle, and its ribs, jaw, ears and tail have neither weight nor contacts.

A foot of the skeleton stands on four spheres, two at the heel and two at the toes, which keeps it upright on stiff
ankles before it has learned a step. Its arms are part of the body and stretch out ahead.

A position actuator turns each joint, and a touch sensor on each foot tells when it presses on the ground.
The ground is a height field, flat until something writes heights into it. MuJoCo steps the world 5 ms at a
time, and `CreatureBody` takes four of those steps a control step, with an action from -1 to 1 for each
joint, half a radian a unit from the middle of its range.

MuJoCo comes in through FetchContent, built as a static library by `tools/patches/mujoco-static.patch`.
It fetches its own libraries with git.

## The problem

A control step $t$ is 20 ms. In each, the policy $\pi_\theta$ gets an observation $o_t$ of the body and draws an action
$a_t$, a number per joint, and the environment returns a reward $r_t$ for the step. Training looks for the weights
$\theta$ with the highest expected sum of rewards over an episode of $T$ steps, in which a later reward counts for less by
the discount $\gamma = 0.99$ per step.

$$
\max_\theta \; \mathbb{E}_{a_t \sim \pi_\theta(\cdot \mid o_t)} \left[ \sum_{t=0}^{T-1} \gamma^t r_t \right]
$$

An episode has up to 1,000 steps and ends early when the body falls. The observation is a part of the state of the
simulation, since the policy doesn't see the shape of the ground ahead.

## What the policy sees

Each control step, the policy gets 87 numbers from the spider, 51 from the hound and 45 from the skeleton
(`machine-learning/observation.cc`), each scaled to be about one at most. They are which way is down, how fast the body moves and turns in its
own frame, each joint's angle and speed, the action it took last, the command (metres a second forward
and to its left, and radians a second of turn), how high the body is above the ground under it, and the
gait's clock, as the sine and cosine of its phase. Training and `CreatureWalker` build them with the
same function, which gives a policy the same numbers in both. `CreatureWalker` runs a policy on a flat ground,
with HNE's `PolicyNet`, which needs no LibTorch.

## The gait

The gait that the reward asks for is a phase per leg at which its foot lifts (`machine-learning/gait.cc`).
The spider has an alternating tetrapod, as most spiders walk, in which L1, R2, L3 and R4 swing while the
other four hold the body up. The hound trots, with a hind leg and the front leg across from it in the air
together, while the legs of the skeleton take turns. The halves trade at the rate of the gait, with a moment
between them when all feet are down. A foot is highest at the middle of its swing. Asked to stand still, all feet stay down.

The gait also places the feet. While a foot is down, the body passes over the spot where it stands, from half a step
ahead of the foot's place under the body to half a step behind it, and in the air the foot swings back to the front. The
length of a step is the speed asked for times the seconds that a foot stays down, and a turn moves each foot along its
circle around the body.

## The reward

`CreatureEnvironment::step` adds up what a control step earns for following the command and for the gait, less a cost $c$
and less 10 when the body falls. A star marks what the command or the gait asks for.

$$
r = r_\text{command} + r_\text{gait} - c + 0.2 - 10 \cdot \mathbf{1}[\text{fall}]
$$

The command asks for a velocity $v^*$ over the ground and a turn $\omega_z^*$.

$$
\begin{aligned}
r_\text{command} = {} & 2 \exp\!\left( -\frac{\lVert v - v^* \rVert^2}{\sigma} \right) \\
& + w \exp\!\left( -\frac{(\omega_z - \omega_z^*)^2}{0.25} \right)
\end{aligned}
$$

Here $\sigma$ is the `speed_tolerance` of the creature, 0.05 m²/s² for the spider and the skeleton and 0.12 for the hound,
and $w$ is `turn_weight`, 2 for the skeleton and 1 for the others.

The gait earns up to 2 for each of three parts, which are $G$ for the feet that are down or up as planned, $H$ for their
heights and $P$ for their places.

$$
r_\text{gait} = 2 \left( \frac{G}{1.5} + H + P \right)
$$

Of the $D^*$ feet that the plan has down, $D$ are down, and of the $U^*$ that it has up, $U$ are up.

$$
G = \frac{D}{D^*} + \frac{1}{2} \cdot \frac{U}{U^*}
$$

While the plan has all feet down, the second share counts as 1. $H$ and $P$ are means over the $L$ legs, where $z_i$
is the height of a foot over the ground, $p_i$ its place on the ground as the body sees it and $\ell$ the lift of a
foot (`swing_height`).

$$
H = \frac{1}{L} \sum_{i=1}^{L} \exp\!\left( -\frac{(z_i - z_i^*)^2}{(\ell / 1.75)^2} \right)
$$

$$
P = \frac{1}{L} \sum_{i=1}^{L} \exp\!\left( -\frac{\lVert p_i - p_i^* \rVert^2}{\ell^2} \right)
$$

For the spider $\ell$ is 3.5 cm, which makes the tolerance of the height 2 cm.

The cost $c$ is the sum of these terms, in meters, seconds and radians.

| Part of the cost | Term |
|---|---|
| Bobbing up and down | $v_z^2$ |
| Rocking | $0.05\, (\omega_x^2 + \omega_y^2)$ |
| Tilting, with $d$ for the way down as the body feels it | $2\, (d_x^2 + d_y^2)$ |
| Changing the action from one step to the next | $0.02 \sum_j (a_{t,j} - a_{t-1,j})^2$ |
| Straining, with the force of a joint as a share of its limit | $0.0045 \sum_j (F_j / F_\text{max})^2$ |
| Fast joints | $0.00005 \sum_j \dot{q}_j^2$ |
| Joints far from the middle of their range | $0.02 \sum_j q_j^2$ |
| Sinking below the height $h_\text{low}$ (`low_height`) | $2 \max(0, h_\text{low} - h)$ |
| Feet that slide while they are down | $0.5 \sum_{i \text{ down}} \lVert \dot{p}_i \rVert^2$ |

## The algorithm

[Proximal policy optimization](https://arxiv.org/abs/1707.06347) (PPO) trains two networks together. The
actor is the policy, which gives the mean of a normal distribution per joint, with a learned spread
that is the same in all states. The critic estimates the discounted reward that follows from what the
body senses, and is dropped once training ends. A run of 50 million steps makes 4,883 updates, which go
through the same steps.

<!-- diagram: learning -->

1. The actor walks ten bodies for 1,024 steps, drawing its actions from the distribution, which
   collects 10,240 steps with their rewards.
2. [Generalized advantage estimation](https://arxiv.org/abs/1506.02438) goes back from the last step and
   measures how much better or worse an action turned out than the critic had estimated. Where the 20
   seconds ran out before the body fell, the critic's estimate stands in for the rest.
3. Adam changes both networks in passes over the 10,240 steps, in shuffled mini-batches. The loss
   compares how likely an action is now with how likely it was when it was taken, and clips that ratio
   to between 0.8 and 1.2, which removes the gain from moving the policy further on the same data.
4. The passes end early once the policy has moved further than the KL limit from the one that walked.

With $r_t$ as the scaled reward (`Scaling` below), the advantage $\hat{A}_t$ of the second step adds up the errors
$\delta_t$ of the critic $V$ from the end of the walk backwards, and its sum with the estimate is the return
$\hat{R}_t$ that the critic learns.

$$
\delta_t = r_t + \gamma V(o_{t+1}) - V(o_t)
$$

$$
\hat{A}_t = \delta_t + \gamma \lambda \hat{A}_{t+1} \qquad \hat{R}_t = \hat{A}_t + V(o_t)
$$

After a fall the terms of the next step are 0. The loss of the third step compares the policy with the one that
walked by the ratio $\rho_t$ of the likelihoods of an action, and scales the advantages of a mini-batch to a mean of
0 and a deviation of 1.

$$
\rho_t = \frac{\pi_\theta(a_t \mid o_t)}{\pi_\text{old}(a_t \mid o_t)}
$$

$$
\mathcal{L}_\text{actor} = -\mathbb{E}_t \left[ \min\left( \rho_t \hat{A}_t,\; \text{clip}(\rho_t, 1 - \epsilon, 1 + \epsilon)\, \hat{A}_t \right) \right]
$$

$$
\mathcal{L} = \mathcal{L}_\text{actor} + 0.5\, \mathbb{E}_t \left[ (V(o_t) - \hat{R}_t)^2 \right]
$$

The distance that the fourth step compares with the KL limit is $\mathbb{E}_t[\rho_t - 1 - \ln \rho_t]$, averaged over the
mini-batches of the update.

The settings are in `machine-learning/train.cc`, and the update is in HNE's
[`ppo.cpp`](https://github.com/nenuadrian/hades-neural-engine/blob/main/src/algorithms/ppo.cpp).

| Setting | Value | Meaning |
|---|---|---|
| Steps per update | 10 × 1,024 | Bodies by steps |
| Networks | 256 and 128 wide, ELU | The layers of the actor, and of the critic |
| Discount, γ | 0.99 | A reward one second later counts for 61% |
| GAE, λ | 0.95 | How far the advantages rely on rewards over the critic |
| Clip range, ε | 0.2 | The bounds of the ratio, 1 ± ε |
| Learning rate | 0.0003 | Adam, constant through the run |
| Passes and mini-batch | 5 and 2,560 | Up to 20 gradient steps per update |
| KL limit | 0.03 | Ends the passes of an update |
| Entropy bonus | 0 | The spread is free to shrink |
| Critic's loss | × 0.5 | Its weight beside the actor's loss |
| Gradient norm | 1.0 at most | Clipped over both networks |
| Spread at the start | 0.5 | The standard deviation of an action, where 1 is half a radian |
| Scaling | Clipped to ±10 | Observations by their running mean and deviation, rewards by the deviation of the return |

## Training

`CreatureEnvironment` (`machine-learning/environment.cc`) gives a body a command, a new one
after four seconds, within the speeds of its creature and a radian a second of turn, a tenth of the time
standing still, on ground that's bumpy half the time, with bumps of up to 4 cm. An episode lasts 20
seconds, or until the body falls or comes within a meter of the edge of the ground. The trainer runs ten
of them on ten threads.

### The spider

The reward is where the work was. Each of these was a training run. The first four are kept at the steps they were made in
(`ep117/step-2` to `ep117/step-5`), with their policies and their progress in `tools/spider/`, the folder's
name at those tags.

| Reward | What the spider learned |
|---|---|
| Follow the command, less bobbing, tilting, twitching, straining and sinking | Follows each command closely, on its four corner legs at 7.5 steps a second, the other four held up |
| And the gait, each foot down or up as planned and all of them near their planned heights | The gait, at two steps a second, while walking nowhere, at 0.02 m/s |
| Following the command first, worth three, and the gait one | Walks at the speed asked for, on L1, L4, R3 and R4, and turns at a third of the rate |
| Each foot scored alone, and the gait worth five once it walks | Walks on all eight, at the speed asked for, and falls in none of the tests, with L2 and R2 down for 7% of the time |
| A place for each foot too, and the same weight for the gait from the first step | Steps with all eight from 2 million steps on, and has each foot down for about half of the time |

The last is the policy in `machine-learning/spider/policy.json`, which took 15 minutes for 30 million steps on an
M4 Pro. Walking ahead at 0.4 m/s, each foot is down for between 45% and 57% of the time. Seven of the eight
come down 2 to 2.4 times a second, where the gait has 2, and R1 comes down 4.2 times, since it often taps the ground
twice. It walks at 0.40 m/s when asked for 0.4 and 0.57 for 0.6, on flat ground and within 0.01 of
that on bumps, and turns at 0.74 radians a second when asked for 0.8. Sideways and backwards it reaches more than nine
tenths of what it's asked for.

A foot that hovers a centimeter above the ground earns 78% of the reward for its height, and one that is held far up gets
no hint from it of which way is down. Speed and reward looked fine in such runs, while the feet showed the fault, which
is why the report of `nanommo_rl_walk` begins with them. It averages 30 walks of eight seconds, each from another pose
and another moment of the gait, since a single walk can show a foot landing twice as often as the next one does.

Why it took the first four runs is in [decision 64](../decisions/0064-the-spider-walks-with-a-policy-trained-by-ppo-in-mujoco-with-hne-and-run-without-libtorch.md).

### The Bone Hound

The hound learned with the same reward as the spider. The numbers that depend on the size of a body, such as the height
at which it crouches, are in its `Creature`. The policy in `machine-learning/bone-hound/policy.json` took 13 minutes for
30 million steps on an M4 Pro.

![Eight checkpoints of the hound, untrained and from 2 to 30 million steps, above the curves of its reward, speed and legs](../screens/training-wall-hound.webp)

| Steps | Asked to walk ahead at 0.8 m/s |
|---|---|
| Untrained | Stands |
| 2 million | Trots at two steps a second, nearly in place, at 0.14 m/s |
| 4 million | Trots at 0.50 m/s |
| 6 million | Trots at 0.79 m/s |
| 30 million | Trots at 0.77 m/s, with each foot down for half of the time |

Asked for 1.2 m/s, the final policy trots at 1.13, and at 0.29 back when asked for 0.3. To the side it reaches 0.28 of
0.3 m/s, and it turns at 0.84 radians a second when asked for 0.8. It fell in none of 560 walks of eight seconds, over seven
commands on flat ground and on bumps.

With the reward of the spider's fourth run, before the feet had places, a policy of 50 million steps ignored the gait until
about 16 million, fell in 3 of the same 560 walks, and turned at 0.71 radians a second.

### The skeleton

The policy in `machine-learning/skeleton/policy.json` took 20 minutes for 50 million steps on an M4 Pro. Its reward is
that of the other two, with twice as much for the turn.

![Eight checkpoints of the skeleton, untrained and from 2 to 50 million steps, above the curves of its reward, speed and legs](../screens/training-wall-skeleton.webp)

| Steps | Asked to walk ahead at 0.8 m/s |
|---|---|
| Untrained | Falls over |
| 2 million | Stays up and steps in place, at 0.03 m/s |
| 6 million | Steps in time with the gait, at 0.34 m/s |
| 12 million | Walks at 0.75 m/s |
| 20 million | Walks at 0.84 m/s |
| 50 million | Walks at 0.82 m/s |

The first policy earned 1 for the turn and turned slowly, which more steps didn't change. The second row has the turn at 2
and a `speed_tolerance` of 0.05 m²/s² in place of 0.15. Both ran 1,680 walks of eight seconds, over seven commands on flat
ground and on bumps.

| Reward | Turns when asked for 0.6 rad/s | Ahead, asked for 1.2 m/s | Back, asked for 0.3 m/s | To the side, asked for 0.2 m/s | Falls |
|---|---|---|---|---|---|
| 1 for the turn | 0.40 | 1.12 | 0.31 | 0.13 | 6 |
| 2 for the turn, closer to the speed | 0.56 | 1.18 | 0.27 | 0.12 | 1 |

Steps to the side are the weak side of the final policy. Training asks for them mixed with walking and turning, where a turn or a
walk straight ahead also comes up alone.

## Adding a creature

1. Write a file such as `bone_hound.cc`, which fills in a `Creature` and builds the parts of its model with
   `joints_per_leg` joints a leg, three by default, and a site called `<leg>_tip` at each foot.
2. Declare its function in `creature.h` and add it to `FindCreature`, which makes its name known to the tools.
3. Look at it with `nanommo_rl_view <name>`, which holds all joints at the middle of their range.
4. Add it to the parameters of `body_test.cc`, which checks that it stands on all its feet.
5. Train it for a few million steps with the wall open, and compare its speed and its legs with the reward.

## Monsters that learn

Another of the questions the [README](https://github.com/nanoMMO/nanoMMO#readme) asks is whether
reinforcement learning can train monsters to act in the world, with a process for it that others can
learn from and repeat, and this part is a plan that isn't built yet. A monster's environment would wrap
`World::Step` (`server/world/world.h`), which the offline client already runs without a server, with
the policy choosing where a monster moves and which skill it uses, from what it sees within its sight,
and trained against bots or against other policies. The policy would run in the world server through
`PolicyNet`, which needs no LibTorch, inside the time a tick of 50 ms leaves.