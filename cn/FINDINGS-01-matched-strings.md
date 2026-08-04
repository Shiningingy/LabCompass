# Finding 01 — the complete matched-string surface

Read from the source at `35c9bad` (master, last commit 2022-03-07). This is step 2 of the
plan, and it **corrects the plan's central claim**, so read the corrections first.

---

## ★ Correction 1 — rooms are NOT identified by dialogue

The plan said: *"inside the lab every room is the same zone, so zone entry cannot tell rooms
apart; the tool leans on dialogue to work out where you are."*

**That is wrong.** Every lab room is its own zone with its own name, and the tool identifies
rooms purely from `You have entered X.`. Room names are composed from a **6 × 8 grid**:

```
prefix  Estate  Domain  Basilica  Mansion  Sepulchre  Sanitorium
suffix  Walkways  Path  Crossing  Annex  Halls  Passage  Enclosure  Atrium
```

→ 48 possible room names, e.g. `Estate Path`, `Basilica Annex`.

Names repeat within one labyrinth, so a name alone is ambiguous. The tool resolves that by
**connectivity, not dialogue** (`navigationcontroller.cpp:76-88`): it takes the rooms reachable
from where you might currently be, and keeps those whose name matches. One survivor →
position known; more than one → `currentRoomDetermined = false` and it waits.

Izaro dialogue drives the **fight phase**, a separate axis: lab started, Izaro battle started,
section finished, lab finished. It never identifies a room.

This matters because it moves the whole project: room detection is a **name-translation**
problem with a clean join key, not a free-text dialogue problem.

## ★ Correction 2 — the map data is external and stays English

