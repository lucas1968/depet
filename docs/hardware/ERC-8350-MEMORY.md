# DEPET × ERC-8350 · Local Memory → Verifiable Commitments

> ERC-8350: **Agent Memory State Registry** — "Authorized commitments to private agent memory state transitions"
> (Authors: Everest An, XiaoHai, Luo (@lucas1968), Eric; requires EIP-712, EIP-1271, EIP-7702.)

DEPET's design principle is **memory stays beside you** — remember the rhythm, you may forget the place.
This tool maps the board's private local journal into ERC-8350 commitments **without putting any raw
memory on-chain**: the chain would only see fixed-width hashes, while the witness stays in `E:\depet\memory\`.

Tool: `E:\depet\host\depet_memory.py` (offline; no network calls; no keys stored).

---

## 1. Mapping

| ERC-8350 field | DEPET value |
|---|---|
| `spaceId` | `keccak256(canonical({"kind":"depet.space.v1","seed16":…,"nonce":<random>}))` — an **ephemeral namespace**, *not* the device identity |
| `sequence` | `1, 2, 3, …` strictly increasing, starting at 1 |
| `prevStateRoot` | previous state root (zero for the first transition) |
| `deltaCommitment` | `keccak256(salt(32B) ‖ canonical_json(privateDeltaPayload))` — non-zero |
| `provenanceCommitment` | `keccak256(canonical_json({board, fw, lifeSec, entriesDigest}))` |
| `profileId` | `keccak256("depet-private-witness-v1")` — the off-chain interpretation profile (salted hash of journal delta) |
| `locatorCommitment` | `0x00…00` (absent — no pointer to private storage) |

`privateDeltaPayload` is the witness (never submitted):

```json
{
  "v": 1, "kind": "depet.journal.delta",
  "device": "uno-r4-wifi/Hotaru", "fw": "0.1.0", "lifeSec": 575,
  "soul": {"bond": 0, "temperament": {"curiosity": 0.71, "shyness": 0.57,
           "affection": 0.61, "energy": 0.5}, "seed": 32925},
  "counts": {"touches": 2, "pets": 1, "startles": 2, "sleeps": 0},
  "entries": [{"atSec": 588, "kind": "rhythm", "side": 0, "strength": 0.7}, …]
}
```

### Identifiers (per ERC-8350 §Experience Delta v1)

```
EXPERIENCE_DELTA_TYPE =
  "ExperienceDelta(bytes32 spaceId,uint64 sequence,bytes32 prevStateRoot,bytes32 deltaCommitment,bytes32 provenanceCommitment,bytes32 profileId,bytes32 locatorCommitment)"

transitionId  = keccak256(abi.encode(keccak256(bytes(EXPERIENCE_DELTA_TYPE)),
                    spaceId, sequence, prevStateRoot, deltaCommitment,
                    provenanceCommitment, profileId, locatorCommitment))

MEMORY_STATE_TYPE = "MemoryState(bytes32 prevStateRoot,bytes32 transitionId)"

nextStateRoot = keccak256(abi.encode(keccak256(bytes(MEMORY_STATE_TYPE)), prevStateRoot, transitionId))
```

`--domain '{"name":"…","version":"1","chainId":1,"verifyingContract":"0x…"}'` additionally prints the
EIP-712 digest (`keccak256(0x1901 ‖ domainSeparator ‖ structHash)`) once the deployed registry's domain is known.
The tool never signs or sends anything.

### EIP-712 typed data (ready for `eth_signTypedData_v4`)

`eip712` emits the full EIP-712 JSON (`types`, `primaryType: "ExperienceDelta"`, `domain`, `message`) for a
stored transition, so a wallet can sign it without any conversion:

```powershell
python E:\depet\host\depet_memory.py eip712 --sequence 2 --chain-id 11155111 `
  --contract 0x<Registry> --name "…" --version "1" --out E:\depet\memory\eip712-0002.json
```

