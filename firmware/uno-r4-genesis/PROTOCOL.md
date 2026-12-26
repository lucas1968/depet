# DEPET · Serial Protocol v1 (`uno-r4-genesis`)

USB CDC · **115200 baud** · 8N1 · **JSON Lines** (one JSON object per line, UTF-8, `\n` terminated).
The board answers every command with `ack` / `pong` / the requested message, and emits `state`, `event` and optional `frame` messages on its own.

Chinese reference implementation for the host side: `E:\depet\host\depet_bridge.py`.

---

## 1. Host → Pet (commands)

| `cmd` | Fields | Default | Effect | Reply |
|---|---|---|---|---|
| `ping` | `id` (any) | – | liveness check | `pong` |
| `hello` | – | – | identity, capabilities, soul | `hello` |
| `state` | – | – | immediate snapshot | `state` |
| `frame` | – | – | immediate 12×8 frame | `frame` |
| `diag` | – | – | hardware / touch diagnostics | `diag` |
| `telemetry` | `interval_ms` (100–60000), `frames` (bool) | – | set periodic `state` interval and whether `state` carries `frame` | `ack` |
| `pet` | `strength` 0..1, `hold_ms` 150–8000 | 0.7 / 800 | simulated gentle touch hold on the LOVE pad (`touch_down → happy → touch_up → remember`) | `ack` + events |
| `touch` | `down` (bool), `side` `"love"`/`"left"`/`"right"` or `0`/`1`/`2`, `strength` | true / love / 0.7 | raw simulated touch; `down:true` stays held until `down:false` | `ack` + events |
| `knock` | `strength` 0..1, `side` -1/0/+1 | 0.7 / 0 | simulated knock / sound; >0.62 = startle, ≤0.62 = curious look | `ack` + events |
| `startle` | `strength` 0..1 | 0.8 | force a startle (wakes first if sleeping) | `ack` + events |
| `light` | `level` 0..1 | 0.5 | inject ambient light; a fast drop = shadow, a fast rise = bright light | `ack` |
| `dark` / `bright` | – | – | shortcuts: `light 0.05` / `light 1.0` | `ack` |
| `motion` | `strength` 0..1 | 0.6 | tilt / PIR event; >0.6 startle, ≤0.6 look around | `ack` |
| `distance` | `cm` | 999 | ultrasonic reading; sudden approach <13 cm after >14 cm = startle; lingering <22 cm = invite | `ack` |
| `nap` | – | – | force yawn → sleep | `ack` + events |
| `wake` | – | – | wake up / look around | `ack` + events |
| `forget` | – | – | erase bond + episode memory, write EEPROM | `ack` + `forget` event |
| `mood` | `delta` | 0.1 | shift mood | `ack` |
| `set` | `energy`, `mood`, `curiosity`, `intimacy` (any subset, 0..1) | – | debug / scenario control | `ack` |

Example lines:

```json
{"cmd":"pet","strength":0.75,"hold_ms":1400}
{"cmd":"knock","strength":0.85}
{"cmd":"telemetry","interval_ms":400,"frames":true}
{"cmd":"set","energy":0.22}
```

> PowerShell tip: `--send` accepts short REPL words (`--send pet`, `--send "pet 0.75 1400"`,
> `--send forget`). If you pass raw JSON in PowerShell, the inner quotes get stripped; use
> `--repl` or the REPL words, or double-quote-escape the JSON (`'{\"cmd\":\"pet\"}'`).

---

## 2. Pet → Host (messages)

### `hello` (on boot, and on `{"cmd":"hello"}`)

```json
{"type":"hello","fw":"0.1.0","name":"Hotaru","species":"hotaru","board":"uno-r4-wifi",
 "protocol":1,"baud":115200,"t":8238,"matrix":true,"loveTouch":true,
 "caps":["led_matrix","love_touch"],
 "soul":{"seed":32925,"bond":0.14,"persisted":true,
         "temperament":{"curiosity":0.71,"shyness":0.57,"affection":0.61,"energy":0.5}}}
```

`caps` values: `led_matrix`, `love_touch`, `side_touch`, `light`, `sound`, `motion`, `distance`
(the last five appear only when compiled in via `depet_config.h`).

### `state` (periodic, or on `{"cmd":"state"}`)

