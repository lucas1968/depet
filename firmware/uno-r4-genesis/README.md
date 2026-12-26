# DEPET · `uno-r4-genesis` — first physical lifeform (Arduino UNO R4 WiFi)

A small glowing pixel creature **「蛍 / HOTARU」** living on the onboard 12×8 LED matrix of an Arduino UNO R4 WiFi.
It breathes, blinks, looks around, explores the edges of its world, gets curious, invites you, enjoys (but can be
overwhelmed by) touch, gets shy, startles, yawns, sleeps, dreams and remembers where you touched it after your
hand leaves. Behaviour is driven by a non-blocking engine with **mood, energy, curiosity, intimacy, alertness,
touch-load (habituation) and an 8-entry short-term episode memory**, plus a tiny persistent soul in EEPROM.

Everything is local-first: no cloud, no WiFi needed, free to put down, free to leave alone.

```
firmware/uno-r4-genesis/
├─ uno-r4-genesis.ino     Arduino glue: LED matrix, LOVE touch, optional sensors, JSONL serial, EEPROM
├─ depet_config.h         sensor switches + calibration
├─ depet_types.h          shared enums / structs (portable)
├─ depet_engine.h/.cpp    behaviour engine (portable, no Arduino dependency)
├─ depet_render.h/.cpp    12x8 sprite renderer (portable)
├─ PROTOCOL.md            USB serial JSONL protocol v1 + reserved extension points
└─ README.md              this file

host/
├─ depet_bridge.py        monitor / REPL / one-shot send / ASCII frame decoder / JSONL log
├─ verify_hardware.py     timed real-hardware verification script (writes experiments/hardware-001*)
└─ sim/depet_sim.cpp      desktop simulator using the exact same engine + renderer

docs/hardware/            wiring + parts guide (images 01..09, index.html)
experiments/              hardware-001.jsonl / -summary.json / -frames.txt (real board transcript)
```

## Hardware

| Item | Use |
|---|---|
| Arduino UNO R4 WiFi (VID 0x2341 / PID 0x1002) | MCU + 12×8 LED matrix |
| Back-side heart-shaped **LOVE** pad | capacitive touch (onboard, no wiring) |
| optional: 3–4 pin sensor **modules** | light A0 · sound A1 · motion D2 · HC-SR04 D4/D5 · side touch D9/D6 |
| **D7 is reserved** | CTSU TSCAP pin used by `Arduino_CapacitiveTouch` — never wire anything to D7 |

No resistors or capacitors are required when using modules (D bundle).

## Build & flash (this machine)

```powershell
$cli = "E:\depet\.tools\arduino-cli\arduino-cli.exe"
$cfg = "E:\depet\.tools\arduino-cli.yaml"

& $cli compile --fqbn arduino:renesas_uno:unor4wifi --config-file $cfg "E:\depet\firmware\uno-r4-genesis"
& $cli upload  -p COM3 --fqbn arduino:renesas_uno:unor4wifi --config-file $cfg "E:\depet\firmware\uno-r4-genesis"
```

Core / libraries used: `arduino:renesas_uno@1.6.0` (bundles `Arduino_LED_Matrix`, `EEPROM`),
`Arduino_CapacitiveTouch@1.4.0`, `ArduinoJson@7.4.3`.
(v0.1.0: 97,132 bytes flash / 37 %, 8,780 bytes global RAM / 26 %.)

## Sensor switches — `depet_config.h`

| define | default | wiring (module version) | firmware pin |
|---|---|---|---|
| `DEPET_ENABLE_TOUCH` | 1 | onboard LOVE pad, no wiring | `LOVE_BUTTON` |
| `DEPET_ENABLE_SIDE_TOUCH` | 0 | wire / foil on D9 (left) and D6 (right) | D9, D6 |
| `DEPET_ENABLE_LIGHT` | 0 | module VCC→5V, GND→GND, **AO→A0** | A0 |
| `DEPET_ENABLE_SOUND` | 0 | module VCC→5V, GND→GND, **AO→A1** | A1 |
| `DEPET_ENABLE_MOTION` | 0 | PIR **OUT→D2** (5V/GND) or tilt module DO→D2 | D2 (`DEPET_MOTION_IS_PIR`) |
| `DEPET_ENABLE_DISTANCE` | 0 | HC-SR04 VCC→5V, GND→GND, Trig→D4, Echo→D5 | D4, D5 |

