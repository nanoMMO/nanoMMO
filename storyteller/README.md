# The storyteller

mvGPT's completions API, from [mvGPT](https://github.com/nenuadrian/mvGPT) at
[`ep014/end`](https://github.com/nenuadrian/mvGPT/tree/ep014/end): `server.py`, `tokenizer.py` and
`requirements-server.txt` as they are there, and the `server` stage of the Dockerfile there. mvGPT is
under the MIT licence, in `LICENSE`.

It serves [`nenuadrian/nanoMMO-storyteller`](https://huggingface.co/nenuadrian/nanoMMO-storyteller) from the Hugging Face Hub,
at the `v1` tag, which writes short tales of the game's lands from a few words, as an OpenAI-style
`POST /v1/completions` on port 8000. It writes the requests that wait at the same time together, up to 16 at once.

`MVGPT_REPO` and `MVGPT_REVISION` name the model, which the Dockerfile sets. A folder in the container works as
`MVGPT_REPO` too. mvGPT's smaller model of children's stories is `nenuadrian/mvGPT` at `ep003-sft`.
