# Reinforcement learning

Trains a policy with PPO that walks a spider of eight legs in MuJoCo, and shows and measures the result.
`environment.cc` has the commands and the reward, `policy.json` the trained policy and `training.csv`
its progress.

| Program | Arguments | What it does |
|---|---|---|
| `nanommo_rl_view` | `[policy.json]` | Shows the spider in a window, with W A S D to walk, Q and E to turn and R to reset. It stands still without a policy |
| `nanommo_rl_walk` | `<policy.json>` | Prints how the legs take part and how well the spider follows each command |
| `nanommo_rl_train` | `<folder> [steps]`, 40 million by default | Trains a policy, and writes it to the folder each two million steps and at the end |

```bash
cmake --preset release && cmake --build --preset release --target nanommo_rl_view nanommo_rl_walk
./build/bin/nanommo_rl_view tools/reinforcement-learning/policy.json
./build/bin/nanommo_rl_walk tools/reinforcement-learning/policy.json
```

The trainer needs LibTorch, from a Python that has PyTorch, and the `rl` preset.

```bash
python3 -m venv .venv && .venv/bin/pip install torch
PATH=$PWD/.venv/bin:$PATH cmake --preset rl && cmake --build --preset rl
./build-rl/bin/nanommo_rl_train runs/mine
```

[Reinforcement learning](../../docs/ai/reinforcement-learning.md) describes the body, the observations
and the reward.
