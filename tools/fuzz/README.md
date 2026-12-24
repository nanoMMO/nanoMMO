# Fuzz

Two libFuzzer targets, which run with AddressSanitizer and UndefinedBehaviorSanitizer.

| Fuzzer | Input | What it checks |
|---|---|---|
| `world_fuzzer` | Messages from clients, with NaNs and slots out of range | The invariants of `World`, such as positions, health, bags and quests |
| `stories_fuzzer` | Text from the storyteller | A story splits into lines that fit in a chat message, in whole characters |

```bash
docker build --target fuzz -t nanommo-fuzz .
docker run --rm nanommo-fuzz build-fuzz/bin/world_fuzzer -max_total_time=60
docker run --rm nanommo-fuzz build-fuzz/bin/stories_fuzzer -max_total_time=60
```

Without Docker, the `fuzz` preset builds them with a Clang that has libFuzzer, which Apple's doesn't.

```bash
cmake --preset fuzz && cmake --build --preset fuzz
./build-fuzz/bin/world_fuzzer -max_total_time=60
```

A failed check saves its input as `crash-<hash>`, and the fuzzer replays it when given that file.
[Fuzzers](../../docs/checks.md#fuzzers) lists the checks.
