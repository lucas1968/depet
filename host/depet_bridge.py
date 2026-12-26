#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""DEPET USB serial bridge — monitor, inject, interact, decode the 12x8 frame.

Protocol: JSON Lines @ 115200 baud (see firmware/uno-r4-genesis/PROTOCOL.md).

Examples:
    python depet_bridge.py --port COM3
    python depet_bridge.py --port COM3 --frames
    python depet_bridge.py --port COM3 --send '{"cmd":"pet","strength":0.75,"hold_ms":1500}' --listen 8
    python depet_bridge.py --port COM3 --repl
    python depet_bridge.py --port COM3 --log E:\\depet\\experiments\\hardware-001.jsonl --frames --seconds 30

In `--repl` you can type short commands:
    help | pet [str] [ms] | knock [str] | startle [str] | light 0.1 | dark | bright
    nap | wake | forget | frame | state | diag | hello
    touch down|up [love|left|right] | distance 12 | motion [str] | telemetry 500 | set energy=0.2
"""
import argparse
import json
import sys
import threading
import time

try:
    import serial
    from serial.tools import list_ports
except Exception as exc:  # pragma: no cover
    print("需要 pyserial:  python -m pip install pyserial")
    raise SystemExit(1) from exc

BAUD = 115200


def find_arduino_port():
    preferred = []
    others = []
    for p in list_ports.comports():
        if p.vid in (0x2341, 0x2A03):
            preferred.append(p.device)
        elif p.description and "Arduino" in p.description:
            preferred.append(p.device)
        else:
            others.append(p.device)
    if preferred:
        return preferred[0]
    if others:
        return others[0]
    return None


DREAM_NAMES = {0: "fireflies", 1: "warm-touch", 2: "peer-rhythm", 3: "far-edge", 4: "nap-corner"}


def decode_frame(hexstr):
    if not hexstr or len(hexstr) < 24:
        return None
    try:
        data = bytes.fromhex(hexstr[:24])
    except ValueError:
        return None
    rows = []
    for r in range(8):
        row = []
        for c in range(12):
            i = r * 12 + c
            on = (data[i >> 3] >> (i & 7)) & 1
            row.append("#" if on else ".")
        rows.append("".join(row))
    return rows


def decode_frame16(hexstr):
    if not hexstr or len(hexstr) < 64:
        return None
    try:
        data = bytes.fromhex(hexstr[:64])
    except ValueError:
        return None
    rows = []
    for r in range(16):
        row = []
        for c in range(16):
            i = r * 16 + c
            on = (data[i >> 3] >> (i & 7)) & 1
            row.append("#" if on else ".")
        rows.append("".join(row))
    return rows


class Bridge:
    def __init__(self, port, baud=BAUD, log_path=None, show_states=True, show_frames=False,
                 show_events=True, quiet=False):
        self.port = port or find_arduino_port() or "COM3"
        self.baud = baud
        self.show_states = show_states
        self.show_frames = show_frames
        self.show_events = show_events
        self.quiet = quiet
        self.ser = None
        self.log_fp = None
        self.log_path = log_path
        self._buf = b""
        self._print_lock = threading.Lock()
        self._stop = threading.Event()
        self.last_frame = None
        self.stats = {"state": 0, "event": 0, "frame": 0, "hello": 0, "other": 0}
        self._state_seen = 0
        self.on_message = None

    def open(self):
        self.ser = serial.Serial(self.port, self.baud, timeout=0.05)
        self.ser.reset_input_buffer()
        if self.log_path:
            self.log_fp = open(self.log_path, "a", encoding="utf-8")
        lt = time.localtime()
        self.send({"cmd": "clock", "epoch": int(time.time()), "hour": lt.tm_hour, "minute": lt.tm_min})

    def close(self):
        self._stop.set()
        if self.ser:
            try:
                self.ser.close()
            except Exception:
                pass
        if self.log_fp:
            self.log_fp.close()

    def _log(self, line):
        if self.log_fp:
            self.log_fp.write(line + "\n")
            self.log_fp.flush()

    def send_line(self, line):
        line = line.strip()
        if not line:
            return
        self.ser.write((line + "\n").encode("utf-8"))
        try:
            obj = json.loads(line)
            self._log(json.dumps({"_dir": "tx", "msg": obj}, ensure_ascii=False))
        except Exception:
            self._log(json.dumps({"_dir": "tx", "raw": line}, ensure_ascii=False))

    def send(self, obj):
        self.send_line(json.dumps(obj, ensure_ascii=False, separators=(",", ":")))

    def _say(self, text):
        with self._print_lock:
            print(text, flush=True)

    def _print_frame(self, hexstr, label=""):
        rows = decode_frame16(hexstr) if len(hexstr or "") >= 64 else decode_frame(hexstr)
        if not rows:
            return
        self.last_frame = rows
        width = len(rows[0])
        border = "+" + "-" * (width + 2) + "+"
        lines = [border + ("  " + label if label else "")]
        for row in rows:
            lines.append(f"|{row}|")
        lines.append(border)
        self._say("\n".join(lines))

    @staticmethod
    @staticmethod
    def _fmt_diary(o):
        c = o.get("counts") or {}
        lines = [
            f"DIARY life={o.get('lifeSec')}s days={o.get('daysTogether')} total={o.get('total')} "
            f"touches={c.get('touches')} pets={c.get('pets')} sleeps={c.get('sleeps')}"
        ]
        for e in o.get("entries", []):
            kind = e.get("kind", "?")
            if kind == "dream":
                extra = f" dream={DREAM_NAMES.get(int(e.get('side', -1)), '?')}"
            else:
                extra = f" side={e.get('side')}"
            lines.append(f"  -{int(e.get('ageSec', 0)):>6}s  {kind:<9}{extra}  strength={e.get('strength', 0):.2f}")
        return "\n".join(lines)

    @staticmethod
    def _fmt_state(o):
        mem = o.get("memory") or []
        mem_s = " ".join(f"{m.get('kind')}/{m.get('ageMs', 0) // 1000}s" for m in mem[:3])
        tm = o.get("temperament") or {}
        return (f"[{o.get('t', 0) / 1000:7.1f}s] {o.get('action', '?'):<8} {o.get('emotion', '?'):<9} "
                f"E={o.get('energy', 0):.2f} M={o.get('mood', 0):.2f} C={o.get('curiosity', 0):.2f} "
                f"I={o.get('intimacy', 0):.2f} A={o.get('alert', 0):.2f} eye={o.get('eye', '?'):<6} "
                f"shape={o.get('shape', '?'):<6} raw={o.get('touchRaw', 0):<4} mem=[{mem_s}] "
                f"trait(c={tm.get('curiosity', 0):.2f},shy={tm.get('shyness', 0):.2f})")

    def handle_line(self, raw_line):
        line = raw_line.strip()
        if not line:
            return None
        try:
            obj = json.loads(line)
        except Exception:
            if not self.quiet:
                self._say(f"RX(raw): {line[:200]}")
            return None
        self._log(line)
        if self.on_message is not None:
            try:
                self.on_message(obj)
            except Exception:
                pass
        t = obj.get("type", "?")
        if t == "state":
            self.stats["state"] += 1
            self._state_seen += 1
            if self.show_states:
                self._say(self._fmt_state(obj))
            if self.show_frames:
                if "frame16" in obj:
                    self._print_frame(obj["frame16"], f"t={obj.get('t', 0) / 1000:.1f}s {obj.get('action')} / {obj.get('emotion')} (16x16)")
                elif "frame" in obj:
                    self._print_frame(obj["frame"], f"t={obj.get('t', 0) / 1000:.1f}s {obj.get('action')} / {obj.get('emotion')}")
        elif t == "frame":
            self.stats["frame"] += 1
            self._print_frame(obj.get("fb16") or obj.get("fb", ""), f"t={obj.get('t', 0) / 1000:.1f}s frame")
        elif t == "event":
            self.stats["event"] += 1
            if self.show_events:
                name = obj.get("name", "?")
                if name == "action":
                    self._say(f"  EVENT action -> {obj.get('action')}  ({obj.get('emotion')}, E={obj.get('energy', 0):.2f} M={obj.get('mood', 0):.2f})")
                elif name == "dream":
                    self._say(f"  EVENT dream       dream={obj.get('dream', obj.get('side', '-'))} strength={obj.get('strength', '-')} "
                              f"-> {obj.get('action')} ({obj.get('emotion')}, E={obj.get('energy', 0):.2f} M={obj.get('mood', 0):.2f})")
                else:
                    self._say(f"  EVENT {name:<11} side={obj.get('side', '-')} strength={obj.get('strength', '-')} "
                              f"-> {obj.get('action')} ({obj.get('emotion')}, E={obj.get('energy', 0):.2f} M={obj.get('mood', 0):.2f} I={obj.get('intimacy', 0):.2f})")
        elif t == "hello":
            self.stats["hello"] += 1
            self._say(f"HELLO fw={obj.get('fw')} name={obj.get('name')} board={obj.get('board')} "
                      f"matrix={obj.get('matrix')} loveTouch={obj.get('loveTouch')} caps={obj.get('caps')} "
                      f"soul={obj.get('soul')}")
        elif t == "diary":
            self.stats["other"] += 1
            self._say(self._fmt_diary(obj))
        elif t in ("ack", "pong", "error", "diag"):
            self.stats["other"] += 1
            self._say(f"{t.upper()} {json.dumps({k: v for k, v in obj.items() if k != 'type'}, ensure_ascii=False)}")
        else:
            self.stats["other"] += 1
            if not self.quiet:
                self._say(f"RX({t}): {line[:200]}")
        return obj

    def read_available(self):
        """Non-blocking-ish: read whatever arrived within the serial timeout and handle it."""
        n = self.ser.in_waiting if self.ser else 0
        chunk = self.ser.read(max(1, n))
        if not chunk:
            return 0
        self._buf += chunk
        count = 0
        while b"\n" in self._buf:
            line, self._buf = self._buf.split(b"\n", 1)
            try:
                text = line.decode("utf-8", "replace")
            except Exception:
                continue
            self.handle_line(text)
            count += 1
        return count

    def pump(self, seconds=None):
        t0 = time.time()
        while not self._stop.is_set():
            if seconds is not None and time.time() - t0 >= seconds:
                break
            self.read_available()
        return self.stats

    def start_thread(self):
        self._stop.clear()
        th = threading.Thread(target=self.pump, kwargs={"seconds": None}, daemon=True)
        th.start()
        return th


# ---------------------------------------------------------------------------
# REPL command mapping
# ---------------------------------------------------------------------------
def repl_to_json(text):
    import shlex
    try:
        parts = shlex.split(text)
    except ValueError as exc:
        return None, f"parse error: {exc}"
    if not parts:
        return None, None
    cmd = parts[0].lower()
    rest = parts[1:]

    def num(i, default):
        try:
            return float(rest[i])
        except Exception:
            return default

    if cmd in ("help", "?", "h"):
        return None, "HELP"
    if cmd == "pet":
        return {"cmd": "pet", "strength": num(0, 0.75), "hold_ms": int(num(1, 900))}, None
    if cmd == "knock":
        return {"cmd": "knock", "strength": num(0, 0.7)}, None
    if cmd == "startle":
        return {"cmd": "startle", "strength": num(0, 0.85)}, None
    if cmd == "light":
        return {"cmd": "light", "level": num(0, 0.5)}, None
    if cmd in ("dark", "bright"):
        return {"cmd": cmd}, None
    if cmd == "nap":
        return {"cmd": "nap"}, None
    if cmd == "wake":
        return {"cmd": "wake"}, None
    if cmd == "forget":
        return {"cmd": "forget"}, None
    if cmd == "hello":
        return {"cmd": "hello"}, None
    if cmd == "state":
        return {"cmd": "state"}, None
    if cmd == "frame":
        return {"cmd": "frame"}, None
    if cmd == "diag":
        return {"cmd": "diag"}, None
    if cmd == "diary":
        return {"cmd": "diary"}, None
    if cmd == "hour":
        return {"cmd": "clock", "epoch": int(time.time()), "hour": int(num(0, time.localtime().tm_hour))}, None
    if cmd == "replay":
        return {"cmd": "replay", "count": int(num(0, 3))}, None
    if cmd == "lcdtest":
        return {"cmd": "lcdtest"}, None
    if cmd == "mxtest":
        return {"cmd": "mxtest"}, None
    if cmd == "mxswap":
        return {"cmd": "mxcfg", "swap": True}, None
    if cmd == "mxmode":
        return {"cmd": "mxcfg", "mode": int(num(0, 0))}, None
    if cmd == "mxflip":
        axis = rest[0].lower() if rest else "x"
        return {"cmd": "mxcfg", "flipx": axis in ("x", "xy", "both"), "flipy": axis in ("y", "xy", "both")}, None
    if cmd == "mxbitrev":
        return {"cmd": "mxcfg", "bitrev": True}, None
    if cmd == "rhythm":
        vals = []
        for x in rest:
            try:
                vals.append(int(float(x)))
            except ValueError:
                pass
        return {"cmd": "rhythm", "intervals": vals, "strength": 0.7}, None
    if cmd == "consent":
        on = True if not rest else rest[0].lower() not in ("off", "0", "false", "no")
        return {"cmd": "consent", "social": on}, None
    if cmd == "telemetry":
        ms = int(num(0, 1000))
        frames = True if len(rest) > 1 and rest[1].lower() in ("on", "true", "1", "frames") else False
        return {"cmd": "telemetry", "interval_ms": ms, "frames": frames}, None
    if cmd == "touch":
        if not rest:
            return None, "usage: touch down|up [love|left|right]"
        down = rest[0].lower() in ("down", "1", "true", "on")
        side = rest[1].lower() if len(rest) > 1 else "love"
        return {"cmd": "touch", "down": down, "side": side, "strength": 0.75}, None
    if cmd in ("distance", "near"):
        return {"cmd": "distance", "cm": num(0, 12.0)}, None
    if cmd == "motion":
        return {"cmd": "motion", "strength": num(0, 0.65)}, None
    if cmd == "mood":
        return {"cmd": "mood", "delta": num(0, 0.1)}, None
    if cmd == "set":
        obj = {"cmd": "set"}
        for kv in rest:
            if "=" in kv:
                k, v = kv.split("=", 1)
                try:
                    obj[k] = float(v)
                except ValueError:
                    pass
        return obj, None
    if cmd == "raw":
        raw = text[len("raw"):].strip()
        return raw, None
    return None, f"unknown command: {cmd} (type help)"


HELP = """commands:
  pet [strength=0.75] [hold_ms=900]     simulate a gentle touch hold on the LOVE pad
  touch down|up [love|left|right]       raw simulated touch (no auto release)
  knock [strength=0.7]                  simulate a knock / sound
  startle [strength=0.85]               force a startle
  light <0..1> | dark | bright          inject ambient light level
  motion [strength=0.65]                simulate a tilt / PIR event
  distance <cm>                         simulate an ultrasonic distance reading
  nap | wake | forget                   sleep now / wake up / erase bond (EEPROM)
  state | frame | diag | diary | hello | telemetry <ms> [frames on|off]
  hour <0..23>                          pretend it is that local hour (night auto-dim 22:00–07:00)
  set energy=0.2 mood=0.8 curiosity=0.5 intimacy=0.3 | mood <delta>
  raw {"cmd":"..."}                     send raw JSON line
  quit | exit"""


def oneshot(args):
    b = Bridge(args.port, args.baud, log_path=args.log, show_states=not args.no_states,
               show_frames=args.frames, show_events=not args.no_events, quiet=args.quiet)
    b.open()
    try:
        b.send({"cmd": "hello"})
        if args.telemetry_ms:
            b.send({"cmd": "telemetry", "interval_ms": args.telemetry_ms, "frames": args.frames})
        elif args.frames:
            b.send({"cmd": "telemetry", "interval_ms": 500, "frames": True})
        for s in args.send or []:
            s = s.strip()
            if s.startswith("{"):
                b.send_line(s)
            else:
                obj, err = repl_to_json(s)
                if err == "HELP":
                    print(HELP)
                elif err:
                    print(err)
                elif obj:
                    b.send(obj)
        b.pump(args.listen)
        print(f"-- stats: {b.stats}", file=sys.stderr)
    except KeyboardInterrupt:
        pass
    finally:
        b.close()


def run_repl(args):
    b = Bridge(args.port, args.baud, log_path=args.log, show_states=not args.no_states,
               show_frames=args.frames, show_events=not args.no_events, quiet=args.quiet)
    b.open()
    b.start_thread()
    b.send({"cmd": "hello"})
    if args.telemetry_ms:
        b.send({"cmd": "telemetry", "interval_ms": args.telemetry_ms, "frames": args.frames})
    print("DEPET REPL — type help for commands, quit to exit.")
    try:
        while True:
            try:
                text = input("depet> ")
            except EOFError:
                break
            if text.strip().lower() in ("quit", "exit", "q"):
                break
            obj, err = repl_to_json(text)
            if err == "HELP":
                print(HELP)
            elif err:
                print(err)
            elif isinstance(obj, str):
                b.send_line(obj)
            elif obj:
                b.send(obj)
    except KeyboardInterrupt:
        pass
    finally:
        b.close()


def main():
    ap = argparse.ArgumentParser(description="DEPET USB serial bridge")
    ap.add_argument("--port", default=None, help="serial port (default: auto-detect Arduino, e.g. COM3)")
    ap.add_argument("--baud", type=int, default=BAUD)
    ap.add_argument("--frames", action="store_true", help="decode and print the 12x8 frame as ASCII")
    ap.add_argument("--no-states", action="store_true", help="suppress periodic state lines")
    ap.add_argument("--no-events", action="store_true", help="suppress event lines")
    ap.add_argument("--quiet", action="store_true")
    ap.add_argument("--log", default=None, help="append JSONL transcript here (tx tagged with _dir=tx)")
    ap.add_argument("--send", action="append", default=None, help="send JSON (or REPL command) then listen")
    ap.add_argument("--listen", type=float, default=2.0, help="seconds to listen after --send (0 = exit immediately)")
    ap.add_argument("--seconds", type=float, default=None, help="monitor for N seconds then exit")
    ap.add_argument("--telemetry-ms", type=int, default=None, help="set telemetry interval (sends telemetry command)")
    ap.add_argument("--repl", action="store_true", help="interactive REPL")
    args = ap.parse_args()

    if args.repl:
        run_repl(args)
        return

    if args.send:
        oneshot(args)
        return

    b = Bridge(args.port, args.baud, log_path=args.log, show_states=not args.no_states,
               show_frames=args.frames, show_events=not args.no_events, quiet=args.quiet)
    b.open()
    try:
        b.send({"cmd": "hello"})
        if args.telemetry_ms:
            b.send({"cmd": "telemetry", "interval_ms": args.telemetry_ms, "frames": args.frames})
        elif args.frames:
            b.send({"cmd": "telemetry", "interval_ms": 500, "frames": True})
        b.pump(args.seconds)
    except KeyboardInterrupt:
        pass
    finally:
        b.close()


if __name__ == "__main__":
    main()
