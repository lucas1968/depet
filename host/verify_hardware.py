#!/usr/bin/env python3
# -*- coding: utf-8 -*-
r"""Real-hardware verification for DEPET uno-r4-genesis on an Arduino UNO R4 WiFi.

Runs a timed scripted session over USB serial, records the raw JSONL transcript,
captures real 12x8 frame data from the board, and writes a summary + ASCII frames.

Usage:
    python E:\depet\host\verify_hardware.py --port COM3 ^
        --log E:\depet\experiments\hardware-001.jsonl ^
        --summary E:\depet\experiments\hardware-001-summary.json ^
        --frames-out E:\depet\experiments\hardware-001-frames.txt
"""
import argparse
import json
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from depet_bridge import Bridge, decode_frame  # noqa: E402

AP = argparse.ArgumentParser()
AP.add_argument("--port", default="COM3")
AP.add_argument("--log", default=r"E:\depet\experiments\hardware-001.jsonl")
AP.add_argument("--summary", default=r"E:\depet\experiments\hardware-001-summary.json")
AP.add_argument("--frames-out", default=r"E:\depet\experiments\hardware-001-frames.txt")
ARGS = AP.parse_args()


class Harness:
    def __init__(self, port, log_path):
        self.all = []
        self.b = Bridge(port, log_path=log_path, show_states=False, show_events=False,
                        show_frames=False, quiet=True)
        self.b.on_message = self.all.append
        self.frames = []

    def open(self):
        self.b.open()

    def close(self):
        self.b.close()

    def send(self, obj):
        self.b.send(obj)

    def wait(self, sec):
        t0 = time.time()
        while time.time() - t0 < sec:
            self.b.read_available()
            time.sleep(0.008)

    def mark(self):
        return len(self.all)

    def since(self, i):
        return self.all[i:]

    @staticmethod
    def events(msgs):
        return [m for m in msgs if m.get("type") == "event" and m.get("name") != "action"]

    @staticmethod
    def actions(msgs):
        return [m.get("action") for m in msgs if m.get("type") == "event" and m.get("name") == "action"]

    @staticmethod
    def states(msgs):
        return [m for m in msgs if m.get("type") == "state"]

    def first_state(self, msgs, action=None, **attrs):
        for m in msgs:
            if m.get("type") != "state":
                continue
            if action is not None and m.get("action") != action:
                continue
            ok = True
            for k, v in attrs.items():
                if abs(m.get(k, -9) - v) > 1e-6:
                    ok = False
                    break
            if ok:
                return m
        return None

    def grab_frame(self, label, msgs, action=None):
        st = self.first_state(msgs, action=action) if action else self.first_state(msgs)
        if st is None:
            for m in reversed(msgs):
                if m.get("type") == "state":
                    st = m
                    break
        if st and "frame" in st:
            rows = decode_frame(st["frame"])
            if rows:
                self.frames.append((label, st.get("action"), st.get("emotion"), rows))
                return st
        return st

    @staticmethod
    def names(msgs):
        return [m.get("name") for m in Harness.events(msgs)]


def ascii_frame(rows):
    lines = ["+------------+"]
    for r in rows:
        lines.append("|" + r + "|")
    lines.append("+------------+")
    return "\n".join(lines)


h = Harness(ARGS.port, ARGS.log)
if os.path.exists(ARGS.log):
    os.remove(ARGS.log)

summary = {"port": ARGS.port, "started_at": time.strftime("%Y-%m-%d %H:%M:%S"), "phases": {}}
h.open()

# ---- boot / identity -------------------------------------------------------
m0 = h.mark()
h.send({"cmd": "hello"})
h.send({"cmd": "diag"})
h.send({"cmd": "ping", "id": 1})
h.wait(1.0)
msgs = h.since(m0)
hello = next((m for m in msgs if m.get("type") == "hello"), None)
diag = next((m for m in msgs if m.get("type") == "diag"), None)
pong = next((m for m in msgs if m.get("type") == "pong"), None)
summary["identity"] = {"hello": hello, "diag": diag, "pong": pong}
print("[identity]", hello)
print("[diag]", diag)
print("[pong]", pong)