Enable one sensor at a time, reflash, and tell the bridge what you see. Calibration:
`DEPET_TOUCH_THRESHOLD` 500, `DEPET_KNOCK_THRESHOLD` 120, `DEPET_LIGHT_DARK/BRIGHT` 60/850.

## Behaviour at a glance

- **Drives**: `energy` drains ~0.0013/s awake (sleeps below 0.27, recovers 0.007/s asleep, wakes naturally ≥0.94);
  `curiosity` is a temperament-driven baseline that actions consume and stimuli bump;
  `mood` mean-reverts; `intimacy` grows while being petted and decays very slowly; `alert` spikes on startle and decays;
  `touchLoad` accumulates with petting and decays (~28 s) → after ~5 s of continuous petting (or 4 rapid pokes) it goes **shy**.
- **Actions**: idle · look · explore · invite · happy · shy · startle · tired · yawn · sleep · waking · remember.
- **Micro life**: pixel breathing between 3 silhouettes (exhale/rest/inhale), random blinks + double blinks, gaze saccades,
  antenna twitches, hop/bounce, drifting sleep motes, dream twitches, sparkles on happy/invite/petting.
- **Memory**: after any touch release it enters `remember` — looking down at its heart (LOVE pad) or toward the side
  that was touched for 2–6 s; soft/hard knocks, shadows, motion and distance also leave short-term episodes.
- **Sleep**: `nap` or low energy → yawn → curled sleep; a tap gives a sleepy snuggle, a longer hold or second tap wakes it;
  strong knock/motion/bright light can wake it too.
- **Soul**: intimacy + temperament + seed16 persisted in EEPROM, restored at boot (`hello.soul.persisted=true`).
- **Habits**: `favSide` — the touch side it has most `remember` entries for (left / heart / right); it glances that way
  while idle and enjoys being petted there a little more. `napX` — its own nap corner (3.5..7.5), chosen once from the
  soul seed, persisted, and used as the target every time it falls asleep (see `diag.favSide` / `diag.napX`).

## Host tools

```powershell
# live monitor (state + events), optional ASCII of the real 12x8 frame
python E:\depet\host\depet_bridge.py --port COM3
python E:\depet\host\depet_bridge.py --port COM3 --frames

# interactive REPL (pet / knock / light / nap / wake / forget / set ...)
python E:\depet\host\depet_bridge.py --port COM3 --repl

# one-shot injection then listen
python E:\depet\host\depet_bridge.py --port COM3 --send pet --send "knock 0.85" --listen 6

# full scripted real-hardware verification (writes experiments/hardware-001.*)
python E:\depet\host\verify_hardware.py --port COM3

# real local inner voice: a tiny Qwen2.5-0.5B-Instruct Q4_K_M GGUF (491 MB) loaded into Ollama
#   ollama create depet-mini -f E:\depet\.tmp\Modelfile     (FROM E:\depet\.tools\models\qwen2.5-0.5b-instruct-q4_k_m.gguf)
python E:\depet\host\depet_llm.py --port COM3 --provider ollama --model depet-mini --interval 20

# rhythm social peer: virtual repeated encounters, or two-board relay
python E:\depet\host\depet_peer.py --port COM3 --virtual --visits 4 --gap 2
python E:\depet\host\depet_peer.py --port COM3 --port-b COM4
```

## Desktop simulator (same engine, no board needed)

