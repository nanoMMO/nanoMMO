# Trained models

The models that nanoMMO trained are on the [Hugging Face Hub](https://huggingface.co/nenuadrian), under the MIT license, with
a page each on how it was trained, what it was measured at and what it gets wrong.

| Model | What it does | Size | On the Hub |
|---|---|---|---|
| The storyteller | Writes a tale of the game's lands from three words | 110 million parameters, 441 MB | [nanoMMO-storyteller](https://huggingface.co/nenuadrian/nanoMMO-storyteller) |
| The creatures | Walk a spider, the Bone Hound and a skeleton in MuJoCo | 46,000 to 59,000 parameters, 1 MB each | [nanoMMO-creatures](https://huggingface.co/nenuadrian/nanoMMO-creatures) |
| mvGPT | The language model that the storyteller started from | Up to 110 million parameters | [mvGPT](https://huggingface.co/nenuadrian/mvGPT) and the [checkpoints](https://huggingface.co/nenuadrian/mvGPT-checkpoints) |

The repository has the policies of the creatures too, in `machine-learning/`, and leaves the storyteller out because GitHub
refuses files above 100 MB. A tag on the Hub names a version, such as `v1`, and stays as it is when a newer model
arrives.

## The storyteller

![A transformer with 12 blocks, from three words to the next token of the story](../screens/storyteller-model.webp)

```python
from transformers import AutoModelForCausalLM, AutoTokenizer

name = "nenuadrian/nanoMMO-storyteller"
tokenizer = AutoTokenizer.from_pretrained(name, revision="v1")
model = AutoModelForCausalLM.from_pretrained(name, revision="v1")

ids = tokenizer("Words: skeleton, crypt, candle\nStory:", return_tensors="pt").input_ids
out = model.generate(ids, max_new_tokens=100, do_sample=True, temperature=0.8, top_k=50)
print(tokenizer.decode(out[0, ids.shape[1]:], skip_special_tokens=True))
```

It started from mvGPT's model of web text and learned from 1,680 tales, which a larger language model, Qwen3.5-35B-A3B, wrote from a
description of the lands. Of 300 tales of the final model, 281 ended within 100 tokens, and they used 620 of the 780 words
that were asked for. [The storyteller](storyteller.md) has the service that runs it beside the servers.

## The creatures

A policy is a JSON file with the weights of a small neural network. `PolicyNet` of
[Hades Neural Engine](https://github.com/nenuadrian/hades-neural-engine) runs it in the tools, and `policy.py` on the Hub does the same
in Python with NumPy. In the viewer, W A S D walk, Q and E turn, and R resets.

```sh
cmake --preset machine-learning && cmake --build --preset machine-learning
./build-machine-learning/bin/nanommo_rl_view machine-learning/skeleton/policy.json
```

[Reinforcement learning](reinforcement-learning.md) describes the bodies, the reward and the training.

## Publishing a version

1. Copy the files into a folder with the `README.md` of the model's page, whose first lines have the license, the datasets and the
   base model.
2. Run the example from that folder, and compare the measurements on the page with the new model.
3. Upload the folder with `hf upload <name> <folder>` and add a tag with `hf repo tag create <name> <tag>`.
4. Change the tag where the game names it, such as `storyteller/Dockerfile`.
