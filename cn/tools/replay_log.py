"""Replay a real Client.txt through the SAME matching rules LogWatcher now uses.

    python tools/replay_log.py ["D:/WeGameApps/流放之路/logs/Client.txt"] [--trace N]

A green unit test proves the locale table is self-consistent with itself. It cannot prove the
table matches what the client actually writes — the data and the test came from the same
place. This does: it reads the real log byte-for-byte and reports the events LogWatcher would
have emitted.

What to look for:
  * roomChanged events at all — before this change a CN log produced ZERO (every room entry
    fell through to labExit);
  * lab runs that reconstruct sensibly — a plaza entry, then rooms, three trials, a finish;
  * `labExit` on genuine non-lab zones only.

It deliberately re-implements the matcher in Python rather than importing anything, so the two
can disagree. If they ever do, that is a finding, not a bug in the script.
"""
import collections
import io
import json
import os
import re
import sys

try:
    sys.stdout.reconfigure(encoding="utf-8")
except Exception:
    pass

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
LOCALE = os.path.join(ROOT, "..", "common", "resources", "locale.json")
DEFAULT_LOG = r"D:\WeGameApps\流放之路\logs\Client.txt"

LOG_REGEX = re.compile(r"^\d+/\d+/\d+ \d+:\d+:\d+.*?\[.*?(\d+)\] (.*)$")
CHUNK = 8 * 1024 * 1024


def load_locale():
    doc = json.load(io.open(LOCALE, encoding="utf-8"))
    zone_res, rooms, plaza, trial = [], {}, set(), set()
    groups = collections.defaultdict(set)
    for lang in doc["languages"].values():
        zone_res.append(re.compile(lang["zone_entry_regex"]))
        rooms.update(lang["rooms"])
        plaza.update(lang["plaza"])
        trial.update(lang["trial"])
        for key in ("start_lines", "finish_lines", "izaro_battle_start_lines",
                    "section_finish_lines", "portal_spawn_lines"):
            groups[key].update(lang[key])
    return zone_res, rooms, plaza, trial, groups


def main(path, trace_limit):
    zone_res, rooms, plaza, trial, groups = load_locale()
    print("locale: %d room names, %d plaza, %d trial, %d dialogue lines"
          % (len(rooms), len(plaza), len(trial),
             sum(len(v) for k, v in groups.items() if k != "portal_spawn_lines")))
    print("log   : %s\n" % path)

    events = collections.Counter()
    room_hits = collections.Counter()
    exits = collections.Counter()
    trace = []

    size = os.path.getsize(path)
    done = 0
    with io.open(path, "rb") as fh:
        tail = b""
        while True:
            chunk = fh.read(CHUNK)
            if not chunk:
                break
            done += len(chunk)
            buf = tail + chunk
            nl = buf.rfind(b"\n")
            if nl < 0:
                tail = buf
                continue
            tail = buf[nl + 1:]

            for line in buf[:nl].decode("utf-8", errors="replace").split("\n"):
                m = LOG_REGEX.match(line.strip())
                if not m:
                    continue
                content = m.group(2).strip()

                zone = None
                for rx in zone_res:
                    zm = rx.match(content)
                    if zm:
                        zone = zm.group(1).strip()
                        break

                ev = None
                if content in groups["start_lines"]:
                    ev = "labStarted"
                elif zone is not None:
                    if zone in plaza:
                        ev = "plazaEntered"
                    elif zone in trial:
                        ev = "roomChanged:Aspirant's Trial"
                        room_hits["Aspirant's Trial"] += 1
                    elif zone in rooms:
                        ev = "roomChanged"
                        room_hits[rooms[zone]] += 1
                    else:
                        ev = "labExit"
                        exits[zone] += 1
                elif content in groups["finish_lines"]:
                    ev = "labFinished"
                elif content in groups["izaro_battle_start_lines"]:
                    ev = "izaroBattleStarted"
                elif content in groups["section_finish_lines"]:
                    ev = "sectionFinished"
                elif content in groups["portal_spawn_lines"]:
                    ev = "portalSpawned"

                if ev:
                    events[ev.split(":")[0]] += 1
                    if len(trace) < trace_limit and ev != "labExit":
                        trace.append((ev, zone or content))

            sys.stdout.write("\r  %.0f/%.0f MB" % (done / 1e6, size / 1e6))
            sys.stdout.flush()
    print("\n")

    print("=== EVENTS LogWatcher WOULD EMIT ===")
    for k, n in events.most_common():
        print("  %-22s %6d" % (k, n))

    print()
    print("=== LAB ROOMS DETECTED: %d distinct, %d entries ==="
          % (len(room_hits), sum(room_hits.values())))
    for name, n in room_hits.most_common():
        print("  %6d  %s" % (n, name))

    print()
    print("=== labExit zones (top 15) — these should all be genuine non-lab areas ===")
    for name, n in exits.most_common(15):
        print("  %6d  %s" % (n, name))

    if trace:
        print()
        print("=== FIRST %d NON-EXIT EVENTS, in order ===" % len(trace))
        for ev, what in trace:
            print("  %-30s %s" % (ev, what))

    # The headline number: before this change a CN log produced zero of these.
    print()
    if sum(room_hits.values()) == 0:
        print("RESULT: FAIL — no lab room was detected at all")
        return 1
    print("RESULT: %d lab room entries detected across %d distinct rooms"
          % (sum(room_hits.values()), len(room_hits)))
    return 0


if __name__ == "__main__":
    argv, args, limit = sys.argv[1:], [], 0
    i = 0
    while i < len(argv):
        if argv[i] == "--trace":
            limit = int(argv[i + 1])
            i += 2
            continue
        if not argv[i].startswith("--"):
            args.append(argv[i])
        i += 1
    sys.exit(main(args[0] if args else DEFAULT_LOG, limit))
