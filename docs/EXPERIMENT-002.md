# 002 · A slower life

Preregistered 2026-12-16, before implementing or running the comparison. Control is Genesis commit 3395fb5fb772ba3a4035d94f13237678a2dc207d. Freeze its tests and constitution. One local experiment, no external services, users or devices. Stop after the decision. Keep every failed gate in the journal.

## Question and alternatives

Does the pet have enough time to finish one recognizable gesture? The control rerolls actions every 600 ms. A visual crossfade alone could hide the changes but would leave intent and logs unstable. Test short, interruptible bouts, a simulated day/night drive and affinity that fades during absence and influences future approaches. Compare the whole change with the control. Causal attribution to individual features will require ablations. A cloud model conflicts with offline use.

## Fixed evaluation

- Paired seeds 42, 97 and 7331, twelve agents, 1,200 ticks per seed without input. Use 100 ticks per nominal minute. Count switches between consecutive observed actions, excluding initialization, per animal per minute. Report mean length of uninterrupted idle bouts (rest or observe, split at action changes), unique pairs, encounters, repeated pairs, active ticks, day/night rest share and full replay hashes.
- For **each** seed reduce switches by at least 40% and at most 90% vs Genesis. At least five distinct actions across the population, at least 40% ticks active (neither rest nor observe), at least six reciprocal pairs and at least one repeat encounter in each run. More resting at night than by day across the pooled candidate. No dependence on wall time.
- Keep all nine original tests unchanged. Check bounded values, reciprocal relationships and memory, byte-identical repeat runs and save/restore continuation at tick 601. Demonstrate in controlled tests that absence reduces affinity without losing encounter count, and a remembered peer can change action choice. Preserve a v1 snapshot, including its RNG, identity, touch memories and bonds. Reject malformed saves without overwriting.
- Verify an offline single HTML build in a fresh browser context with real input, pause/resume, reload, JSON export and restore, blocked or corrupt storage, and zero external requests. Check the society view and individual touch at 360, 720 and 1440 CSS px. No horizontal overflow or uncaught page errors.
- Separate presentation checks from the simulation. Inspect native renders at all three widths for legibility, contrast, clipped creatures, interface interference and differentiated silhouettes. A same-scene blind comparison should be possible without revealing the engine. No human ratings are available in this run. Do not infer preference or attachment from a proxy.

## Decision

Keep a passing candidate on the isolated experiment branch for review. Any failed gate blocks recommendation. Record failures before fixes and rerun the full fixed suite. Do not merge, publish, schedule background work, access real records or buy hardware. Preserve branch 001 for rollback. Prioritize a runnable local demonstration and a repeatable next cycle.
