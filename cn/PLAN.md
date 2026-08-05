# LabCompass — CN client support

Fork of [yznpku/LabCompass](https://github.com/yznpku/LabCompass) (GPL-3.0, Qt/C++),
unmaintained since 2022-03-07. Goal: make it work against the Chinese client.

**Status: steps 1–5 done. CN room and dialogue detection works.** Verified three ways: 71/71
unit tests, a replay of a real 403 MB CN client log (2050 room entries across all 24 rooms,
where the old code detected zero), and the running app logging `LogLocale loaded: 49 room
names`.

Read [FINDINGS-01](FINDINGS-01-matched-strings.md) and [FINDINGS-02](FINDINGS-02-cn-strings.md)
before touching anything — between them they corrected this plan's central claim and three
further assumptions.

---

## Layout

```
lab-compass-fork/
  LabCompass/     the clone (upstream master @35c9bad + 3 build repairs, uncommitted)
  Qt/             self-contained Qt 5.15.2 + MinGW 8.1 — delete to undo
  .venv/          aqtinstall + cmake 3.31.6 + ninja
  build/          cmake build dir
  build.ps1       configure + build (-Clean to wipe)
```

Nothing was installed system-wide. `build.ps1` puts the toolchain on `PATH` itself.

```powershell
.\build.ps1                  # -> build/app/app.exe, logsimulator.exe, tests/tests.exe
cd build\tests; .\tests.exe  # 40/40 passing
```

`app.exe` needs `Qt\5.15.2\mingw81_64\bin` on `PATH` for its DLLs.

---

## Why it does not work on CN

`common/src/worker/logwatcher.cpp` reads `logs/Client.txt` and matches **English strings** —
**74 of them, and that one file is the entire surface**. Two axes:

1. **Zone entry** — `: You have entered X.` identifies the room. Room names are composed from
   a 6 × 8 prefix/suffix grid (48 names), plus `Aspirants' Plaza` and `Aspirant's Trial`.
2. **Izaro dialogue** — 22 whole-line matches driving the **fight phase** (lab started, battle
   started, section cleared, lab finished, portal spawned). It does **not** identify rooms.

### ★ The finding that shapes the whole project

The lab layout comes from **poelab.com in English** — the user drags the daily map JSON onto
the planner. Room identity is a plain string join between the log line and that file
(`navigationcontroller.cpp:86`). We do not control poelab and it will stay English.

**So translate at the log boundary only.** Map the CN room name back to its canonical English
name inside `LogWatcher`, and the map file, the room presets, the route costs, the pathfinder
and the UI are all untouched — the fork stays small and stays mergeable with upstream.

---

## Ordered plan

1. ~~**Clone and build unmodified.**~~ **DONE.** Three build repairs were needed; see below.
2. ~~**Enumerate every matched string.**~~ **DONE** — [FINDINGS-01](FINDINGS-01-matched-strings.md).
3. ~~**Extract `WorldAreas` + `NPCTextAudio`.**~~ **DONE** via the fork's own curated spec,
   [data/ggpk-tables.json](data/ggpk-tables.json). `WorldAreas.Name` stores the **composed**
   name, so the runtime-assembly worry was unfounded.
4. ~~**Get a real CN `Client.txt`.**~~ **DONE** — the client is installed and the log is live.
   **It is UTF-8**, so `QString::fromUtf8` stands unchanged.
5. ~~**Replace the hardcoded strings with a locale data file** and rework the room matcher.~~
   **DONE** — `common/src/loglocale.{h,cpp}` + the generated `:/locale.json`.
6. ~~**Teach the logsimulator to emit CN.**~~ **DONE** — language picker in its UI, strings
   from `LogLocale`, guarded by an emit-then-match round trip over every room in every
   language.
7. **Confirm the CN client's window class.** `findGameClientPath()` looks for `POEWindowClass`
   (`logwatcher.cpp:158`); if the CN build differs, auto-detection silently fails and the path
   must be set by hand. ⚠️ **Needs the game running.** With the client open:
   ```powershell
   Add-Type @'
     using System; using System.Runtime.InteropServices;
     public class W {
       [DllImport("user32.dll", CharSet=CharSet.Ansi)]
       public static extern IntPtr FindWindowA(string cls, string name);
     }
   '@
   [W]::FindWindowA("POEWindowClass", $null)   # non-zero => auto-detect works unchanged
   ```
   If it returns 0, the fallback is already fine: set the client path by hand in Options.
8. **UI text last.** Nothing depends on it.

## Build repairs (uncommitted in `LabCompass/`, 3 files)

| file | why |
|---|---|
| `common/CMakeLists.txt` | link `psapi` — `GetModuleFileNameExA` is an undefined reference on MinGW 8.1 |
| `tests/CMakeLists.txt` | drop `WIN32` from the tests target so it has a console |
| `tests/src/main.cpp` | ★ QTest's default logger is **silent** on this toolchain; log per-suite to files and echo to stderr. Also returns the real failure count — upstream returned 0 unconditionally for 3 of the 4 suites |

## The CN change (5 files)

| file | what |
|---|---|
| `common/src/loglocale.{h,cpp}` | **new.** Loads `:/locale.json`; matches **all languages at once**, so there is no language setting to get wrong. Returns the canonical **English** room name |
| `common/src/worker/logwatcher.cpp` | all hardcoded strings removed; whole-name room lookup replaces the space-split grid test |
| `common/resources/locale.json` | **generated** by `tools/build_locale.py`; registered in `common.qrc` |
| `tests/src/tests/loglocale/` | **new.** 31 cases over real client strings, incl. the two-CN-name room and the non-lab lookalikes |
| `app/src/application.cpp` | constructs the singleton and **logs loudly** if it fails to load |

⚠️ The file is `loglocale.h`, not `locale.h`: `src/` is on the include path, so a file named
`locale.h` gets picked up by libstdc++'s `<clocale>` → `<locale.h>` and the C++ standard library
fails to compile. A rename, not a workaround.

### Verifying

```powershell
.\build.ps1 ; cd build\tests ; .\tests.exe        # 71/71
python tools\replay_log.py --trace 16             # replay a real CN log
```

`tools/replay_log.py` re-implements the matcher independently and runs it over the real
`Client.txt`. That matters: the unit tests and the locale table come from the same source, so
green tests only prove self-consistency. The replay proves the table matches what the client
actually writes — 2050 room entries across all 24 rooms, and a lab run that reconstructs as
plaza → start → rooms → trial → Izaro → section → … → finish.

Also: CMake 4.x refuses `vendor/QHotkey`'s `cmake_minimum_required`. Pinned to **3.31.6**
rather than patching vendored upstream source.

## The two traps, now located precisely

- ⚠️ **Encoding is one line** — `logwatcher.cpp:95` `QString::fromUtf8`. If CN writes GBK,
  every match fails before localisation is even reached. The logsimulator writes UTF-8 too
  (`logsimulator/src/application.cpp:58`) and needs the same switch.
- ⚠️ **The room matcher assumes space-delimited two-word names** —
  `roomName.split(' ')` then `affixes.size() == 2` (`logwatcher.cpp:114-120`). Chinese has no
  spaces, so a CN room name yields one token, the check fails, and the room falls through to
  `labExit()`: **every room entry would read as leaving the lab.** Structural, not lexical —
  translating the word lists does not fix it. It has to become whole-name lookup against the
  48 names, which is also what yields the English name for the join.

## The test bed — no game required

`logsimulator/` is a second Qt app that **appends real log lines to `Client.txt`**
(`application.cpp:54`), loads a poelab map, and lets you click through rooms and Izaro phases.
So the whole CN log path is testable without the game and without a CN client — once the
simulator can write CN strings in the CN encoding.

Plus 8 committed map fixtures in `tests/data/` and a 40-test Qt Test suite.

## Open questions

- Does the CN client log the Izaro dialogue at all? If not, phase detection is not a
  translation problem and needs a different approach. **Step 4 answers it.**
- Which CN client — 腾讯 (国服) or the Garena/TW build? Different install paths, possibly
  different log formats.
- `findGameClientPath()` looks for window class `POEWindowClass` (`logwatcher.cpp:158`) — need
  to confirm the CN client uses the same one, or client auto-detection breaks.

## Constraints carried over

- GPL-3.0 upstream, so the fork stays GPL-3.0.
- Never hand-write zh. Pull from GGPK joined on `Id`.
- **Separate project** from the filter — shares the GGPK extraction pipeline and nothing else.
