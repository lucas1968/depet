#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""DEPET local private memory -> ERC-8350 "Agent Memory State Registry" commitments.

Raw memory (journal entries, bond, temperament) stays in a local private witness file.
Only fixed-width commitments are exported:

    ExperienceDelta {
        bytes32 spaceId;
        uint64  sequence;
        bytes32 prevStateRoot;
        bytes32 deltaCommitment;
        bytes32 provenanceCommitment;
        bytes32 profileId;
        bytes32 locatorCommitment;
    }

    transitionId  = keccak256(abi.encode(keccak256(EXPERIENCE_DELTA_TYPE), ...fields))
    nextStateRoot = keccak256(abi.encode(keccak256(MEMORY_STATE_TYPE), prevStateRoot, transitionId))

No network calls, no private keys are stored. Use --apply to advance the local head and
append to transitions.jsonl; the actual registry submission is left to your wallet/registry tool.

Usage:
    python depet_memory.py --port COM3 init
    python depet_memory.py --port COM3 snapshot              # dry-run preview
    python depet_memory.py --port COM3 snapshot --apply      # commit locally (no chain tx)
    python depet_memory.py show
    python depet_memory.py verify
    python depet_memory.py export --sequence 1
    python depet_memory.py eip712 --sequence 1 --chain-id 11155111 --contract 0xRegistry...
    python depet_memory.py forget --yes
