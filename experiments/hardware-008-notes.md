# hardware-008 · 梦境日记 + 夜间自动调暗 (2026-12-27)

Board: Arduino UNO R4 WiFi on COM3 · firmware `uno-r4-genesis` 121,536 B flash (46%) / 11,828 B RAM (36%)

## Night auto-dim (`clock.hour` → `night`)

`hour` toggling verified on the board (`diag` excerpts):

| command | `diag.hour` | `diag.night` |
|---|---|---|
| bridge connect (real local hour, 03:xx Sydney) | 3 | **true** |
| `--send "hour 14" --send diag` | 14 | **false** |
| `--send "hour 23" --send diag` | 23 | **true** |

When `night=true` (hour ≥ 22 or < 7):
- 16×16 HT16K33 matrix brightness `0xE4` → `0xE2` (level 4 → 2), restored to 4 by day
- buzzer SoftTone step count 16 → 32 (duty 1/16 → 1/32, same pitch, quieter)
- host bridge sends `{"cmd":"clock","epoch":…,"hour":localHour,"minute":…}` on every connect; REPL: `hour 23`

## Dream diary (`dream` event → journal kind `dream`)

Live run (`hardware-008.jsonl`), `wake` → `set energy=0.5` → `nap`:

```
action -> yawn
action -> sleep
EVENT dream: dream=nap-corner (id=4) strength=1 action=sleep emotion=sleeping    # ≈40 s after falling asleep
action -> waking          (after host `wake`)
action -> look
```

`diary` right after the dream (bridge pretty-print, newest first):

```
DIARY life=4293s days=0 total=284 ...
  -1s   dream     dream=nap-corner  side=4 strength=1.00
  -42s  sleep     side=0  strength=0.78
  -44s  yawn      side=0  strength=0.47
```

- Dream content is drawn from the creature's own life: `fireflies` (0), `warm-touch` (1, has favourite side),
  `peer-rhythm` (2, recent knock/rhythm episode), `far-edge` (3), `nap-corner` (4, has its own corner). Here it
  dreamed of its nap corner (`napX=7.5`) while curled up there.
- Limits: first dream 22–42 s after falling asleep, then every 2.5–6 min, max 3 meaningful dreams per sleep episode,
  only when `sleepDepth > 0.45`; in-between dream twitches stay visual-only (no event / no journal entry).
- `diag.dreams` = dream entries currently in the 16-entry journal (was 0, then 1 after the dream).
- Host simulator rebuilt with the same engine: `--auto 8` → `sleep episodes: 1 … sleep 1` clean.