The lab layout is **not** shipped and **not** fetched by the app. The user downloads the daily
map JSON from [poelab.com](http://www.poelab.com) and drags it onto the planner
(`Planner.qml:61`, `MapDropArea.qml`). Room identity is then a **string join** between the log
line and that file:

```cpp
// navigationcontroller.cpp:86
if (model->labyrinthData.getRoomFromId(*i).name == name)
```

poelab is an English community site. We do not control it, and it will keep emitting English
room names.

**Therefore: translate at the log boundary only.** Map the CN room name back to its canonical
English name inside `LogWatcher`, and every downstream consumer — the map file, the presets,
the route costs, the pathfinder, the UI — is untouched and stays mergeable with upstream.

Three downstream consumers would otherwise each need their own translation, and this is why
that is not needed:

| consumer | keyed by | file |
|---|---|---|
| room presets (minimap shapes, door locations) | English `roomName` | `common/resources/room-presets.json` |
| route cost heuristic | English prefix + suffix, split on space | `labyrinthdata.cpp:8-26` |
| trial-room test | `name == "Aspirant's Trial"` | `labyrinthdata.cpp:142` |

## ★ Correction 3 — build risk is lower than assumed

- It is **CMake**, not qmake (`CMakeLists.txt`, min 3.13). The plan named qmake.
- **No git submodules** — `vendor/` is committed in-tree (QtSuperMacros, HungarianAlgorithm,
  QtJsonSchema, QHotkey). Nothing to fetch, nothing to go stale.
- Qt5 modules required: `Core Gui Widgets Network Qml QuickWidgets QuickControls2 Test`.

---

## The complete string surface — 74 strings, one file

Everything lives in `common/src/worker/logwatcher.cpp`. Nothing else in the codebase reads
the log.

### Two log-line templates (regex)

```cpp
LOG_REGEX         ^\d+/\d+/\d+ \d+:\d+:\d+.*?\[.*?(\d+)\] (.*)$
ROOM_CHANGE_REGEX ^: You have entered (.*?)\.$
```

`LOG_REGEX` is likely language-independent — the timestamp is numeric and the `[INFO Client
NNNN]` bracket is matched with `.*?`. **`ROOM_CHANGE_REGEX` is English** and needs the CN
sentence template, including whatever CN uses for the trailing `.`.

### 22 dialogue lines, matched by whole-string equality

| set | count | effect |
|---|---|---|
| `START_LINES` | 3 | lab started — also **claims the client id** |
| `FINISH_LINES` | 6 | lab finished |
| `IZARO_BATTLE_START_LINES` | 8 | Izaro fight begins |
| `SECTION_FINISH_LINES` | 4 | section cleared |
| `PORTAL_SPAWN_LINES` | 1 | `: A portal to Izaro appears.` |

The speaker prefix `Izaro: ` is part of every matched string, so the CN speaker name is part
of the translation. `PORTAL_SPAWN_LINES` has no speaker — it is a system message.

### 50 zone names

48 composed room names, plus two literals:

- `Aspirants' Plaza` — **plural**, special-cased at `logwatcher.cpp:116`
- `Aspirant's Trial` — **singular**, `logwatcher.cpp:120`

(The map data labels its synthetic plaza room `Aspirant's Plaza`, singular. Harmless — that
room is matched by id `plaza`, never by name against a log line — but do not "fix" it into the
translation table.)

---

## Two traps, both now located precisely

### ⚠️ Trap A — the encoding is one hardcoded line

```cpp
// logwatcher.cpp:95
parseLine(QString::fromUtf8(line).trimmed());
```

If the CN client writes GBK/GB18030, every line is mangled before any matching happens. One
line to fix, but **it has to be answered by a real CN `Client.txt`** — nothing in the source
tells us. The logsimulator writes UTF-8 too (`logsimulator/src/application.cpp:58`), so it
needs the same switch to stay a faithful harness.

### ⚠️ Trap B — the room matcher assumes space-delimited two-word names

```cpp
// logwatcher.cpp:114-120
auto affixes = roomName.split(' ');
... (affixes.size() == 2 && LAB_ROOM_PREFIX.contains(affixes[0])
                         && LAB_ROOM_SUFFIX.contains(affixes[1]))
```

Chinese does not put spaces between words, so a CN room name splits into **one** token,
`affixes.size() == 2` is false, and the room falls through to the `else` branch — which emits
`labExit()`. **Every room entry would read as leaving the labyrinth.**

This is not a translation bug; it is a structural assumption. Swapping the two word lists for
Chinese ones does not fix it. The matcher has to become whole-name lookup against a set of the
48 names — which is also what produces the English name we need for the join, so the fix and
the translation are the same change.

---

## The harness — no game required

`logsimulator/` is a separate Qt app that **appends real log lines to `Client.txt`**:

```cpp
// logsimulator/src/application.cpp:54
QString("2018/01/01 00:00:00 0000000000 xxx [INFO Client %1] %2\n").arg(clientId, s);
```

It loads a poelab map file, lists its rooms, and lets you click one to emit
`: You have entered <name>.` — plus buttons for lab start, Izaro battle, section finish, lab
finish, plaza, hideout, and a deliberately-invalid room. It even simulates a second client id
for the multiclient path.

So the entire CN log path can be tested **without the game and without a CN client**, once the
simulator can write CN strings in the CN encoding. That is the test bed for this project.

There are also 8 committed map fixtures in `tests/data/` (4 difficulties × 2 days, 2018-01-09
and 2018-01-10) and a Qt Test suite covering labyrinth data loading and navigation.

---

## What GGPK has to supply

| need | count | table |
|---|---|---|
| room + trial + plaza zone names | 50 | `WorldAreas` |
| Izaro dialogue + portal message | 22 | `NPCTextAudio` (scope via `MonsterVarieties`/`NPCs`) |
| the `You have entered` template | 1 | **not in GGPK** — read it off a real CN `Client.txt` |

Neither table is in `parsing_tool/ggpk/tables.json` today — it is a deliberately item-focused
curated column list (ADR-0004). Extending it is step 3.

⚠️ Open question for step 3: the 48 room names may be stored **composed** in `WorldAreas`, or
assembled at runtime from two separate string lists (the tool's own 6 × 8 split hints at the
latter). If they are assembled, the CN word order and any joining character are a further
unknown, and a real CN `Client.txt` becomes the only reliable source.
