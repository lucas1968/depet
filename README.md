# DEPET · v0.1 · Experiment 002

An offline, touch-first habitat with twelve procedural species. This branch continues Genesis. Its original constitution, nine tests, baseline engine and recorded outcomes are preserved. The default world is a reproducible simulation with seed 42. All pets live on one computer.

**中文实验记录**　[第 002 轮结果](docs/RESULTS-002.md) · [预注册](docs/EXPERIMENT-002.md) · [后续计划](docs/ROADMAP.md) · [Android 实施计划](docs/ANDROID-PLAN.md)

## Use the prototype

Open the supplied DEPET_v0.1.html in a browser. Tap or stroke to pet. Hold over 500 ms and release to poke. Switch to Society and select another animal without touching its mood. Use the arrows to cycle. Enter or Space gives a gentle touch, Shift plus either key gives a poke when the canvas is focused. Pause stops the simulation clock. Touch inputs within two ticks of the previous accepted touch give visual feedback without adding another event. Open Memory for a paused view, event trail, relationships and archive controls.

The whole world is saved locally at each tick. The legacy Genesis key is left intact. A unique backup key is reserved before a confirmed restore. The previous habitat can also be exported during that session. Archives are plaintext JSON, with the most recent 64 events per animal and longer-lived bond counts and trust. There is no account, sync, radio, cryptographic identity or remote inference. Time freezes while closed or hidden. Avoid two concurrent writers to one origin. File-URL persistence varies by browser, and moving the file can change the local store. Use Export JSON before moving it. A storage warning means the session is temporary.

Open DEPET_Lab_002.html for a 36-second masked A/B comparison in Chinese. It runs the two engines with the same artwork. It uses no archives and records no votes. Development review and automated graphics checks are separate from independent human evaluation, which remains outstanding.

## Reproduce from source

Node.js 20+ and Git for branching. No package installation is required. Run inside the source directory.

```sh
npm test
npm run simulate -- 42 240
npm run evaluate
npm run cycle
npm run serve
```

The local server serves only built documents on loopback. Visit [the habitat](http://127.0.0.1:8000/), [the viewer](http://127.0.0.1:8000/lab) or [browser checks](http://127.0.0.1:8000/check). Click Run checks and keep the test tab in front. Its six checks use synthetic stores. Confirm real touch, JSON and reload separately. Stop the server with Ctrl+C. The older Python smoke script is archived under tests/fixtures and targets only Genesis.

Each cycle writes a new timestamped directory under .local/runs containing the test transcript, fresh simulation, contact distribution, builds, hashes, failure reason when present and a technical decision. A cycle stops on failure or budget exhaustion. The receipt marks human and browser review as pending for each new run. The delivered experiment's browser evidence lives in experiments/browser-002.md. The fixed 002 viewer refuses to display changed evidence as its own. Build all documents with npm run build on the delivered branch. Use node tools/build.mjs for a new prototype without the historical comparison.

## Git and rollback

The source kit includes DEPET.git.bundle alongside the source directory. From the unzipped kit, clone it to a **new** directory to work with history.

```sh
git clone -b experiment/002-recognition DEPET.git.bundle DEPET-dev
cd DEPET-dev
git log --all --oneline --decorate
git worktree add --detach ../DEPET-Genesis 3395fb5
```

The extra worktree is a non-destructive rollback reference. Run the Genesis version on a separate local origin. Keep the v0.1 JSON export before changing versions. The main branch holds only the original constitution and preregistration. No external remote is required.

## Next bounded run

From a clean clone of experiment/002-recognition, npm run next prepares a sibling DEPET-E003 worktree on experiment/003-social-diversity and commits its preregistration. It refuses to replace a directory. Add the proposed isolated change in that worktree, run npm run cycle there and inspect the comparison. The unchanged model must fail the new target. The runner never promotes a branch, invents a rating or starts a scheduled job. Future hypotheses and implementation still need an agent or engineer.

## Module map

| Area | File | Responsibility |
| --- | --- | --- |
| Behavior | src/engine.mjs | Fixed-step simulation, personality, affect, social memory, input, RNG and validation |
| Persistence | src/storage.mjs | Legacy reads, storage errors, conflicts, backup and confirmed restore |
| Visuals | src/visual.mjs, src/sea.mjs, src/stage.mjs | Seeded anatomy, seabed, motion and display-only overlap resolution |
| Interface | index.html, style.css, src/app.mjs | Pointer, keyboard, lifecycle, memory and file controls |
| Research | tools/evaluate.mjs, tools/distribution.mjs, tests | Matched comparison, exploratory social counts, regression and browser fixtures |
| Lab | tools/cycle.mjs, tools/next.mjs, lab | Bounded verification, branch setup, masked replay and the next plan |
| Evidence | docs, experiments | Historical decisions, frozen data, failed attempts, Android path and roadmap |