- `structHash` of the typed data equals `transitionId`; `hashStruct(ExperienceDelta)` is computed with the same
  `EXPERIENCE_DELTA_TYPE` string above.
- Cross-checked with `eth-account 0.14.0`: `encode_typed_data(full_message=…)` gives the identical domain
  separator, identical struct hash, and the identical full digest
  (`0x2c22b06a…2eaa` for sequence 2 with the preview domain, chain 11155111, contract `0x1111…1111`);
  signing and recovering with a test key round-trips correctly.
- `--name` / `--version` / `--chain-id` / `--contract` are a **preview domain** until the deployed registry's own
  EIP-712 domain is known — replace them with the registry contract's values before broadcasting.

---

## 2. Usage

```powershell
# 1) create a local space (reads seed/name from the board over USB; writes E:\depet\memory\space.json)
python E:\depet\host\depet_memory.py --port COM3 init

# 2) preview the next ExperienceDelta from new journal entries (dry-run, nothing written)
python E:\depet\host\depet_memory.py --port COM3 snapshot

# 3) commit locally: writes witness/0001.json + appends transitions.jsonl, advances the local head
python E:\depet\host\depet_memory.py --port COM3 snapshot --apply

# 4) verify the whole chain locally (sequence, prevStateRoot, transitionId, nextStateRoot,
#    and deltaCommitment against the private witness)
python E:\depet\host\depet_memory.py verify

# 5) show space status
python E:\depet\host\depet_memory.py show

# 6) selective disclosure: evidence pack with private witness for one chosen auditor
python E:\depet\host\depet_memory.py export --sequence 1 --out E:\depet\memory\evidence-0001.json

# 7) EIP-712 typed data for a wallet (eth_signTypedData_v4), once the registry domain is known
python E:\depet\host\depet_memory.py eip712 --sequence 2 --chain-id 11155111 --contract 0x<Registry>

# 8) meaningful forgetting: delete local private witnesses (commitments already exported remain opaque)
python E:\depet\host\depet_memory.py forget --yes
```

Real run on the UNO R4 WiFi (2026-12-27):

```
sequence 1: new entries 16, soulChanged true
  deltaCommitment 0xac188a2f…36a2
  transitionId    0xe14a1cf1…157e
  nextStateRoot   0xffd92247…0933
sequence 2: new entries 3 (rhythm / happy / remember)
  transitionId    0x31e21df3…f3e0
  nextStateRoot   0x78781262…81b1
verify: 2 transitions, 2 witness(es) checked -> OK
```

Files (all local): `space.json`, `transitions.jsonl`, `witness/0001.json`, `witness/0002.json`.

---

## 3. Privacy properties (what this prototype actually does)

- **Implemented:** raw journal entries (kind/side/strength/ageSec), bond and temperament exist only in the board's
  EEPROM and in the host's local `witness/` files. The exported `ExperienceDelta` contains only hashes.
- **Selective disclosure:** `export` reveals salt + payload for a chosen sequence; anyone can check
  `keccak256(salt ‖ canonical(payload)) == deltaCommitment`, the transition ID and the state root.
- **Forgetting:** `forget` deletes local witness files (and the board's `forget` clears its journal, rhythm memories
  and bond). Per ERC-8350, **deletion attestations are out of scope** — opaque commitments already published to a
  registry cannot be erased by deleting local data; start a fresh space (`init --force`) afterwards.
- **What is NOT proven (explicit boundary from ERC-8350):** that the private witness is available or true, that the
  agent actually used the memory for a decision, or who the agent is (that is ERC-8004's job). The registry only makes
  the declared memory history tamper-evident and attributable to its authorizer.
- **No chain submission in this tool:** it prepares `ExperienceDelta`, `transitionId`, `nextStateRoot` and (optional)
  EIP-712 digest. Submitting to a deployed registry (authorizer signature, gas, EIP-1271/7702) is a deliberate next
  integration step once the registry address/domain and the owner's wallet are configured.