# ---- A: autonomous behaviour with frame stream ------------------------------
h.send({"cmd": "telemetry", "interval_ms": 400, "frames": True})
m0 = h.mark()
h.wait(14.0)
msgs = h.since(m0)
sts = h.states(msgs)
a_actions = sorted(set(s.get("action") for s in sts))
a_shapes = sorted(set(s.get("shape") for s in sts))
a_eyes = sorted(set(s.get("eye") for s in sts))
a_emotions = sorted(set(s.get("emotion") for s in sts))
h.grab_frame("autonomous (real board frame)", msgs)
summary["phases"]["A_autonomous_14s"] = {
    "state_samples": len(sts), "actions_seen": a_actions, "shapes_seen": a_shapes,
    "eyes_seen": a_eyes, "emotions_seen": a_emotions, "events": sorted(set(h.names(msgs))),
    "energy_start": sts[0].get("energy") if sts else None, "energy_end": sts[-1].get("energy") if sts else None,
    "breath_range": [min(s.get("breath", 0) for s in sts), max(s.get("breath", 0) for s in sts)] if sts else None,
    "sample_memory": sts[-1].get("memory") if sts else None,
}
print("[A autonomous] actions=", a_actions, "shapes=", a_shapes, "eyes=", a_eyes, "events=", sorted(set(h.names(msgs))))

# ---- B: gentle pet hold -> happy -> release -> remember --------------------
m0 = h.mark()
h.send({"cmd": "pet", "strength": 0.75, "hold_ms": 1400})
h.wait(8.0)
msgs = h.since(m0)
ev = h.names(msgs)
act = h.actions(msgs)
h.grab_frame("petting / content (real board frame)", msgs, action="happy")
h.grab_frame("after release / remember (real board frame)", msgs, action="remember")
summary["phases"]["B_gentle_pet"] = {"events": ev, "actions": act, "intimacy_after": h.states(msgs)[-1].get("intimacy") if h.states(msgs) else None}
print("[B pet] events=", ev, "actions=", act)

# ---- C: hard knock -> startle ----------------------------------------------
h.wait(1.0)
m0 = h.mark()
h.send({"cmd": "knock", "strength": 0.85})
h.wait(3.2)
msgs = h.since(m0)
ev = h.names(msgs)
act = h.actions(msgs)
h.grab_frame("startled (real board frame)", msgs, action="startle")
summary["phases"]["C_knock_0.85"] = {"events": ev, "actions": act}
print("[C knock] events=", ev, "actions=", act)

# ---- D: long hold -> shy ----------------------------------------------------
h.wait(1.5)
m0 = h.mark()
h.send({"cmd": "touch", "down": True, "side": "love", "strength": 0.75})
h.wait(6.0)
msgs = h.since(m0)
h.grab_frame("over-petted / shy (real board frame)", msgs, action="shy")
mark2 = h.mark()
h.send({"cmd": "touch", "down": False})
h.wait(2.6)
msgs2 = h.since(mark2)
summary["phases"]["D_long_hold_shy"] = {
    "events": h.names(msgs + msgs2), "actions": h.actions(msgs + msgs2),
    "shy_seen": any(s.get("action") == "shy" for s in h.states(msgs)),
}
print("[D long hold] events=", h.names(msgs + msgs2), "actions=", h.actions(msgs + msgs2))

# ---- E: nap -> sleep -> wake -> waking --------------------------------------
h.wait(1.0)
m0 = h.mark()
h.send({"cmd": "nap"})
h.wait(5.5)
msgs = h.since(m0)
h.grab_frame("sleep (real board frame)", msgs, action="sleep")
mark2 = h.mark()
h.send({"cmd": "wake"})
h.wait(4.0)
msgs2 = h.since(mark2)
ev = h.names(msgs + msgs2)
act = h.actions(msgs + msgs2)
h.grab_frame("waking / stretch (real board frame)", msgs2, action="waking")
summary["phases"]["E_nap_wake"] = {"events": ev, "actions": act,
                                   "sleep_seen": any(s.get("action") == "sleep" for s in h.states(msgs)),
                                   "wake_seen": any(s.get("action") == "waking" for s in h.states(msgs2))}