"""
import argparse
import datetime
import hashlib
import json
import os
import secrets
import sys

from Crypto.Hash import keccak as _keccak

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from depet_bridge import Bridge  # noqa: E402

ZERO32 = "0x" + "00" * 32
EXPERIENCE_DELTA_TYPE = (
    "ExperienceDelta(bytes32 spaceId,uint64 sequence,bytes32 prevStateRoot,bytes32 deltaCommitment,"
    "bytes32 provenanceCommitment,bytes32 profileId,bytes32 locatorCommitment)"
)
MEMORY_STATE_TYPE = "MemoryState(bytes32 prevStateRoot,bytes32 transitionId)"
DEFAULT_DIR = r"E:\depet\memory"


def keccak256(data: bytes) -> bytes:
    k = _keccak.new(digest_bits=256)
    k.update(data)
    return k.digest()


def khex(data: bytes) -> str:
    return "0x" + keccak256(data).hex()


def b32(hexstr: str) -> bytes:
    h = hexstr.lower()
    if h.startswith("0x"):
        h = h[2:]
    if len(h) != 64:
        raise ValueError("expected 32-byte hex: " + hexstr[:20])
    return bytes.fromhex(h)


def word_uint(v: int) -> bytes:
    return int(v).to_bytes(32, "big")


def word_addr(addr: str) -> bytes:
    h = addr.lower()
    if h.startswith("0x"):
        h = h[2:]
    h = h.rjust(64, "0")
    return bytes.fromhex(h)


def canonical(obj) -> bytes:
    return json.dumps(obj, sort_keys=True, separators=(",", ":"), ensure_ascii=False).encode("utf-8")


def type_hash(type_str: str) -> bytes:
    return keccak256(type_str.encode("utf-8"))


def experience_delta_type_hash() -> bytes:
    return type_hash(EXPERIENCE_DELTA_TYPE)


def memory_state_type_hash() -> bytes:
    return type_hash(MEMORY_STATE_TYPE)


def transition_id(delta: dict) -> str:
    buf = b"".join(
        [
            experience_delta_type_hash(),
            b32(delta["spaceId"]),
            word_uint(int(delta["sequence"])),
            b32(delta["prevStateRoot"]),
            b32(delta["deltaCommitment"]),
            b32(delta["provenanceCommitment"]),
            b32(delta["profileId"]),
            b32(delta["locatorCommitment"]),
        ]
    )
    return "0x" + keccak256(buf).hex()


def next_state_root(prev_root: str, tid: str) -> str:
    buf = memory_state_type_hash() + b32(prev_root) + b32(tid)
    return "0x" + keccak256(buf).hex()


def eip712_digest(delta: dict, domain: dict) -> str:
    name = str(domain.get("name", ""))
    version = str(domain.get("version", ""))
    chain_id = int(domain.get("chainId", 1))
    contract = str(domain.get("verifyingContract", ZERO32))
    dom_sep = keccak256(
        type_hash("EIP712Domain(string name,string version,uint256 chainId,address verifyingContract)")
        + keccak256(name.encode())
        + keccak256(version.encode())
        + word_uint(chain_id)
        + word_addr(contract)
    )
    struct_hash = b32(transition_id(delta))
    return "0x" + keccak256(b"\x19\x01" + dom_sep + struct_hash).hex()


def typed_data_for(delta: dict, domain: dict) -> dict:
    return {
        "types": {
            "EIP712Domain": [
                {"name": "name", "type": "string"},
                {"name": "version", "type": "string"},
                {"name": "chainId", "type": "uint256"},
                {"name": "verifyingContract", "type": "address"},
            ],
            "ExperienceDelta": [
                {"name": "spaceId", "type": "bytes32"},
                {"name": "sequence", "type": "uint64"},
                {"name": "prevStateRoot", "type": "bytes32"},
                {"name": "deltaCommitment", "type": "bytes32"},
                {"name": "provenanceCommitment", "type": "bytes32"},
                {"name": "profileId", "type": "bytes32"},
                {"name": "locatorCommitment", "type": "bytes32"},
            ],
        },
        "primaryType": "ExperienceDelta",
        "domain": {
            "name": str(domain.get("name", "")),
            "version": str(domain.get("version", "")),
            "chainId": int(domain.get("chainId", 1)),
            "verifyingContract": str(domain.get("verifyingContract", ZERO32)),
        },
        "message": {
            "spaceId": delta["spaceId"],
            "sequence": int(delta["sequence"]),
            "prevStateRoot": delta["prevStateRoot"],
            "deltaCommitment": delta["deltaCommitment"],
            "provenanceCommitment": delta["provenanceCommitment"],
            "profileId": delta["profileId"],
            "locatorCommitment": delta["locatorCommitment"],
        },
    }


def norm_address(addr: str) -> str:
    h = str(addr).lower()
    if h.startswith("0x"):
        h = h[2:]
    if len(h) != 40 or any(c not in "0123456789abcdef" for c in h):
        raise SystemExit("--contract must be a 20-byte hex address (0x + 40 hex chars)")
    return "0x" + h


class Store:
    def __init__(self, directory):
        self.dir = directory
        self.space_path = os.path.join(directory, "space.json")
        self.trans_path = os.path.join(directory, "transitions.jsonl")
        self.witness_dir = os.path.join(directory, "witness")
        os.makedirs(self.witness_dir, exist_ok=True)

    def load_space(self):
        if not os.path.exists(self.space_path):
            raise SystemExit(f"no space yet at {self.space_path}; run `init` first")
        with open(self.space_path, "r", encoding="utf-8") as f:
            return json.load(f)

    def save_space(self, space):
        with open(self.space_path, "w", encoding="utf-8") as f:
            json.dump(space, f, ensure_ascii=False, indent=2)

    def transitions(self):
        if not os.path.exists(self.trans_path):
            return []
        out = []
        with open(self.trans_path, "r", encoding="utf-8") as f:
            for line in f:
                line = line.strip()
                if line:
                    out.append(json.loads(line))
        return out

    def append_transition(self, rec):
        with open(self.trans_path, "a", encoding="utf-8") as f:
            f.write(json.dumps(rec, ensure_ascii=False) + "\n")


def pull_board(port, log_path=None):
    import contextlib
    import io
    import time

    msgs = []
    b = Bridge(port, log_path=log_path, show_states=False, show_events=False, quiet=True)
    b.on_message = msgs.append
    with contextlib.redirect_stdout(io.StringIO()):
        b.open()
        b.send({"cmd": "hello"})
        b.send({"cmd": "diary"})
        b.send({"cmd": "diag"})
        t0 = time.time()
        while time.time() - t0 < 2.2:
            b.read_available()
            time.sleep(0.01)
        b.close()
    hello = next((m for m in msgs if m.get("type") == "hello"), None)
    diary = next((m for m in msgs if m.get("type") == "diary"), None)
    diag = next((m for m in msgs if m.get("type") == "diag"), None)
    if not hello or not diary:
        raise SystemExit("could not read hello/diary from the board")
    return hello, diary, diag


def cmd_init(args):
    store = Store(args.dir)
    if os.path.exists(store.space_path) and not args.force:
        raise SystemExit(f"space already exists at {store.space_path} (use --force to re-init)")
    if args.port:
        try:
            hello, _, _ = pull_board(args.port)
            seed = int((hello.get("soul") or {}).get("seed", 0))
            name = hello.get("name", "Hotaru")
            fw = hello.get("fw", "?")
        except SystemExit:
            raise
        except Exception as exc:
            print("warning: board not read:", exc)
            seed, name, fw = 0, "Hotaru", "?"
    else:
        seed, name, fw = 0, "Hotaru", "?"
    nonce = secrets.token_hex(16)
    space_id = khex(canonical({"kind": "depet.space.v1", "seed16": seed, "nonce": nonce}))
    profile_id = khex(b"depet-private-witness-v1")
    space = {
        "version": 1,
        "name": name,
        "fw": fw,
        "seed16": seed,
        "spaceId": space_id,
        "profileId": profile_id,
        "sequence": 0,
        "stateRoot": ZERO32,
        "committedKeys": [],
        "createdAt": datetime.datetime.now().isoformat(timespec="seconds"),
    }
    store.save_space(space)
    print("space initialised")
    print("  name     :", name)
    print("  spaceId  :", space_id)
    print("  profileId:", profile_id)
    print("  dir      :", store.dir)
    print("  (spaceId is an ephemeral namespace, not the device identity)")


def build_delta_from_board(args, space, hello, diary):
    entries_raw = diary.get("entries", [])
    life_sec = int(diary.get("lifeSec", 0))
    committed = set(space.get("committedKeys", []))
    new_entries = []
    new_keys = []
    for e in entries_raw:
        at_sec = life_sec - int(e.get("ageSec", 0))
        key = f"{at_sec}|{e.get('kind')}|{e.get('side')}|{e.get('strength')}"
        if key in committed:
            continue
        committed.add(key)
        new_keys.append(key)
        new_entries.append(
            {
                "atSec": at_sec,
                "kind": e.get("kind"),
                "side": e.get("side"),
                "strength": e.get("strength"),
            }
        )
    new_entries.sort(key=lambda x: (x["atSec"], x["kind"]))
    soul = hello.get("soul") or {}
    soul_view = {
        "bond": soul.get("bond"),
        "temperament": soul.get("temperament"),
        "seed": soul.get("seed"),
    }
    soul_key = canonical(soul_view).decode("utf-8")
    soul_changed = soul_key != space.get("lastSoul")
    if not new_entries and not soul_changed:
        return None

    payload = {
        "v": 1,
        "kind": "depet.journal.delta",
        "device": f"{hello.get('board', 'uno-r4-wifi')}/{hello.get('name', 'Hotaru')}",
        "fw": hello.get("fw"),
        "lifeSec": life_sec,
        "soul": soul_view,
        "counts": diary.get("counts"),
        "entries": new_entries,
    }
    salt = secrets.token_bytes(32)
    delta_commitment = "0x" + keccak256(salt + canonical(payload)).hex()
    prov_payload = {
        "board": hello.get("board"),
        "fw": hello.get("fw"),
        "lifeSec": life_sec,
        "entriesDigest": khex(canonical(new_entries)),
    }
    provenance = khex(canonical(prov_payload))
    seq = int(space["sequence"]) + 1
    delta = {
        "spaceId": space["spaceId"],
        "sequence": seq,
        "prevStateRoot": space["stateRoot"],
        "deltaCommitment": delta_commitment,
        "provenanceCommitment": provenance,
        "profileId": space["profileId"],
        "locatorCommitment": ZERO32,
    }
    tid = transition_id(delta)
    root = next_state_root(space["stateRoot"], tid)
    witness = {
        "profile": "depet-private-witness-v1",
        "salt": "0x" + salt.hex(),
        "deltaPayload": payload,
        "note": "PRIVATE WITNESS — never submit this file or the salt on-chain. Share only for selective disclosure.",
    }
    return {
        "delta": delta,
        "transitionId": tid,
        "nextStateRoot": root,
        "witness": witness,
        "newKeys": new_keys,
        "soulKey": soul_key,
        "newEntries": new_entries,
        "soulChanged": soul_changed,
    }


def cmd_snapshot(args):
    store = Store(args.dir)
    space = store.load_space()
    hello, diary, diag = pull_board(args.port, log_path=args.log)
    built = build_delta_from_board(args, space, hello, diary)
    if built is None:
        print("nothing new since sequence", space["sequence"], "— no delta created")
        return
    delta = built["delta"]
    dom = json.loads(args.domain) if args.domain else None
    print("=== DEPET -> ERC-8350 ExperienceDelta (dry-run preview)" if not args.apply else "=== DEPET -> ERC-8350 ExperienceDelta (applied locally)")
    print(json.dumps(delta, indent=2))
    print("  transitionId  :", built["transitionId"])
    print("  nextStateRoot :", built["nextStateRoot"])
    print("  new entries   :", len(built["newEntries"]), "soulChanged:", built["soulChanged"])
    for e in built["newEntries"][:8]:
        print("     ", e)
    if dom:
        print("  eip712Digest  :", eip712_digest(delta, dom))
    if not args.apply:
        print("dry-run: nothing written. re-run with --apply to commit locally.")
        return
    seq = delta["sequence"]
    wpath = os.path.join(store.witness_dir, f"{seq:04d}.json")
    with open(wpath, "w", encoding="utf-8") as f:
        json.dump(built["witness"], f, ensure_ascii=False, indent=2)
    rec = {
        "sequence": seq,
        "time": datetime.datetime.now().isoformat(timespec="seconds"),
        "delta": delta,
        "transitionId": built["transitionId"],
        "nextStateRoot": built["nextStateRoot"],
        "witnessFile": os.path.relpath(wpath, store.dir).replace("\\", "/"),
        "applied": True,
    }
    store.append_transition(rec)
    space["sequence"] = seq
    space["stateRoot"] = built["nextStateRoot"]
    keys = list(space.get("committedKeys", [])) + built["newKeys"]
    space["committedKeys"] = keys[-400:]
    space["lastSoul"] = built["soulKey"]
    store.save_space(space)
    print("committed locally: sequence", seq, "stateRoot", built["nextStateRoot"][:18] + "…")
    print("witness (private):", wpath)
    print("transitions      :", store.trans_path)
    print("NOTE: no transaction was sent. Submit the ExperienceDelta + authorizer signature via your ERC-8350 registry tool.")


def cmd_show(args):
    store = Store(args.dir)
    space = store.load_space()
    trans = store.transitions()
    witnesses = [f for f in os.listdir(store.witness_dir) if f.endswith(".json")] if os.path.isdir(store.witness_dir) else []
    print("DEPET memory space")
    print("  name      :", space.get("name"), "| seeded:", space.get("seed16"))
    print("  spaceId   :", space.get("spaceId"))
    print("  profileId :", space.get("profileId"))
    print("  sequence  :", space.get("sequence"), "| transitions:", len(trans), "| private witnesses:", len(witnesses))
    print("  stateRoot :", space.get("stateRoot"))
    print("  dir       :", store.dir)
    if trans:
        r = trans[-1]
        print("  last      : seq", r.get("sequence"), r.get("time"), "tid", str(r.get("transitionId"))[:18] + "…")


def cmd_verify(args):
    store = Store(args.dir)
    trans = store.transitions()
    prev_root = ZERO32
    expect_seq = 1
    ok = True
    witness_checked = 0
    for r in trans:
        d = r["delta"]
        tid = transition_id(d)
        root = next_state_root(prev_root, tid)
        if int(d["sequence"]) != expect_seq:
            print("✗ sequence gap at", d["sequence"], "expected", expect_seq)
            ok = False
        if d["prevStateRoot"] != prev_root:
            print("✗ prevStateRoot mismatch at seq", d["sequence"])
            ok = False
        if tid != r["transitionId"]:
            print("✗ transitionId mismatch at seq", d["sequence"])
            ok = False
        if root != r["nextStateRoot"]:
            print("✗ nextStateRoot mismatch at seq", d["sequence"])
            ok = False
        wpath = os.path.join(store.dir, r.get("witnessFile", ""))
        if os.path.exists(wpath):
            with open(wpath, "r", encoding="utf-8") as f:
                w = json.load(f)
            salt = bytes.fromhex(w["salt"][2:])
            recomputed = "0x" + keccak256(salt + canonical(w["deltaPayload"])).hex()
            if recomputed != d["deltaCommitment"]:
                print("✗ deltaCommitment does not match private witness at seq", d["sequence"])
                ok = False
            else:
                witness_checked += 1
        prev_root = root
        expect_seq += 1
    print(f"verify: {len(trans)} transitions, {witness_checked} witness(es) checked ->", "OK" if ok else "FAILED")
    if ok and trans:
        print("head stateRoot:", prev_root)
    return 0 if ok else 1


def cmd_export(args):
    store = Store(args.dir)
    trans = store.transitions()
    rec = next((r for r in trans if int(r["sequence"]) == int(args.sequence)), None)
    if rec is None:
        raise SystemExit(f"no transition with sequence {args.sequence}")
    wpath = os.path.join(store.dir, rec.get("witnessFile", ""))
    if not os.path.exists(wpath):
        raise SystemExit("private witness for this sequence was forgotten/deleted")
    with open(wpath, "r", encoding="utf-8") as f:
        witness = json.load(f)
    pack = {
        "standard": "ERC-8350 Agent Memory State Registry (commitment only)",
        "delta": rec["delta"],
        "transitionId": rec["transitionId"],
        "nextStateRoot": rec["nextStateRoot"],
        "selectiveDisclosure": {
            "salt": witness["salt"],
            "deltaPayload": witness["deltaPayload"],
            "note": "Reveal this only to a chosen auditor; verify keccak256(salt || canonical(deltaPayload)) == deltaCommitment",
        },
        "verify": "recompute deltaCommitment, transitionId and nextStateRoot locally",
    }
    text = json.dumps(pack, ensure_ascii=False, indent=2)
    if args.out:
        with open(args.out, "w", encoding="utf-8") as f:
            f.write(text)
        print("evidence pack written:", args.out)
    else:
        print(text)


def cmd_eip712(args):
    store = Store(args.dir)
    trans = store.transitions()
    rec = next((r for r in trans if int(r["sequence"]) == int(args.sequence)), None)
    if rec is None:
        raise SystemExit(f"no transition with sequence {args.sequence}")
    domain = {
        "name": args.name,
        "version": args.version,
        "chainId": int(args.chain_id),
        "verifyingContract": norm_address(args.contract),
    }
    delta = rec["delta"]
    td = typed_data_for(delta, domain)
    text = json.dumps(td, ensure_ascii=False, indent=2)
    if args.out:
        with open(args.out, "w", encoding="utf-8") as f:
            f.write(text)
        print("eip-712 typed data written:", args.out)
    else:
        print(text)
    print("  structHash (transitionId):", rec["transitionId"])
    print("  eip-712 digest          :", eip712_digest(delta, domain))
    print("NOTE: sign with eth_signTypedData_v4 using the wallet that authorises the space;")
    print(f"      name/version/chainId/verifyingContract must match the deployed registry domain "
          f"(preview used: {domain['name']} {domain['version']} chain {domain['chainId']} @ {domain['verifyingContract']}).")


def cmd_forget(args):
    store = Store(args.dir)
    space = store.load_space()
    files = [f for f in os.listdir(store.witness_dir) if f.endswith(".json")] if os.path.isdir(store.witness_dir) else []
    print("this will permanently delete", len(files), "private witness file(s) in", store.witness_dir)
    print("commitments already exported/on-chain cannot be erased by this action.")
    if not args.yes:
        ans = input("type YES to forget local private memory: ").strip()
        if ans != "YES":
            print("aborted")
            return
    for f in files:
        os.remove(os.path.join(store.witness_dir, f))
    space["forgottenAt"] = datetime.datetime.now().isoformat(timespec="seconds")
    store.save_space(space)
    print("private witnesses deleted. transitions chain kept (opaque commitments only).")
    print("tip: run `init --force` to start a fresh memory space.")


def main():
    common = argparse.ArgumentParser(add_help=False)
    common.add_argument("--dir", default=argparse.SUPPRESS, help="local memory directory")
    common.add_argument("--port", default=argparse.SUPPRESS)
    common.add_argument("--log", default=argparse.SUPPRESS)
    common.add_argument("--domain", default=argparse.SUPPRESS, help="optional JSON EIP-712 domain to print digest")

    ap = argparse.ArgumentParser(description="DEPET local memory -> ERC-8350 commitments")
    ap.add_argument("--dir", default=DEFAULT_DIR, help="local memory directory (default E:\\depet\\memory)")
    ap.add_argument("--port", default="COM3")
    ap.add_argument("--log", default=None)
    ap.add_argument("--domain", default=None, help="optional JSON EIP-712 domain to print digest")
    sub = ap.add_subparsers(dest="cmd", required=True)

    p_init = sub.add_parser("init", parents=[common])
    p_init.add_argument("--force", action="store_true")
    p_snap = sub.add_parser("snapshot", parents=[common])
    p_snap.add_argument("--apply", action="store_true")
    sub.add_parser("show", parents=[common])
    sub.add_parser("verify", parents=[common])
    p_exp = sub.add_parser("export", parents=[common])
    p_exp.add_argument("--sequence", type=int, default=1)
    p_exp.add_argument("--out", default=None)
    p_712 = sub.add_parser("eip712", parents=[common])
    p_712.add_argument("--sequence", type=int, default=1)
    p_712.add_argument("--chain-id", type=int, default=1)
    p_712.add_argument("--contract", required=True)
    p_712.add_argument("--name", default="DEPET Memory")
    p_712.add_argument("--version", default="1")
    p_712.add_argument("--out", default=None)
    p_fgt = sub.add_parser("forget", parents=[common])
    p_fgt.add_argument("--yes", action="store_true")

    args = ap.parse_args()
    if args.cmd == "init":
        cmd_init(args)
    elif args.cmd == "snapshot":
        cmd_snapshot(args)
    elif args.cmd == "show":
        cmd_show(args)
    elif args.cmd == "verify":
        sys.exit(cmd_verify(args))
    elif args.cmd == "export":
        cmd_export(args)
    elif args.cmd == "eip712":
        cmd_eip712(args)
    elif args.cmd == "forget":
        cmd_forget(args)


if __name__ == "__main__":
    main()
