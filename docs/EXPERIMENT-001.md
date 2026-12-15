# Experiment 001 — Genesis
Status: pre-registered

## Hypotheses
A: deterministic drives + personality + weighted action selection can sustain autonomous differentiated behavior without cloud inference. B: scripted animation alone is cheaper but lacks persistent causal state. C: LLM-driven behavior may be expressive but introduces latency, cost, and offline risk. Select A for v0.1; B and C are not implemented or measured here.

## Acceptance criteria (before implementation)
- Same seed and inputs yield identical complete snapshots.
- A lone creature performs at least three distinct actions in 240 ticks without touch.
- Affectionate versus solitary personality produces measurably different social behavior in a controlled 240-tick run.
- Touch changes affect and creates a remembered event; no chat interface.
- Nearby agents can exchange a bounded encounter and form reciprocal relationship state; distant agents cannot.
- Save/restore round trip preserves identity, RNG, relationships and memory; continued simulation matches uninterrupted run.
- State values stay bounded and memory capped over 10,000 ticks.
- Malformed local saves are rejected rather than silently overwritten.
- Procedural silhouette data varies with species and seed; UI loads with no network dependencies.

Non-gates: aesthetic quality, real-world attachment, Android performance, actual BLE interoperability and commercial viability need independent evaluation; do not claim proven.