print("[E nap/wake] events=", ev, "actions=", act)

# ---- F: simulated distance approach -> startle ------------------------------
h.wait(2.0)
m0 = h.mark()
h.send({"cmd": "distance", "cm": 30})
h.wait(0.3)
h.send({"cmd": "distance", "cm": 12})
h.wait(2.4)
msgs = h.since(m0)
summary["phases"]["F_distance_approach"] = {"events": h.names(msgs), "actions": h.actions(msgs)}
print("[F distance] events=", h.names(msgs), "actions=", h.actions(msgs))

# ---- G: light shadow -> startle / notice ------------------------------------
h.wait(2.0)
m0 = h.mark()
h.send({"cmd": "bright"})
h.wait(0.8)
h.send({"cmd": "dark"})
h.wait(2.4)
msgs = h.since(m0)
summary["phases"]["G_light_shadow"] = {"events": h.names(msgs), "actions": h.actions(msgs)}
print("[G light] events=", h.names(msgs), "actions=", h.actions(msgs))

# ---- H: low energy -> natural yawn -> sleep --------------------------------
h.wait(1.5)
m0 = h.mark()
h.send({"cmd": "set", "energy": 0.22})
h.wait(11.0)
msgs = h.since(m0)
summary["phases"]["H_low_energy"] = {"events": h.names(msgs), "actions": h.actions(msgs),
                                     "sleep_seen": any(s.get("action") == "sleep" for s in h.states(msgs))}
print("[H low energy] events=", h.names(msgs), "actions=", h.actions(msgs))
h.send({"cmd": "wake"})
h.wait(3.5)

# ---- I: explicit frame + state + diag ---------------------------------------
m0 = h.mark()
h.send({"cmd": "frame"})
h.send({"cmd": "state"})
h.send({"cmd": "diag"})
h.wait(0.8)
msgs = h.since(m0)
frame_msg = next((m for m in msgs if m.get("type") == "frame"), None)
if frame_msg:
    rows = decode_frame(frame_msg.get("fb", ""))
    if rows:
        h.frames.append(("on-demand frame (real board)", "frame", "-", rows))
summary["phases"]["I_on_demand"] = {"types": [m.get("type") for m in msgs], "frame_received": frame_msg is not None}
print("[I on-demand] types=", [m.get("type") for m in msgs])

# ---- telemetry back to normal + forget? (keep bond memory) ------------------
h.send({"cmd": "telemetry", "interval_ms": 1000, "frames": False})
h.wait(0.4)
h.send({"cmd": "hello"})
h.wait(0.6)
hello2 = next((m for m in reversed(h.all) if m.get("type") == "hello"), None)
summary["hello_after"] = hello2
summary["bridge_stats"] = h.b.stats
summary["finished_at"] = time.strftime("%Y-%m-%d %H:%M:%S")
h.close()

with open(ARGS.summary, "w", encoding="utf-8") as f:
    json.dump(summary, f, ensure_ascii=False, indent=2)

with open(ARGS.frames_out, "w", encoding="utf-8") as f:
    f.write("DEPET · uno-r4-genesis — real hardware frame captures (decoded from USB serial frame hex)\n")
    f.write("Each bit comes from the board's actual renderer; format: 12 cols x 8 rows, '#' = LED on.\n\n")
    for label, action, emotion, rows in h.frames:
        f.write(f"### {label}  [action={action} emotion={emotion}]\n")
        f.write(ascii_frame(rows) + "\n\n")

print("\n=== SUMMARY ===")
print(json.dumps(summary["phases"], ensure_ascii=False, indent=2)[:4000])
print("summary  ->", ARGS.summary)
print("frames   ->", ARGS.frames_out)
print("transcript ->", ARGS.log)
