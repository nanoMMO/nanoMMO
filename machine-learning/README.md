# Machine learning

Trains policies that walk a spider, the Bone Hound and a skeleton in MuJoCo, with PPO from
[Hades Neural Engine](https://github.com/nenuadrian/hades-neural-engine), and shows and measures the result.
`environment.cc` has the commands and the reward, while `spider.cc`, `bone_hound.cc` and
`skeleton.cc` have the bodies. The folders `spider/`, `bone-hound/` and `skeleton/` have their trained policies and the
progress of the training. The policies are also on the Hugging Face Hub, as
[nanoMMO-creatures](https://huggingface.co/nenuadrian/nanoMMO-creatures), with code that runs them in Python.

| Program | Arguments | What it does |
|---|---|---|
| `nanommo_rl_view` | `[policy.json or creature]` | Shows a creature in a window, with W A S D to walk, Q and E to turn and R to reset. A name in place of a policy, such as `bone-hound`, shows it standing still |
| `nanommo_rl_walk` | `<policy.json>` | Prints how the legs take part, over 30 starts, and how well the creature follows each command |
| `nanommo_rl_wall` | `<folder> [checkpoints]`, 8 by default, and `--picture <file.png> [seconds]` | Walks the checkpoints of a run side by side above the curves, also while it trains |
| `nanommo_rl_train` | `<folder> [steps] [creature]`, 40 million and `spider` by default | Trains a policy, and writes it to the folder at the start, each two million steps and at the end. A second start in the same folder goes on with the run |

The folder builds with the option `NANOMMO_MACHINE_LEARNING`, which the preset `machine-learning` turns on.

```bash
cmake --preset machine-learning && cmake --build --preset machine-learning
./build-machine-learning/bin/nanommo_rl_view machine-learning/bone-hound/policy.json
./build-machine-learning/bin/nanommo_rl_walk machine-learning/bone-hound/policy.json
```

The trainer needs LibTorch, from a Python that has PyTorch, and the preset `training`.

```bash
python3 -m venv .venv && .venv/bin/pip install torch
PATH=$PWD/.venv/bin:$PATH cmake --preset training && cmake --build --preset training
./build-training/bin/nanommo_rl_train runs/mine
```

[Reinforcement learning](../docs/ai/reinforcement-learning.md) describes the bodies, the observations,
the algorithm with the settings, and the reward.
