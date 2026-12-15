# DEPET / Genesis v0.1
An offline-first artificial-life research prototype. Not a chatbot.

## Start locally
Requires Node.js 20+ and Python 3; no npm dependencies or external APIs.

```sh
npm test
npm run simulate -- 42 240
npm run serve
```
Open http://127.0.0.1:8000 in your browser. The habitat contains 12 seeded organisms; touch one to select it and interact. Pause, inspect its affect, energy, personality and memory, or export a JSON snapshot. Browser localStorage persists the world for that browser origin; private browsing, storage clearing or file URLs may affect persistence. There is no import UI, background service or real radio transport. Avoid opening multiple live tabs on the same origin (last writer wins). Time is abstract and freezes when the application is closed; no offline catch-up yet.

## Repository
- `CONSTITUTION.md` — founder constraints.
- `src/engine.mjs` — deterministic world, personality, behavior, bounded memory, relationships, snapshot validation.
- `src/visual.mjs` — 12 procedural pixel silhouettes and seed textures.
- `src/app.mjs` — browser habitat and local persistence.
- `src/simulate.mjs` — reproducible headless simulation.
- `tests/engine.test.mjs` — acceptance tests.
- `tests/browser_smoke.py` — optional Playwright/Chromium smoke test; paths and Chromium executable may require adaptation.
- `experiments/` — raw outputs including unsuccessful browser verification.
- `docs/` — preregistration, results, Android plan and next iteration.

## Git
The supplied Git bundle retains the preregistered main branch and experiment/001-genesis branch. Clone the bundle locally and check out the experiment branch. No remote push, merge or external publication has been authorized.