```json
{"type":"state","t":83926,"age":83926,"asleep":false,
 "action":"idle","emotion":"calm","eye":"open","shape":"rest",
 "mood":0.58,"energy":0.85,"curiosity":0.55,"intimacy":0.12,"alert":0,
 "touch":0,"breath":0.22,"sleepDepth":0,
 "temperament":{"curiosity":0.71,"shyness":0.57,"affection":0.61,"energy":0.5},
 "counts":{"touches":0,"pets":0,"startles":0,"sleeps":0},
 "sinceStimulusMs":83926,"sinceTouchMs":83926,"lastTouchSide":0,
 "touchRaw":4,"touchThr":500,"particles":0,
 "memory":[{"kind":"touch_end","side":0,"strength":0.75,"ageMs":4520}],
 "frame":"..."}
```

- `action`: `idle | look | explore | invite | happy | shy | startle | tired | yawn | sleep | waking | remember`
- `emotion`: `calm | curious | content | happy | expectant | wistful | shy | tired | sleepy | drowsy | startled | alert | waking | sleeping`
- `eye`: `open | blink | happy | sleepy | wide`
- `shape`: `exhale | rest | inhale | tall | sleep`
- `memory[].kind`: `touch | touch_end | knock | shadow | bright | motion | near | startle | invite | sleep`
- `frame` is present only when `telemetry.frames` is enabled or in the reply to `frame`.
- `touchRaw` is the live capacitive delta of the LOVE pad (baseline ~0–30; threshold 500).

### `event`

```json
{"type":"event","name":"happy","t":121000,"side":0,"strength":0.75,
 "action":"happy","emotion":"content","energy":0.84,"mood":0.66,"curiosity":0.52,"intimacy":0.14,"alert":0}
```

`name`: `action | happy | startle | touch_down | touch_up | notice | invite | answered | shy | snuggle | wake | sleep | dream | yawn | remember | forget`
(`action` events carry `"action":"<new action>"` instead of `side/strength`).
`dream` events carry `"dream":"<name>"` and `side` = dream id (`0 fireflies`, `1 warm-touch`, `2 peer-rhythm`,
`3 far-edge`, `4 nap-corner`); at most 3 meaningful dreams per sleep episode (22–42 s after falling asleep, then
every 2.5–6 min); visual dream twitches in between are not emitted.

### `frame`

```json
{"type":"frame","t":172124,"fb":"0000c0..."}
```

`fb` = 24 hex chars = 12 bytes = 96 bits. Bit index `i = r*12 + c` (`r` = 0 top … 7 bottom, `c` = 0 left … 11 right);
byte `i >> 3`, bit `i & 7`. `1` = LED on. `host/depet_bridge.py --frames` decodes it into ASCII and draws it.

### `ack` / `pong` / `error` / `diag`

```json
{"type":"ack","cmd":"pet","t":120810}
{"type":"pong","id":1,"t":97990,"fw":"0.1.0"}
{"type":"error","code":"bad_json","t":91538}
{"type":"diag","t":97990,"matrix":true,"loveOk":true,"touchRaw":0,"touchThr":500,"loveDown":false,"lightRawA0":266}
```

Errors: `bad_json`, `missing_cmd`, `line_too_long`, `unknown_cmd`.

---

## 3. Soul persistence (EEPROM)

11-byte record at EEPROM address 0 (UNO R4 WiFi, 8 KB emulated EEPROM):

| addr | content |
|---|---|
| 0..1 | magic `"DP"` |
| 2 | version `1` |
| 3 | bond: `round(intimacy*255)` |
| 4..7 | temperament: curiosity, shyness, affection, energy (each `0..255`) |
| 8..9 | `seed16` little-endian |
| 10 | checksum: `0x5A + sum(bytes[2..9])` mod 256 |

Written at most every 5 s and only when `|bond - savedBond| >= 3`. Loaded at boot → `hello.soul.persisted = true`.
`{"cmd":"forget"}` resets intimacy to 0.06 and clears the episode ring (temperament and seed stay).

---

## 4. Reserved extension points (not implemented in v0.1.0)

These are the agreed shapes for the next stages; the host may already listen for them.

