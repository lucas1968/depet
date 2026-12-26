#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""DEPET local-LLM "inner voice" bridge.

Reads the creature's state/events over USB, asks a local LLM (Ollama or any
OpenAI-compatible endpoint) for a single low-key intent, and turns it into
one of the existing board commands. Privacy: only the current drives + the
last few event names are sent to the model; raw journal / memories never are.

Providers:
  echo      rule-based fallback (works with no LLM installed)
  ollama    http://127.0.0.1:11434/api/chat        e.g. --model llama3.2
  openai    <base-url>/chat/completions            e.g. --base-url http://127.0.0.1:8080/v1

Usage:
  python depet_llm.py --port COM3 --provider ollama --model llama3.2 --interval 18
  python depet_llm.py --port COM3 --provider echo --once
  python depet_llm.py --port COM3 --provider openai --base-url http://127.0.0.1:8080/v1 --model qwen2.5 --once
"""
import argparse
import json
import os
import sys
import time
import urllib.request

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from depet_bridge import Bridge  # noqa: E402

INTENTS = ("comfort", "play", "rest", "wake", "curious", "stay")
SYSTEM_PROMPT = (
    "You are the quiet inner voice of Hotaru, a small physical AI pet (12x8 LED matrix, buzzer, touch pad). "
    "DEPET values: a life of its own, companionship without pressure, autonomy, no guilt for absence. "
    "Given its current drives and recent events, choose ONE small thing it does next on its own. "
    "Reply with strict JSON only: {\"thought\": \"<= 16 words, first person, quiet\", \"intent\": "
    "\"comfort|play|rest|wake|curious|stay\"}."
)


def build_context(latest_state, recent_events, days_together=0):
    s = latest_state or {}
    return {
        "name": "Hotaru",
        "asleep": bool(s.get("asleep", False)),
        "action": s.get("action"),
        "emotion": s.get("emotion"),
        "mood": s.get("mood"),
        "energy": s.get("energy"),
        "curiosity": s.get("curiosity"),
        "intimacy": s.get("intimacy"),
        "alert": s.get("alert"),
        "recentEvents": recent_events[-6:],
        "daysTogether": days_together,
        "time": s.get("t"),
    }


def ask_ollama(ctx, model, url):
    body = json.dumps(
        {
            "model": model,
            "stream": False,
            "messages": [
                {"role": "system", "content": SYSTEM_PROMPT},
                {"role": "user", "content": json.dumps(ctx, ensure_ascii=False)},
            ],
            "options": {"temperature": 0.9, "num_predict": 80},
        }
    ).encode("utf-8")
    req = urllib.request.Request(url.rstrip("/") + "/api/chat", data=body, headers={"Content-Type": "application/json"})
    with urllib.request.urlopen(req, timeout=60) as r:
        data = json.loads(r.read().decode("utf-8"))
    return data.get("message", {}).get("content", "")


def ask_openai(ctx, model, base_url, api_key):
    body = json.dumps(
        {
            "model": model,
            "temperature": 0.9,
            "max_tokens": 120,
            "messages": [
                {"role": "system", "content": SYSTEM_PROMPT},
                {"role": "user", "content": json.dumps(ctx, ensure_ascii=False)},
            ],
        }
    ).encode("utf-8")
    headers = {"Content-Type": "application/json"}
    if api_key:
        headers["Authorization"] = "Bearer " + api_key
    req = urllib.request.Request(base_url.rstrip("/") + "/chat/completions", data=body, headers=headers)
    with urllib.request.urlopen(req, timeout=60) as r:
        data = json.loads(r.read().decode("utf-8"))
    return data["choices"][0]["message"]["content"]


def parse_reply(text):
    text = (text or "").strip()
    if text.startswith("```"):
        text = text.strip("`")
        if text.lower().startswith("json"):
            text = text[4:].strip()
    start = text.find("{")
    end = text.rfind("}")
    if start >= 0 and end > start:
        try:
            obj = json.loads(text[start : end + 1])
            intent = str(obj.get("intent", "stay")).lower().strip()
            if intent not in INTENTS:
                intent = "stay"
            thought = str(obj.get("thought", ""))[:160]
            return thought, intent
        except Exception:
            pass
    return text[:160], "stay"


def rule_based(ctx):
    if ctx.get("asleep"):
        return "睡着呢，让它继续睡。", "stay"
    e = float(ctx.get("energy") or 0.8)
    cur = float(ctx.get("curiosity") or 0.5)
    ev = ctx.get("recentEvents") or []
    if e < 0.38:
        return "有点困了，缩一缩。", "rest"
    if any(x in ("invite", "answered") for x in ev[-3:]):
        return "想再靠近一点。", "comfort"
    if any(x in ("shy",) for x in ev[-3:]):
        return "先安静一会儿。", "stay"
    if cur > 0.62:
        return "有点好奇，轻轻敲两下试试。", "play" if e > 0.55 else "curious"
    if e > 0.75 and cur > 0.5:
        return "心情不错，敲个小节奏。", "play"
    return "就这样待着，看看周围。", "stay"


def intent_to_command(intent, ctx):
    # returns dict command or None (respecting sleep / energy a little)
    asleep = bool(ctx.get("asleep"))
    energy = float(ctx.get("energy") or 0.8)
    if intent == "comfort" and not asleep:
        return {"cmd": "pet", "strength": 0.66, "hold_ms": 650}
    if intent == "play" and not asleep and energy > 0.45:
        return {"cmd": "rhythm", "intervals": [230, 430, 230], "strength": 0.55, "peer": "self"}
    if intent == "curious" and not asleep:
        return {"cmd": "rhythm", "intervals": [300, 480], "strength": 0.5, "peer": "self"}
    if intent == "rest" and not asleep and energy < 0.65:
        return {"cmd": "nap"}
    if intent == "wake" and asleep:
        return {"cmd": "wake"}
    return None


def main():
    ap = argparse.ArgumentParser(description="DEPET local LLM inner-voice bridge")
    ap.add_argument("--port", default="COM3")
    ap.add_argument("--provider", choices=["echo", "ollama", "openai"], default="echo")
    ap.add_argument("--model", default="llama3.2")
    ap.add_argument("--url", default="http://127.0.0.1:11434")
    ap.add_argument("--base-url", default="http://127.0.0.1:8080/v1")
    ap.add_argument("--api-key", default=os.environ.get("OPENAI_API_KEY", ""))
    ap.add_argument("--interval", type=float, default=18.0)
    ap.add_argument("--once", action="store_true")
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--log", default=r"E:\depet\memory\inner_voice.jsonl")
    ap.add_argument("--show-io", action="store_true")
    args = ap.parse_args()

    msgs = []
    b = Bridge(args.port, show_states=False, show_events=False, quiet=True)
    b.on_message = msgs.append
    b.open()

    def pump(sec):
        t0 = time.time()
        while time.time() - t0 < sec:
            b.read_available()
            time.sleep(0.02)

    pump(1.2)
    b.send({"cmd": "hello"})
    b.send({"cmd": "diary"})
    pump(1.0)

    last_think = 0.0
    last_intent_at = {}
    os.makedirs(os.path.dirname(args.log), exist_ok=True)
    try:
        while True:
            now = time.time()
            if now - last_think >= (args.interval if not args.once else 0):
                last_think = now
                states = [m for m in msgs if m.get("type") == "state"]
                latest = states[-1] if states else None
                if latest is None:
                    b.send({"cmd": "state"})
                    pump(0.8)
                    states = [m for m in msgs if m.get("type") == "state"]
                    latest = states[-1] if states else None
                evs = [m.get("name") for m in msgs if m.get("type") == "event" and m.get("name") != "action"]
                diary = next((m for m in reversed(msgs) if m.get("type") == "diary"), None)
                days = diary.get("daysTogether", 0) if diary else 0
                ctx = build_context(latest, evs, days)

                reply = ""
                provider = args.provider
                if provider == "ollama":
                    try:
                        reply = ask_ollama(ctx, args.model, args.url)
                    except Exception as exc:
                        print(f"[ollama unavailable: {exc}] falling back to echo", file=sys.stderr)
                        provider = "echo"
                elif provider == "openai":
                    try:
                        reply = ask_openai(ctx, args.model, args.base_url, args.api_key)
                    except Exception as exc:
                        print(f"[openai-compatible unavailable: {exc}] falling back to echo", file=sys.stderr)
                        provider = "echo"
                if provider == "echo":
                    thought, intent = rule_based(ctx)
                else:
                    if args.show_io:
                        print("LLM raw:", reply)
                    thought, intent = parse_reply(reply)

                cmd = None
                cooldown = 25.0
                if intent != "stay" and now - last_intent_at.get(intent, 0) >= cooldown:
                    cmd = intent_to_command(intent, ctx)
                    if cmd is not None:
                        last_intent_at[intent] = now
                        if not args.dry_run:
                            b.send(cmd)
                            pump(0.6)
                rec = {
                    "t": time.strftime("%Y-%m-%d %H:%M:%S"),
                    "provider": provider,
                    "thought": thought,
                    "intent": intent,
                    "sent": cmd,
                    "state": {
                        k: ctx.get(k)
                        for k in ("asleep", "action", "emotion", "mood", "energy", "curiosity", "intimacy")
                    },
                }
                with open(args.log, "a", encoding="utf-8") as f:
                    f.write(json.dumps(rec, ensure_ascii=False) + "\n")
                print(f"[{rec['t']}] ({provider}) {thought!r} -> intent={intent}" + (f" -> {cmd}" if cmd else " -> (no action)"))

                if args.once:
                    pump(1.2)
                    break
            b.read_available()
            time.sleep(0.05)
    except KeyboardInterrupt:
        pass
    finally:
        b.close()


if __name__ == "__main__":
    main()
