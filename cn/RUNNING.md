# Running LabCompass

## Build and package

```powershell
cd <workspace>\LabCompass
.\build.ps1        # -> ..\build\app\app.exe   (needs Qt on PATH to run)
.\package.ps1      # -> ..\dist\LabCompass\LabCompass.exe   (self-contained, ~106 MB)
```

Use the packaged folder. `build\app\app.exe` will not start on its own — it needs
`Qt\5.15.2\mingw81_64\bin` on `PATH` for its DLLs. `dist\LabCompass\` carries everything and
can be copied anywhere, including to a machine with no Qt at all.

⚠️ **`package.ps1` passes `--debug` to windeployqt on purpose.** aqtinstall's MinGW build ships
split `.debug` symbol files, and windeployqt's PE sniffing reads every plugin as a debug build;
with `--release` it filters them all out and dies with *"Unable to find the platform plugin"*
while `qwindows.dll` is sitting right there. The deployed DLLs are the ordinary release ones —
only the flag is a lie.

## Using it

1. **Start the game.** LabCompass finds the client by its window, so launch order does not
   matter, but it can only detect a *running* client. It only ever reads
   `logs/Client.txt` — [GGG have said this is fine](https://i.imgur.com/Es321K1.png).
2. **Start `LabCompass.exe`.** A small overlay header appears; it also sits in the tray.
   Confirm it found the client — `%APPDATA%\FutureCode\LabCompass\log.txt` should say
   `Client auto-detected at <your install>`. If not, set the path by hand in Options.
3. **Get today's lab notes** from [poelab.com](https://www.poelab.com). The download link is
   *below* the map image, and there is one per difficulty (Normal / Cruel / Merciless / Uber).

   ⚠️ **This is manual — the app never fetches anything.** The only network call in the entire
   codebase is to `api.github.com` for the version check; there is no poelab client.
4. **Drag the file onto the Planner window.** The full map appears.

   You only do steps 3–4 **once per day**, not once per launch. The map is cached to
   `%APPDATA%\FutureCode\LabCompass\lastLoaded.map` and reloaded automatically at startup while
   the date still matches (`Application::restorePreviouslyLoadedMap`).

   ⚠️ That date is **UTC**, and `DateChecker` re-reads it every second, so the lab rotates
   mid-evening on a China clock rather than at local midnight — and the app will drop the
   cached map at that moment, mid-session.
5. **Click rooms to mark them as targets** (⭐ mode). You do not choose an order — it solves
   the route itself, including which golden keys to pick up and which doors they open, and it
   re-plans every time you change room. The 📍 mode sets your current room by hand, for when
   detection loses you.
6. **Run the lab.** The compass shows the current room's exits and contents, and the
   instruction list tells you which exit to take next.

## If the compass does not follow you

Check `%APPDATA%\FutureCode\LabCompass\log.txt` first — it is UTF-8 and it now says what
client detection did.

| symptom | cause |
|---|---|
| `Client auto-detection found no window of class POEWindowClass` | the game is not running, or is on another desktop. Set the path manually in Options. |
| room never updates | the loaded map is not today's, or is the wrong difficulty |
| position lost after a room | two rooms in the map share a name and connectivity has not yet disambiguated. Use 📍 to set the current room. |

## What is CN-specific

Nothing you have to configure. Every supported language is matched at once — the string sets
are disjoint across scripts, so there is no language setting and nothing to get wrong. See
[FINDINGS-02](FINDINGS-02-cn-strings.md).