**Local language model (host side)**
- Host reads `event` / `state` NDJSON, builds a prompt (temperament, drives, recent `memory`), and replies with the
  existing high-level commands (`pet`, `knock`, `light`, `set`, …) or future `{"cmd":"intent","name":"comfort|play|rest|curious","text":"..."}`.
- Reserved message: `{"type":"thought","t":...,"text":"...","source":"llm"}` — echoed by host tooling only; never stored on the pet.

**Long-term memory**
- v0.1.0 persists only the bond + temperament + seed (see §3) and a 8-entry short-term episode ring in RAM.
- Reserved: `{"cmd":"remember","key":"...","value":__}` / `{"cmd":"recall","key":"..."}` →
  `{"type":"memory","key":"...","value":...,"t":...}`; `{"type":"memory","op":"forget","key":"..."}`.

**Multi-device social (decentralised society of pets)**
- Reserved event: `{"type":"social","peer":"<opaque ephemeral id>","gesture":"knock|sway|gaze","pattern":[ms,...],"strength":0.6}`
- Reserved command: `{"cmd":"peer_signal","peer":"<opaque id>","pattern":[180,240,180],"consent":true}`
- Privacy intent: peer ids are ephemeral, no location/time/identity in shared records; rhythm patterns only; both sides opt in.
  Transport (ESP32-S3 WiFi/BLE or host relay) is deliberately left open.

---

## 5. Timing / defaults

| Item | Value |
|---|---|
| telemetry interval | 1000 ms (100–60000) |
| render rate on board | ~30 fps (`DEPET_RENDER_MS = 33`) |
| touch sampling | 25 ms, 2-sample press / 3-sample release debounce |
| LOVE pad threshold | 500 (`DEPET_TOUCH_THRESHOLD`) |
| seed | floating-pin noise at boot (`A2/A3/A0/A1` — never A4/A5, those are I2C) |

---

## 6. Implemented additions (hardware bring-up round)

### Commands added

| `cmd` | Fields | Effect |
|---|---|---|
| `diary` | – | reply `diary`: EEPROM journal (newest 16), `lifeSec`, `daysTogether`, counts |
| `replay` | `count` 1..6 | replay newest journal entries (2.6 s each): `replay` messages, re-enacts look/remember + audio motif, LCD shows `REPLAY i/n` |
| `rhythm` | `intervals` [ms] × 1..4, `strength`, `peer` | feed a knock rhythm: emits `social` (`heard` → `echo` → maybe `recognized`), learns / echoes it half a beat late |
| `consent` | `social` bool | social consent (EEPROM addr 24); off → rhythms get `decline` |
| `clock` | `epoch` unix sec, optional `test_gap_sec`, optional `hour` 0..23 (host local hour → night auto-dim), optional `minute` | wall-clock sync; gap ≥ 6 h → gentle `welcome` (tier 1 if ≥ 3 days), LCD `WELCOME BACK`, welcome motif; never a penalty |
| `lcdtest` | – | show `DEPET HOTARU / LCD 0x27 TEST` for 2.6 s |
| `mxtest` | – | show a corner test pattern on the 16×16 LED matrix (top row + left col + 5×5 corner block) for 4 s |
| `mxcfg` | `mode` 0/1, `swap`, `flipx`, `flipy`, `bitrev` (any subset, bools) | adjust the two-HT16K33 16×16 mapping; persisted to EEPROM (192..197); `ack` echoes the full config |
| `forget` | – | clears bond, journal, rhythm memories, writes EEPROM (already exported ERC-8350 commitments are unaffected) |

### Messages added

