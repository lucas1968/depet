# Developer guide

Run from the repository root with Node.js 20 or newer. The browser demo and engine use only local assets and platform APIs. No install step is needed.

| Command | What to expect |
| --- | --- |
| `npm start` | Build the app, comparison and checks, then bind to 127.0.0.1 on port 8000. Stop with Ctrl+C. |
| `npm test` | Run the engine, display, persistence and continuity tests. |
| `npm run simulate -- 42 240` | Simulate twelve animals for 240 ticks with seed 42. |
| `npm run evaluate` | Compare Genesis with the current engine over three seeded populations. |
| `npm run cycle` | Run tests, replay and build. Save a fresh receipt and outputs under `.local/runs/`. |

Visit the [habitat](http://127.0.0.1:8000/), [masked A/B replay](http://127.0.0.1:8000/lab) and [browser checks](http://127.0.0.1:8000/check). Click **Run checks** and keep the tab in front. Tests use synthetic stores. Verify real touch and app restarts separately.

Tap or stroke to soothe. Hold for over 500 ms and release to poke. In Society, select a pet to see its portrait. With the canvas focused, Enter or Space gives a gentle touch. Add Shift for a poke. Inputs within two ticks of the previous accepted touch give visual feedback without another memory. Simulation time pauses while hidden, closed or reading Memory.

A local archive contains all twelve creatures, relationships and at most 64 recent events per animal. Export before moving to another origin or opening the same world in a second tab. File URL persistence varies. Restore creates a backup first. Exports are unencrypted.

## Reproducibility

Unzip the [single-file demo](https://github.com/lucas1968/depet/raw/refs/heads/main/docs/DEPET.zip) and open `DEPET.html` to try the frozen Lab 002 build. The current source lives in [src](../src). The [recorded run](../experiments/receipt-002.json) includes artifact digests. Keep the 002 comparison fixed. When an experimental engine diverges, the comparison builder deliberately rejects it. Use `node tools/build.mjs` and `npm run serve -- 8001` to view that candidate on its own origin.

## Experiment branches

The two archived branches preserve the original engines, tests and results. The public history omits a hardware cost estimate from the Android planning notes. The original local IDs in frozen study records refer to the same experiments under the following public commits.

| Lab record | Local ID | Public ID |
| --- | --- | --- |
| Genesis | `3395fb5` | `e8bdbe4` |
| Protocol 002 | `c96a232` | `db4218d` |
| Recorded run | `17db1c4` | `d7a7879` |
| Lab 002 | `6afdb30` | `81843a7` |

To inspect Genesis without changing the main checkout, run the following after cloning.

```sh
git worktree add --detach ../DEPET-genesis origin/experiment/001-genesis
```

For the optional [003 study](../lab/plan-003.md), create a separate clone with `git clone -b experiment/002-recognition https://github.com/lucas1968/depet.git ../DEPET-002`. In that clean 002 clone, `npm run next` creates a sibling worktree and commits the study plan before edits. For routine contributions, branch from main as described in [Contributing](../CONTRIBUTING.md).

[Lab 002 results](RESULTS-002.md) · [Two-device test](START-HERE.md) · [README](../README.md)
