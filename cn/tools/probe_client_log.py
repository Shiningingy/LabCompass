"""Phase 1 probe of a real CN Client.txt — answers the questions no source file can.

    python tools/probe_client_log.py "D:/WeGameApps/流放之路/logs/Client.txt"

Three unknowns, in the order they can kill the project:
  1. ENCODING. logwatcher.cpp:95 hardcodes QString::fromUtf8. If this file is GB18030,
     every match fails before localisation is even reached.
  2. The LOG LINE ENVELOPE — does LOG_REGEX still fit?
     ^\\d+/\\d+/\\d+ \\d+:\\d+:\\d+.*?\\[.*?(\\d+)\\] (.*)$
  3. The ZONE-ENTRY TEMPLATE. English is ": You have entered X." — CN is unknown, and
     ROOM_CHANGE_REGEX depends on it exactly.

Reads the tail only; these files run to hundreds of MB.
"""
import collections
import io
import os
import re
import sys

try:
    sys.stdout.reconfigure(encoding="utf-8")
except Exception:
    pass

TAIL_BYTES = 24 * 1024 * 1024
LOG_REGEX = re.compile(r"^\d+/\d+/\d+ \d+:\d+:\d+.*?\[.*?(\d+)\] (.*)$")

# Candidates in the order we would rather have them: UTF-8 first, because that is what the
# code already assumes and needs no change at all.
CANDIDATES = ["utf-8", "gb18030", "big5"]


def read_tail(path, n):
    size = os.path.getsize(path)
    with io.open(path, "rb") as f:
        start = max(0, size - n)
        f.seek(start)
        buf = f.read()
    # drop a possibly-partial first line so no multibyte char is cut in half
    if start:
        nl = buf.find(b"\n")
        if nl >= 0:
            buf = buf[nl + 1:]
    return size, buf


def sniff(buf):
    """Strict-decode each candidate; report which survive and how CJK-plausible they look."""
    out = []
    for enc in CANDIDATES:
        try:
            text = buf.decode(enc)
        except UnicodeDecodeError as e:
            out.append((enc, False, "fails at byte %d: %s" % (e.start, e.reason), None))
            continue
        cjk = sum(1 for ch in text if "\u4e00" <= ch <= "\u9fff")
        out.append((enc, True, "%d CJK chars" % cjk, text))
    return out


def main(path):
    size, buf = read_tail(path, TAIL_BYTES)
    print("file   : %s" % path)
    print("size   : %.1f MB (probing the last %.0f MB)" % (size / 1e6, len(buf) / 1e6))
    print("bom    : %s" % ("YES utf-8-sig" if buf[:3] == b"\xef\xbb\xbf" else "none"))
    print()

    print("=== 1. ENCODING ===")
    text = None
    chosen = None
    for enc, ok, note, decoded in sniff(buf):
        print("  %-9s %-6s %s" % (enc, "OK" if ok else "FAIL", note))
        if ok and text is None:
            text, chosen = decoded, enc
    if text is None:
        print("  no candidate decoded cleanly — stopping")
        return 1
    print("  -> using %s" % chosen)
    print()

    lines = text.splitlines()
    print("=== 2. LOG LINE ENVELOPE ===")
    matched = [LOG_REGEX.match(l) for l in lines]
    hits = [m for m in matched if m]
    print("  %d lines, %d match LOG_REGEX (%.1f%%)" % (len(lines), len(hits),
                                                       100.0 * len(hits) / max(1, len(lines))))
    print("  sample raw lines:")
    for l in lines[:3]:
        print("    %s" % l[:160])
    print()

    print("=== 3. SYSTEM MESSAGES (log content starting ': ') ===")
    # In the English client the zone-entry line has no speaker, so its content starts with ": ".
    sysmsgs = collections.Counter()
    for m in hits:
        content = m.group(2).strip()
        if content.startswith(":"):
            sysmsgs[content] += 1
    print("  %d distinct" % len(sysmsgs))
    for msg, n in sysmsgs.most_common(30):
        print("    %6d  %s" % (n, msg[:120]))
    print()

    print("=== 4. LINES MENTIONING 'ENTER' (进入 / entered) ===")
    entered = collections.Counter()
    for m in hits:
        content = m.group(2).strip()
        if "进入" in content or "entered" in content.lower():
            entered[content] += 1
    print("  %d distinct" % len(entered))
    for msg, n in entered.most_common(25):
        print("    %6d  %s" % (n, msg[:120]))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1] if len(sys.argv) > 1
                  else r"D:\WeGameApps\流放之路\logs\Client.txt"))
