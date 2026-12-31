# Crash reports

When the game crashes, a window opens: what happened, when, on which graphics card, and the whole report. The player can copy it, open its
folder or close it. **Nothing is sent.** A report is a file in `gamedata\crash-reports` and leaves the PC only when the player copies or
attaches it. The window's Send Report button is there, but not hooked to anything until the developers decide where reports go: `send` in
`launcher/gui/crash_report_dialog.py` is the place for it. The newest 20 are kept.

## What is in it

- Date and time to the millisecond (local and UTC), how long the game had run, the build.
- The error and its address, the file it happened in, the thread, and whether shaders were compiling.
- The stack of every thread, the registers, memory in use and free, the Windows version, every loaded file with its version (graphics
  drivers and overlays are among them).
- What was added to the game (below).
- The game's log: all of it, or the first 1,000 and last 3,000 lines of a very long one.

Taken out: players' names, chat, lobby codes, the server, folders, the Windows user's name and what a player typed (park, team, skater,
demo and controller profile names). The names of what was added to the game stay (packs, plugins, models and their files, custom maps, skies,
fonts): they say what to look at. Only the kinds of log line in `_TECHNICAL` (`launcher/backend/crash_report.py`) keep their words, and of the lines about online
play the ones in `_ONLINE_KEPT`; any other becomes "(left out)". **Add a kind there only when none of its lines can show a player's name or
typed text.** There is no memory dump, because its bytes could hold any of those.

## Mods

    Mods: plugin some-pack 1.2.0; custom map Plaza; models some-outfit 1.0; other players' custom items (3)
    Crash went through: plugin some-pack
    Built-in mods on: graphics-overhaul, hud-style
    Also loaded: OBS

- **Mods** is what somebody added: the packs in the game's own folders, damaged ones too (one can crash the game before it is in the log), the
  custom map the game was in or on its way to, the custom sky, fonts, models that were drawn and the items of other players online. `none`: there
  was nothing. `not known`: there was no log and no pack. Installed maps that were not played do not count. More than 12 are cut short and stand
  whole under MODS.
- **Crash went through** is there when a plugin's own code is in the stack of the crashed thread (of the main one when the game stopped
  answering). That is strong evidence against the plugin. `Mods` alone only says what to try without.
- **Built-in mods on** are the game's own switches, not something added.
- **Also loaded** are overlays and tools that sat in the game.

## How it works

| Part | Does |
|---|---|
| `tools/deck_viewer/crash_report.cpp` (the game) | Writes the report on the thread that crashed, copies the log, starts `launcher.exe --crash-report FILE` |
| `launcher/backend/crash_report.py` | Joins report and log, takes personal details out, adds the mods, says in words what happened |
| `launcher/gui/crash_report_dialog.py` | The window |

- A crash that Windows ends at once (a damaged heap, say) leaves nothing from the game. A watcher, a second start of the same exe that only waits
  for the game's end, writes the report then. Without one (an older build) the launcher makes it from the exit code and the log, if the game was
  started from it. It waits two seconds for the watcher first, so one crash is one report and one window.
- Such a report has no stack. Windows' own record of the crash (Event Viewer, Application Error) usually has the file and the place, and the
  launcher adds them: `Crashed in: ucrtbase.dll+0x7286E (from Windows' own record)`.
- When no report can be made at all (a full disk, a folder that cannot be written) a message box says what happened.
- With no `launcher.exe` beside the game a message box says where the files are; the log's copy there still has names and folders in it.
- A `--hidden` run writes the report without the log and opens nothing. When the launcher started it (Reel, exports, imports, previews) its page
  says what happened and the launcher opens the window.
- A crash while the heap's or the loader's lock is held (inside `malloc`, or while a DLL loads) is written down, but Windows cannot start the
  window's program then. The launcher shows it when it started the game; else the report waits in the folder. The process ends within 15 seconds.

## Reading one (developers)

    python tools/crash_names.py REPORT.txt

puts function names behind the `skate 3.exe+0x...` addresses. It needs the address list of that very build: the linker writes `skate 3.map`
beside the exe and `tools/make_playtest.py` keeps it as `local/crash-maps/<build>.map.gz`. Keep that folder for every build you publish.
Another program's crash (`igvk64.dll+0x...`) shows where it surfaced; the first `skate 3.exe` line under it says what the game was asking for.
