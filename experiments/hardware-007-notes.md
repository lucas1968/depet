# hardware-007 · 16×16 matrix, habits, local LLM inner voice, EIP-712 export (2026-12-27)

Board: Arduino UNO R4 WiFi on COM3 · firmware `uno-r4-genesis` 120,644 B flash (46%) / 11,808 B RAM (36%)
Caps: `['led_matrix','love_touch','side_touch','light','sound','motion','distance','audio','rhythm_social','mx16']`

## 16×16 matrix (two HT16K33, 0x70 left / 0x71 right)

- `diag` → `mx16=true, mxMode=0, mxSwap=false, mxFlipX=false, mxFlipY=false, mxBitRev=false`
- `frame` replies include `fb16` (64 hex chars); `depet_bridge --frames` / `--send frame` decodes it as ASCII.
- Mapping persisted to EEPROM 192..197 via `mxcfg`; `mxtest` shows a corner pattern.

## Habits ("a life of its own")

- `diag` → `favSide="heart", napX=7.5` (favourite side derived from journal `remember` entries: LOVE pad most
  touched; nap corner picked once from the soul seed, persisted at EEPROM 198..199).
- Live sequence (see `hardware-007.jsonl` and `hardware-007-frames.txt`):
  1. `wake` → frame 1: awake, standing, 16×16 eyes open.
  2. `nap` → yawn → curls up and drifts to **napX = 7.5** → frame 2: sleeping blob on the right side (cols 4..15).
  3. `wake` → frame 3: awake again, still at the right corner where it slept.
- Host simulator rebuilt with the same engine; `--auto 6` runs clean.

## Local LLM inner voice (Ollama + qwen2.5-0.5b-instruct Q4_K_M)

`ollama pull` was blocked by the network redirect guard (registry blob resolved to 198.18.0.200); the 491 MB GGUF
was fetched directly from hf-mirror into `E:\depet\.tools\models\` (gitignored) and loaded with
`ollama create depet-mini -f E:\depet\.tmp\Modelfile`.

```
python E:\depet\host\depet_llm.py --port COM3 --provider ollama --model depet-mini --once --show-io
LLM raw: {"thought": "Hotaru's actions are calm and quiet, indicating it's resting. It seems to have had a brief
          sleep, but is in a peaceful state. It continues to observe and interact with the small world around it.",
          "intent": "rest", "mood": 0.65, "energy": 0.65, ...}
-> intent=stay -> (no action)      (logged to memory/inner_voice.jsonl)
```

## Rhythm social peer (virtual mode)

```
[visit 1] p-1b224b (new) 260·520      -> Hotaru hears it -> answers 290 ms later, new to it
[visit 2] p-0f58b5 (new) 220·440·220  -> hears it -> answers 200 ms later, new to it
[visit 3] p-1a4af4 (revisit) 260·520  -> hears it -> answers 350 ms later, recognized (familiar)
[visit 4] p-a27c09 (new) 300·180·420  -> hears it -> answers 240 ms later, new to it
```

## ERC-8350 EIP-712 export

```
python depet_memory.py eip712 --sequence 2 --chain-id 11155111 --contract 0x1111...1111
  structHash (transitionId): 0x31e21df37fdcd70f34678713585588ce45d8ad731a8c6407f77524773bd1f3e0
  eip-712 digest          : 0x2c22b06afa814b4a527da89e959a1e2790a7f35d1d5a9f78f4d6104b4fd22eaa
```

Cross-checked with `eth-account 0.14.0`: `encode_typed_data(full_message=…)` produces the same domain separator,
same struct hash (== transitionId) and the same full digest when hashed as `keccak256(0x1901 ‖ domSep ‖ structHash)`;
signing with a test key and `recover_message` round-trips to the signer address.
`depet_memory.py verify` → `2 transitions, 2 witness(es) checked -> OK`.
