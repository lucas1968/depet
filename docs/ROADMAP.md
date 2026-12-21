# Lab 002 · Research questions and possible follow-ups

> This is the notebook for one line of experiments. For the wider product vision, start with [DEPET](../README.md). New contributions can explore an entirely different question, medium or implementation.

| Order | Open question | Evidence needed | Status |
| --- | --- | --- | --- |
| 001 | Can autonomous life run deterministically? | Replay, state and nine engine tests | Archived Genesis |
| 002 | Can one gesture last long enough to read? | Paired switching rates, active time, contacts and mobile review | Technical prototype retained for review |
| 003 | Does familiarity reduce the diversity of repeat encounters? | Isolate one parameter family, preserve 002 gates, repeat on fresh seeds | Proposed in lab/plan-003.md |
| 004 | Do people read the pet's intent from its motion? | Independently administered, counterbalanced motion study with no interface captions | Pending human evaluation |
| 005 | Can one local identity survive process death without a cloud account? | Android state parity, cold starts, energy and latency traces | Plan only |
| 006 | Can two pets recognize each other privately? | Opt-in two-device discovery and reunion, then a third device for relay tests | No radio implementation |

## Reproducing this series

The original [CONSTITUTION.md](../CONSTITUTION.md) is a frozen input to this study. Its implementation choices apply to this series. For independent explorations, see [Contributing](../CONTRIBUTING.md). Favor a single measurable change. Run npm run next from a clean 002 Git clone to prepare the 003 worktree, including the frozen plan commit. The next engine change belongs there. npm run cycle retains technical output under a new .local/runs directory even for a failed comparison. Preserve selected evidence with a new result note before advancing. No background job or external publication is implied.

## Limits of this experiment runner

One candidate per run, no external service, 60 seconds per subprocess and 120 seconds total for the automatic verification runner. No self-modifying code or threshold tuning. Keep a failed branch inspectable. An independent reviewer can replay both models offline. Obtain approval before any external distribution, production use, purchase, destructive operation or use of private data.