- `diary` `{lifeSec, daysTogether, total, entries:[{kind,side,strength,ageSec}], counts}` — journal kinds include `rhythm`, `welcome`, `happy`, `shy`, `invite`, `answered`, `startle`, `sleep`, `wake`, `yawn`, `snuggle`, `remember`, `dream` (its `side` is the dream id 0..4).
- `replay` `{index,total,kind,side,ageSec}` … `{done:true,total}`.
- `social` `{gesture:"heard|echo|recognized|decline", intervals:[..], length, familiar, delayMs?, peer?, consent}`.
- `event` name `welcome` `{gapSec, tier, daysTogether, action, emotion, mood, intimacy}` (the engine's internal `OUT_WELCOME` is folded into this single event).
- `diag` now also reports: `lcd`, `lcdAddr`, `mx16`, `mxMode`, `mxSwap`, `mxFlipX`, `mxFlipY`, `mxBitRev`, `audio`, `audioPlaying`, `audioFreq`, `audioMicPeak`, `audioPending`, `soundRawA1`, `knockBase`, `knockLast`, `distanceLastCm`, `journal`, `lifeSec`, `replayActive`, `consent`, `rhythmMem`, `favSide`, `napX`, `dreams`, `hour`, `night`, `clockSynced`, `daysTogether`, `lastSeenEpoch`.
- **Dream diary**: meaningful dreams are emitted as `dream` events (at most 3 per sleep episode, only in deep sleep) and written to the journal as kind `dream` with `side` = dream id; dream content is drawn from the creature's own life — `fireflies`, `warm-touch` (if it has a favourite side), `peer-rhythm` (if recent episodes include a knock/rhythm), `far-edge`, `nap-corner` (if it has its own corner). `diag.dreams` = number of dream entries currently in the journal.
- **Night auto-dim**: the host sends its local `hour` with `clock`. During `hour >= DEPET_NIGHT_START_HOUR (22)` or `hour < DEPET_NIGHT_END_HOUR (7)` the 16×16 matrix dims from brightness 4 to 2 (HT16K33 `0xE0|level`) and the buzzer runs at 1/32 duty instead of 1/16 (same pitch, quieter). `diag.hour` / `diag.night` show the current state; `hour` is RAM only (host resends on connect).
- **Habits (a life of its own)**: `favSide` is derived from the journal (the touch side with the most `remember` entries: `left` / `heart` / `right`, else `none`) — it biases idle gaze toward that side and gives a slightly warmer mood/intimacy when petted there. `napX` is its own sleeping corner (3.5..7.5), picked once from the soul seed and persisted; in `ACT_SLEEP` it drifts to `napX` instead of the centre.
- When the 16×16 matrix is present, `state` with `telemetry.frames=true` also carries `frame16` (64 hex chars, 16×16 bits row-major) and `frame` replies carry `fb16`. `host/depet_bridge.py --frames` decodes the 16×16 frame as ASCII automatically.

### EEPROM map (UNO R4 WiFi, 8 KB emulated)

| addr | bytes | content |
|---|---|---|
| 0..10 | 11 | soul: `"DP"`, ver 1, bond, 4 traits, seed16, checksum |
| 12..15 | 4 | `lifeSec` (u32) |
| 16..20 | 5 | journal header `"JL"`, ver 1, count (u16) |
| 24 | 1 | social consent (0/1) |
| 32..143 | 112 | journal ring: 16 × 7 B (`atSec` u32, kind, side, strength) |
| 160..183 | 24 | rhythm memory: `"RH"`, ver 1, count, 2 × (len, fam, 4 × u16 intervals) |
| 184..187 | 4 | `firstMetEpoch` (u32, host clock) |
| 188..191 | 4 | `lastSeenEpoch` (u32, host clock) |
| 192..197 | 6 | 16×16 matrix mapping: `"MX"`, ver 1, `mode`, flags (swap/flipx/flipy/bitrev), checksum |
| 198..199 | 2 | `napX`×10 (habitual nap corner 35..75), checksum (`0xA5 ^ v`) |

### Caps (v0.1.0)

`led_matrix, [lcd1602], love_touch, side_touch, light, sound, motion, distance, audio, rhythm_social, [mx16]`

### Host tools

- `host/depet_bridge.py` — monitor / REPL / one-shot send / ASCII frame decode / pretty `diary` (dream names) / JSONL log; auto-sends `clock` with local `hour` on connect; REPL `hour <0..23>` fakes the local hour for testing night mode.
- `host/depet_memory.py` — local private memory → ERC-8350 commitments (see `docs/hardware/ERC-8350-MEMORY.md`).
- `host/depet_llm.py` — local-LLM inner voice bridge (`echo` / `ollama` / `openai`-compatible); logs to `memory/inner_voice.jsonl`.
- `host/verify_hardware.py` — scripted real-hardware regression (`experiments/hardware-001*`).
- `host/depet_peer.py` — rhythm social peer: `--virtual` repeated encounters (new rhythm → hears → half-beat-late echo → revisit → recognized) or `--port-b` two-board relay with consent/decline handling.
