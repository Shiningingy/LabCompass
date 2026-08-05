"""Build the en/ch locale table for LabCompass by joining GGPK dumps on `Id`.

    python tools/build_locale.py

Every Chinese string this project uses comes from here. Nothing is hand-written or
transliterated — that rule is not stylistic, it is empirical: the last time hand-written zh
was tried on this codebase, 11 of 11 names were wrong. And on this data specifically, two
different CN lines in a real client log are plausible translations of "The trap of tyranny is
inescapable", so eyeballing would have picked one and been silently wrong half the time.

Inputs (produced by the filter repo's extractor with --spec data/ggpk-tables.json):
    data/ggpk/lab-cn/tables/English/{WorldAreas,NPCTextAudio}.json
    data/ggpk/lab-cn/tables/Simplified Chinese/{...}

⚠️ The join is on `Id`, never on row order (ADR-0004: row indices differ on 94% of rows and
the first ~300 align, so a spot-check looks fine).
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
DUMP = os.path.join(ROOT, "data", "ggpk", "lab-cn", "tables")
OUT = os.path.join(ROOT, "data", "locale-ch.json")
# The runtime table, compiled into the binary as a Qt resource.
RUNTIME_OUT = os.path.join(ROOT, "..", "common", "resources", "locale.json")

EN, ZH = "English", "Simplified Chinese"

# Verbatim from common/src/worker/logwatcher.cpp. The speaker prefix is part of what the tool
# matches, but NPCTextAudio stores the line alone, so it is stripped for the lookup and put
# back afterwards.
SPEAKER = "Izaro: "
# Izaro's CN name, and the fact that the separator is a HALF-width ': ' exactly as in English,
# both read off a real client log (tools/scan_client_log.py, 2610 utterances) rather than
# translated. NPCTextAudio stores the line without a speaker, so it cannot supply this.
# Note it is 伊泽洛, not 伊扎洛 — the plausible-looking guess is wrong.
SPEAKER_CH = "伊泽洛: "
DIALOGUE = {
    "START_LINES": [
        "Izaro: Ascend with precision.",
        "Izaro: The Goddess is watching.",
        "Izaro: Justice will prevail.",
    ],
    "FINISH_LINES": [
        "Izaro: I die for the Empire!",
        "Izaro: Delight in your gilded dungeon, ascendant.",
        "Izaro: Your destination is more dangerous than the journey, ascendant.",
        "Izaro: Triumphant at last!",
        "Izaro: You are free!",
        "Izaro: The trap of tyranny is inescapable.",
    ],
    "IZARO_BATTLE_START_LINES": [
        "Izaro: Complex machinations converge to a single act of power.",
        "Izaro: Slowness lends strength to one's enemies.",
        "Izaro: When one defiles the effigy, one defiles the emperor.",
        "Izaro: The essence of an empire must be shared equally amongst all of its citizens.",
        "Izaro: It is the sovereign who empowers the sceptre. Not the other way round.",
        "Izaro: Some things that slumber should never be awoken.",
        "Izaro: An emperor is only as efficient as those he commands.",
        "Izaro: The emperor beckons and the world attends.",
    ],
    "SECTION_FINISH_LINES": [
        "Izaro: By the Goddess! What ambition!",
        "Izaro: Such resilience!",
        "Izaro: You are inexhaustible!",
        "Izaro: You were born for this!",
    ],
}


def load(lang, table):
    path = os.path.join(DUMP, lang, table + ".json")
    if not os.path.exists(path):
        sys.exit("missing %s — run the extractor first (see data/ggpk-tables.json)" % path)
    return json.load(io.open(path, encoding="utf-8"))


def norm(s):
    """GGPK text carries typographic quotes and markup the log line does not."""
    if s is None:
        return ""
    s = s.replace("’", "'").replace("‘", "'")
    s = s.replace("“", '"').replace("”", '"')
    s = re.sub(r"<[^>]*>", "", s)          # <italic>{...} style markup
    s = s.replace("{", "").replace("}", "")
    return " ".join(s.split()).strip()


def join_on_id(table, column):
    """-> {Id: (english_value, chinese_value)} for rows present in both dumps."""
    en = {r["Id"]: r.get(column) for r in load(EN, table) if r.get("Id")}
    zh = {r["Id"]: r.get(column) for r in load(ZH, table) if r.get("Id")}
    return {i: (en[i], zh[i]) for i in en if i in zh}


# --------------------------------------------------------------------------- #

def build_zones():
    rows_en = load(EN, "WorldAreas")
    flags = {r["Id"]: r for r in rows_en}
    joined = join_on_id("WorldAreas", "Name")

    def is_lab(i):
        r = flags.get(i, {})
        return bool(r.get("IsLabyrinthArea") or r.get("IsLabyrinthAirlock")
                    or r.get("IsLabyrinthBossArea"))

    # The three flags partition the set exactly: 1 airlock (the plaza), 24 plain lab areas
    # (the rooms), 1 boss area (the trial). LabWatcher treats all three differently, so the
    # split has to come from the flags rather than from matching on names.
    def kind_of(i):
        r = flags.get(i, {})
        if r.get("IsLabyrinthAirlock"):
            return "plaza"
        if r.get("IsLabyrinthBossArea"):
            return "trial"
        return "rooms"

    kinds = {}
    for i, (e, _c) in joined.items():
        if is_lab(i) and e:
            kinds.setdefault(e.strip(), kind_of(i))

    # Many Ids share one display name (Sepulchre Halls has four), which is exactly why the
    # tool disambiguates by connectivity. Collapse to distinct name pairs.
    pairs = collections.defaultdict(collections.Counter)
    for i, (e, c) in joined.items():
        if is_lab(i) and e and c:
            pairs[e.strip()][c.strip()] += 1

    # ⚠️ Keep EVERY Chinese variant, not the most common one. `Sanitorium Passage` is
    # 病栋过道 on six Ids and 病栋小径 on two, and BOTH occur in a real client log — picking
    # the winner would drop the other, and every room entry it named would fall through to
    # labExit(). The reverse map is what the matcher actually uses, so it must be total.
    zones = {e: sorted(counter) for e, counter in sorted(pairs.items())}
    multi = {e: dict(counter) for e, counter in pairs.items() if len(counter) > 1}

    reverse = {}
    collisions = {}
    for e, names in zones.items():
        for c in names:
            if c in reverse and reverse[c] != e:
                collisions.setdefault(c, [reverse[c]]).append(e)
            reverse[c] = e
    return zones, reverse, multi, collisions, kinds


def build_dialogue():
    joined = join_on_id("NPCTextAudio", "Text")
    by_en = collections.defaultdict(list)
    for i, (e, c) in joined.items():
        if e and c:
            by_en[norm(e)].append((i, c))

    # ★ LabCompass's hardcoded English is STALE for one line: the game says "The Emperor
    # beckons and the world attends." (capital E, Id IzaroStartPortals) and the tool has a
    # lowercase 'emperor', so that line matches nothing — an upstream bug that breaks the
    # ENGLISH tool too. Match case-insensitively so the data decides, and report the drift.
    ci = {}
    for k, v in by_en.items():
        ci.setdefault(k.casefold(), []).extend(v)

    out, missing, ambiguous, drift = {}, [], {}, {}
    for group, lines in DIALOGUE.items():
        out[group] = []
        for line in lines:
            key = norm(line[len(SPEAKER):] if line.startswith(SPEAKER) else line)
            hits = by_en.get(key) or ci.get(key.casefold(), [])
            if not hits:
                missing.append(line)
                continue
            if key not in by_en:
                actual = next(k for k in by_en if k.casefold() == key.casefold())
                drift[line] = actual
            distinct = sorted({c.strip() for _, c in hits if c and c.strip()})
            if len(distinct) > 1:
                ambiguous[line] = distinct
            out[group].append({
                "en": line,
                "ids": sorted({i for i, _ in hits}),
                "ch": [SPEAKER_CH + c for c in distinct],
            })
    return out, missing, ambiguous, drift


GROUP_KEY = {
    "START_LINES": "start_lines",
    "FINISH_LINES": "finish_lines",
    "IZARO_BATTLE_START_LINES": "izaro_battle_start_lines",
    "SECTION_FINISH_LINES": "section_finish_lines",
}


def write_runtime(zones, kinds, dialogue):
    """Emit the per-language table LogWatcher actually loads, as a Qt resource.

    Shape is deliberately flat and matcher-shaped rather than pretty: `rooms` maps the name as
    it appears in THAT language's log to the canonical English name, because the English name
    is the join key against the poelab map file. For English the mapping is the identity, so
    the two languages run exactly the same code path and English cannot silently rot.
    """
    langs = {}
    for code, idx in (("en", 0), ("ch", 1)):
        buckets = {"plaza": [], "trial": [], "rooms": {}}
        for en_name, ch_names in zones.items():
            names = [en_name] if code == "en" else ch_names
            kind = kinds.get(en_name, "rooms")
            if kind == "rooms":
                for n in names:
                    buckets["rooms"][n] = en_name
            else:
                buckets[kind].extend(names)

        lang = {
            "zone_entry_regex": (r"^: You have entered (.*?)\.$" if code == "en"
                                 else r"^: 你已进入： (.*?)。$"),
            # The same sentence as a FORMAT, so the logsimulator can EMIT it. A regex cannot be
            # run backwards, and writing the CN sentence out a second time by hand is exactly
            # how the emitter and the matcher drift apart — so both come from this one place.
            "zone_entry_format": (": You have entered %1." if code == "en"
                                  else ": 你已进入： %1。"),
            "plaza": sorted(buckets["plaza"]),
            "trial": sorted(buckets["trial"]),
            "rooms": dict(sorted(buckets["rooms"].items())),
            "portal_spawn_lines": [": A portal to Izaro appears." if code == "en"
                                   else ": 通往伊泽洛出现的传送门。"],
        }
        for group, entries in dialogue.items():
            out = []
            for e in entries:
                out.extend([e["en"]] if code == "en" else e["ch"])
            lang[GROUP_KEY[group]] = sorted(set(out))
        langs[code] = lang

    doc = {
        "_generated_by": "tools/build_locale.py — do not edit by hand",
        "_source": "GGPK WorldAreas + NPCTextAudio joined on Id, plus strings read off a real "
                   "CN client log. See FINDINGS-02-cn-strings.md.",
        "languages": langs,
    }
    io.open(RUNTIME_OUT, "w", encoding="utf-8").write(
        json.dumps(doc, ensure_ascii=False, indent=2) + "\n")
    return doc


def main():
    zones, reverse, multi, collisions, kinds = build_zones()
    dialogue, missing, ambiguous, drift = build_dialogue()

    print("=== ZONES: %d English names, %d Chinese names ===" % (len(zones), len(reverse)))
    for e, names in sorted(zones.items()):
        print("  %-24s -> %s" % (e, " / ".join(names)))
    if multi:
        print("\n  note: %d English name(s) have several CN forms, ALL kept:" % len(multi))
        for e, opts in multi.items():
            print("     %-24s -> %s" % (e, opts))
    if collisions:
        print("\n  ⚠️ %d CN name(s) map to more than one English name — the reverse lookup "
              "is ambiguous and the matcher cannot work:" % len(collisions))
        for c, opts in collisions.items():
            print("     %-24s -> %s" % (c, opts))

    print()
    print("=== DIALOGUE ===")
    for group, lines in dialogue.items():
        print("  %s (%d/%d resolved)" % (group, len(lines), len(DIALOGUE[group])))
        for entry in lines:
            print("    %-64s -> %s" % (entry["en"][:64], " / ".join(entry["ch"])))
    if drift:
        print("\n  ⚠️ %d hardcoded English string(s) no longer match the game verbatim — this "
              "breaks the ENGLISH tool too:" % len(drift))
        for line, actual in drift.items():
            print("     tool : %s" % line)
            print("     game : %s" % actual)
    if missing:
        print("\n  ⚠️ %d line(s) not found in NPCTextAudio:" % len(missing))
        for m in missing:
            print("     %s" % m)
    if ambiguous:
        print("\n  ⚠️ %d line(s) had several CN texts for one English text (all kept):"
              % len(ambiguous))
        for e, opts in ambiguous.items():
            print("     %-56s -> %s" % (e[:56], opts))

    doc = {
        "_source": "GGPK lab-cn dump, joined on Id (never on row order — ADR-0004)",
        "_generated_by": "tools/build_locale.py",
        "speaker": {"en": SPEAKER.strip(), "ch": SPEAKER_CH.strip()},
        "zone_entry": {
            "_note": "ROOM_CHANGE_REGEX per language. CN uses a full-width colon, a SPACE "
                     "before the name, and a full-width stop. Verified against a real log.",
            "en": r"^: You have entered (.*?)\.$",
            "ch": r"^: 你已进入： (.*?)。$",
        },
        "system_messages": {
            "_note": "PORTAL_SPAWN_LINES. Not an NPC line and not in NPCTextAudio — it has no "
                     "speaker — so it comes from a real client log rather than the GGPK. Rare "
                     "event: one occurrence in the last 120 MB of a 403 MB log.",
            "portal_spawn": {
                "en": ": A portal to Izaro appears.",
                "ch": ": 通往伊泽洛出现的传送门。",
            },
        },
        "zones": zones,
        "zones_reverse": dict(sorted(reverse.items())),
        "dialogue": dialogue,
        "_unresolved": {"missing": missing, "ambiguous": ambiguous,
                        "english_drift": drift, "zone_name_collisions": collisions},
    }
    io.open(OUT, "w", encoding="utf-8").write(
        json.dumps(doc, ensure_ascii=False, indent=2) + "\n")
    print("\nwrote %s" % os.path.relpath(OUT, ROOT))

    runtime = write_runtime(zones, kinds, dialogue)
    print("wrote %s" % os.path.relpath(RUNTIME_OUT, ROOT))
    for code, lang in runtime["languages"].items():
        print("  %-3s rooms=%-3d plaza=%d trial=%d dialogue=%d" % (
            code, len(lang["rooms"]), len(lang["plaza"]), len(lang["trial"]),
            sum(len(lang[k]) for k in GROUP_KEY.values())))
    return 0


if __name__ == "__main__":
    sys.exit(main())