```powershell
$zig = "C:\Users\admin\AppData\Local\Programs\Python\Python312\Lib\site-packages\ziglang\zig.exe"
& $zig c++ -std=c++17 -O1 -I "E:\depet\firmware\uno-r4-genesis" `
  "E:\depet\host\sim\depet_sim.cpp" "E:\depet\firmware\uno-r4-genesis\depet_engine.cpp" `
  "E:\depet\firmware\uno-r4-genesis\depet_render.cpp" -o "E:\depet\host\sim\depet_sim.exe"

& E:\depet\host\sim\depet_sim.exe --scenario      # scripted interaction + ASCII frames
& E:\depet\host\sim\depet_sim.exe --auto 20       # 20-min time-lapse + action histogram
```

## Protocol

See [PROTOCOL.md](PROTOCOL.md). JSON Lines at 115200 baud: `hello`, `state`, `event`, `frame`, `ack`, `pong`,
`error`, `diag`, plus `diary`, `replay`, `social`. Host commands: `ping`, `hello`, `state`, `frame`, `diag`,
`telemetry`, `pet`, `touch`, `knock`, `rhythm`, `consent`, `clock`, `startle`, `light`/`dark`/`bright`,
`motion`, `distance`, `nap`, `wake`, `forget`, `diary`, `replay`, `mood`, `set`, `lcdtest`.

## v0.1.0 feature set (all verified on the UNO R4 WiFi)

- **Display**: onboard 12×8 LED matrix + optional MAKEROBO I2C 16×16 LED matrix (two HT16K33 at `0x70`/`0x71`; dedicated 16×16 sprite: 3×3 eyes, 3-pixel feelers, feet, particles; `mxcfg` mapping persisted to EEPROM; `frame16` hex over serial) + optional I2C LCD1602 mirror (double-wide face, emotion word, bars, `REPLAY i/n`, `WELCOME BACK`).
- **Senses**: LOVE pad touch, D9/D6 side touch, A0 light, A1 sound/knock (+ rhythm capture), D2 PIR, D4/D5 HC-SR04.
- **Voice**: generative modular ambient tone on D3 (SoftTone, 1/16 duty, ~4-cycle plucks, low registers; non-repeating random walk + interaction motifs + rhythm echo; mic deaf window).
- **Memory**: 16-entry EEPROM journal + `lifeSec`, `diary` / `replay` / `forget`; 2 rhythm memories (hash of intervals only, no time/place/identity); soul = bond + 4 traits + seed16.
- **Social**: knock rhythm learning → half-beat-late echo → `recognized` on revisit (persists across reboot), `consent` switch, `decline` when off; quiet when asleep.
- **No-pressure companionship**: host `clock` sync + `lastSeenEpoch`; gap ≥ 6 h → gentle `welcome` (tier 1 ≥ 3 days) with soft motif + LCD message; never punishes absence.
- **Dream diary**: in deep sleep the creature has up to 3 meaningful dreams per sleep episode (22–42 s after dozing off, then every 2.5–6 min): `fireflies`, `warm-touch` (favourite side), `peer-rhythm` (recent knock/rhythm episodes), `far-edge`, `nap-corner` (its own corner). Each is a `dream` event (`dream` name + id) and a journal entry of kind `dream`; `diary` lists them (`depet_bridge` prints the dream name).
- **Night auto-dim**: the host sends its local `hour` with `clock`; between 22:00 and 07:00 the 16×16 matrix dims (brightness 4 → 2) and the buzzer drops to 1/32 duty (same pitch, quieter). `diag.night` / `diag.hour` show the state; `hour <0..23>` in the REPL simulates it.
- **Host tools**:
  - `host/depet_bridge.py` — monitor / REPL / frame ASCII / JSONL log (auto clock sync)
  - `host/depet_memory.py` — ERC-8350 `ExperienceDelta` commitments + `verify` / `export` / `forget` (see `docs/hardware/ERC-8350-MEMORY.md`)
  - `host/depet_llm.py` — inner voice via local LLM (`echo` fallback / `ollama` / OpenAI-compatible), sends low-key intents (`pet`, `rhythm`, `nap`, `wake`)
  - `host/verify_hardware.py` — scripted real-board regression
  - `host/depet_peer.py` — rhythm social peer (`--virtual` repeated encounters or `--port-b` two-board relay)
