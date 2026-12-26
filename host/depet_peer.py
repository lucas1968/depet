#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""DEPET social peer — rhythm encounters (virtual peer or two-board relay).

Two modes:
  --virtual            a virtual peer meets the pet over and over. It taps a rhythm,
                       listens to how the pet answers (half a beat late), remembers
                       what worked, and comes back later to test recognition.
  --port-b COMx        relay between two physical DEPETs: what pet A taps is offered
                       to pet B, and B's answer goes back to A (consent / decline respected).

Privacy intent: peer ids are ephemeral random tokens per visit; only rhythm intervals are
shared — no names, locations, timestamps or persistent identifiers cross the link.

Examples:
  python depet_peer.py --port COM3 --virtual --visits 4 --gap 3
  python depet_peer.py --port COM3 --port-b COM4
"""
import argparse
import json
import os
import secrets
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from depet_bridge import Bridge  # noqa: E402


def fmt_iv(iv):
    return "·".join(str(int(x)) for x in iv)


class Peer:
    def __init__(self, port, log_path=None):
        self.msgs = []
        self.b = Bridge(port, log_path=log_path, show_states=False, show_events=False, quiet=True)
        self.b.on_message = self.msgs.append
        self.b.open()
        self._pump(1.2)
        self.b.send({"cmd": "hello"})
        self._pump(0.8)
        hello = next((m for m in self.msgs if m.get("type") == "hello"), None)
        self.name = (hello or {}).get("name", "Hotaru")

    def _pump(self, sec):
        t0 = time.time()
        while time.time() - t0 < sec:
            self.b.read_available()
            time.sleep(0.015)

    def tap(self, intervals, peer_id, strength=0.7):
        self.b.send({"cmd": "rhythm", "intervals": intervals, "strength": strength, "peer": peer_id})

    def collect_social(self, since, wait=4.2, peer_id=None):
        t0 = time.time()
        out = []
        while time.time() - t0 < wait:
            self.b.read_available()
            for m in self.msgs[since:]:
                if m.get("type") == "social" and (peer_id is None or m.get("peer") == peer_id):
                    if m not in out:
                        out.append(m)
            if any(m.get("gesture") in ("echo", "decline") for m in out):
                self._pump(0.4)
                out = [m for m in self.msgs[since:] if m.get("type") == "social" and (peer_id is None or m.get("peer") == peer_id)]
                break
            time.sleep(0.02)
        return out

    def close(self):
        self.b.close()


def run_virtual(args):
    peer = Peer(args.port, log_path=args.log)
    log_fp = None
    if args.log:
        os.makedirs(os.path.dirname(args.log), exist_ok=True)
        log_fp = open(args.log, "a", encoding="utf-8")

    pool = [
        [260, 520],
        [220, 440, 220],
        [300, 180, 420],
        [200, 200, 420],
    ]
    used = []
    print(f"virtual peer meets {peer.name} ({args.port}) — {args.visits} visit(s), {args.gap:.0f}s apart")

    for visit in range(1, args.visits + 1):
        # rhythm choice: revisit an old one on visit 3 & 5 to test recognition, else try something new
        if visit in (3, 5) and used:
            iv = used[(visit // 2 - 1) % len(used)]
            tag = "revisit"
        else:
            fresh = [p for p in pool if p not in used]
            iv = fresh[0] if fresh else pool[visit % len(pool)]
            used.append(iv)
            tag = "new"
        peer_id = "p-" + secrets.token_hex(3)  # ephemeral, not stored anywhere
        mark = len(peer.msgs)
        print(f"\n[visit {visit}] peer {peer_id} ({tag}) taps {fmt_iv(iv)}")
        peer.tap(iv, peer_id)
        social = peer.collect_social(mark, wait=4.5, peer_id=peer_id)
        heard = next((m for m in social if m.get("gesture") == "heard"), None)
        echo = next((m for m in social if m.get("gesture") == "echo"), None)
        rec = next((m for m in social if m.get("gesture") == "recognized"), None)
        dec = next((m for m in social if m.get("gesture") == "decline"), None)
        if heard:
            print(f"   {peer.name} hears it")
        if dec:
            print("   declined (consent is off) — the peer backs away quietly")
        elif echo:
            state = "recognized (familiar)" if rec else "new to it"
            print(f"   answers half a beat late: {echo.get('delayMs')} ms later, {state}")
    if log_fp:
        log_fp.close()
    peer.close()


def run_relay(args):
    a = Peer(args.port, log_path=args.log)
    b = Peer(args.port_b, log_path=args.log)
    print(f"relay: {a.name} ({args.port}) <-> {b.name} ({args.port_b})   Ctrl+C to stop")
    for p in (a, b):
        p.b.send({"cmd": "rhythm", "intervals": [280, 460], "strength": 0.6, "peer": "opening"})
    last_forward = {"A": 0.0, "B": 0.0}
    seen = {"A": 0, "B": 0}
    try:
        while True:
            now = time.time()
            for side, src, dst, dst_key in (("A", a, b, "B"), ("B", b, a, "A")):
                src.b.read_available()
                dst.b.read_available()
                new = src.msgs[seen[side]:]
                seen[side] = len(src.msgs)
                for m in new:
                    if m.get("type") != "social":
                        continue
                    if m.get("gesture") not in ("echo", "heard"):
                        continue
                    if m.get("peer") == "opening":
                        continue
                    # ignore the peer's own answer bouncing right back
                    if now - last_forward[dst_key] < 3.0:
                        continue
                    iv = m.get("intervals") or []
                    if not iv:
                        continue
                    if m.get("consent") is False:
                        continue
                    last_forward[dst_key] = now
                    print(f"[{time.strftime('%H:%M:%S')}] {side} {m.get('gesture')} {fmt_iv(iv)} -> forwarded to {dst_key}")
                    dst.tap(iv, "peer-" + side)
            time.sleep(0.02)
    except KeyboardInterrupt:
        pass
    finally:
        a.close()
        b.close()


def main():
    ap = argparse.ArgumentParser(description="DEPET social peer (virtual or two-board relay)")
    ap.add_argument("--port", default="COM3")
    ap.add_argument("--port-b", default=None)
    ap.add_argument("--virtual", action="store_true")
    ap.add_argument("--visits", type=int, default=4)
    ap.add_argument("--gap", type=float, default=4.0)
    ap.add_argument("--log", default=r"E:\depet\memory\social_log.jsonl")
    args = ap.parse_args()
    if args.port_b:
        run_relay(args)
    else:
        run_virtual(args)


if __name__ == "__main__":
    main()
