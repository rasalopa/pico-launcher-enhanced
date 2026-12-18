# Game Data File
Pico Launcher Enhanced stores per-game data (favorites, launch counts, play time, save slots and their names, languages; see [Enhanced.md](Enhanced.md)) in `/_pico/gamedata.json`. This document specifies the format for external tool authors.

Regular users never need to edit this file. Deleting it simply resets all favorites, statistics and save names.

## Example
```json
{
  "games": {
    "Some Game.nds": {
      "gameCode": "ABCE",
      "favorite": true,
      "completed": true,
      "launchCount": 12,
      "playSeconds": 20412,
      "lastPlayed": "2026-07-16 21:03",
      "path": "/Games/nds/Some Game.nds",
      "saveSlot": 2,
      "gameLanguage": 1,
      "saves": {
        "0": {
          "lastPlayed": "2026-07-02 18:15"
        },
        "2": {
          "name": "Nuzlocke",
          "lastPlayed": "2026-07-16 21:03"
        }
      }
    },
    "tetris.gb": {
      "launchCount": 2,
      "lastPlayed": "2026-07-10 18:40",
      "path": "/Games/gb/tetris.gb"
    }
  },
  "sessionGame": "Some Game.nds",
  "sessionGameCode": "ABCE",
  "sessionStart": "2026-07-16 21:03"
}
```

## The `games` object
Each key in `games` is a file name (not a path). All keys inside an entry are optional. The launcher omits any key holding its default value:

| Key | Type | Written when | Meaning |
|---|---|---|---|
| `gameCode` | string | non-empty | Internal game code from the NDS/GBA header, stored as information only: it is never used to identify an entry. Written when it is printable ASCII and not the `####` toolchain placeholder (homebrew ROMs often carry garbage or the placeholder there). |
| `favorite` | bool | `true` | Marked as favorite. Absent means not a favorite; `false` is never written. |
| `completed` | bool | `true` | Marked as completed (finished). Absent means not completed; `false` is never written. |
| `countStats` | bool | `false` | `false` leaves the game out of the play statistics: its launches add no launch count, play time or last played date, as with `launchTracking` off, and it is left out of the statistics panel, the recently played panel, the play time of the favorites panel and the star of the most launched game, figures recorded before included. Its favorite and completed marks still count. Absent means `true`; the launcher sets it only by keeping what it read. |
| `launchCount` | number | > 0 | How many times the game was launched. |
| `playSeconds` | number | > 0 | Play time in seconds, measured while the game runs (see below). |
| `playMinutes` | number | > 0 | Play time in minutes from older versions, which timed a session until the next launcher boot. Kept as it was, but no longer added to or shown. |
| `lastPlayed` | string | non-empty | `"YYYY-MM-DD HH:MM"`, 24-hour clock. Lexicographic order equals chronological order, so tools can sort these as plain strings. |
| `path` | string | non-empty | Full path of the file at its last launch. Used by the recently played panel to navigate back to the game. |
| `saveSlot` | number | 1 to 9 | The save the game was started on last time, `<game name>.sav<N>`; the save picker opens on it (see [Save slots](Enhanced.md#save-slots)). Absent means slot 0, the regular save; a value above 9 is read as 0. |
| `gameLanguage` | number | 0 to 7 | The language the game starts in: the DS firmware's language number, as in Pico Loader's `gameLanguage`, so 0 Japanese, 1 English, 2 French, 3 German, 4 Italian, 5 Spanish, 6 Chinese, 7 Korean. Absent means the console's language; any other value is read as absent. |
| `saves` | object | a save has a name or a date | One member for each save with either, keyed `"0"` (the regular save) to `"9"` (`<game name>.sav9`); other keys are dropped. `name` is the name PicoDex gave the save, which the save picker shows in place of Main save or Save N. `lastPlayed` is when the game was last started on that save, in the format of the entry's `lastPlayed`; the picker shows its day and month. |

Dates are written only for games with extra saves or with `saves` already, and not while `launchTracking` is `false`; dates written before stay. While none of a game's saves has a date, as in files from v1.11.0 and earlier, the first launch that writes one also gives the save named by `saveSlot` the entry's `lastPlayed`. If the game was started with `launchTracking` off in between, that date can belong to another save. Starting a game on + New save or New save drops what was stored for that slot, which belonged to a deleted save, also with `launchTracking` off.

An entry whose `favorite` and `completed` are both false, that has no `countStats`, whose `launchCount`, `playSeconds` and `playMinutes` are all 0 and that has no `saveSlot`, no `gameLanguage` and no `saves` is pruned on the next write. Deleting a game through the launcher also removes its entry.

## Session keys (root level)
While a play session is open, the root object holds:

| Key | Written when | Meaning |
|---|---|---|
| `sessionGame` | session open | File name of the launched game. |
| `sessionGameCode` | session open and code known | Its game code. |
| `sessionStart` | session open | Launch time, `"YYYY-MM-DD HH:MM"`. |

A session opens when a game is launched and closes at the next launcher boot, which removes the session keys. With Pico Loader Enhanced, a DS game that is left with the in-game exit hands the launcher the frames it ran, counted by the game itself, so time the console spends asleep is not in them. On boot the launcher adds them to the game's `playSeconds`. A session that ends by switching the console off, a game without the in-game exit, or the official Pico Loader adds nothing.

With `launchTracking` set to `false` in `settings.json`, a launch writes nothing here, and a session still open from before the switch is removed on the next boot without being credited. A save slot is still written when it changes, since the player picked it, and so is what a new save clears in `saves`.

## Identity
**An entry belongs to one ROM file, and the file name is its identity.** Favorites, completed marks
and play statistics all follow the file. Comparison is case-insensitive.

- Two copies of the same game keep separate entries, with separate favorites and separate play time.
  A ROM hack and its base game never share data either, even though they share a game code.
- `gameCode` is stored as information only. It is never used to look an entry up.
- **Renaming a ROM starts it over**: the launcher sees a different file, so the old entry stays behind
  (unused) and the renamed file begins with no favorite and no history.
- Moving a ROM to another folder keeps its data, since the file name does not change, and the browser
  filter keeps working immediately. Its stored `path` still points at the old location until the game is
  launched or re-marked, and until then the favorites panel leaves it out (the panel needs a path that
  resolves).

Earlier versions resolved entries by `gameCode` first and re-keyed them to whatever file was used last.
That made a game's heart appear on every copy while the browser filter, which only ever sees file
names, could not match them, so filtering by favorites could come up empty. Worse, marking such a
file toggled the flag on the *other* copy's entry instead of creating its own.

## Limits
**A file name can be up to 255 bytes**, the longest name the launcher reads from the card. A file
whose name needs more than that, or is 255 characters long, is listed under its short 8.3 name and
tracked by it. A key longer than 255 bytes is skipped when the file is loaded, and it is gone at
the next save.

Versions up to v1.11.0 stored names of up to 96 bytes. From v1.5.0 they skip a longer key the same
way; v1.4.0 and older cut it to 96 bytes.

Other values longer than these are truncated (lengths in bytes, so accented characters count double):

- entry key / `sessionGame` (file name): 255 (a longer entry key is skipped, see above)
- `gameCode`: 8
- `lastPlayed` / `sessionStart`: 20
- `path`: 256

A save's `name` longer than 60 bytes, or its `lastPlayed` longer than 16, is skipped instead, and is gone at the next save. PicoDex takes up to 20 characters for a name.

Years in `lastPlayed` are written as `20YY`.

## Rules for external tools
- **Unknown keys are not preserved.** The launcher rewrites the whole file on every change and serializes only the keys listed above. Do not store tool-specific data in this file.
- The file is pretty-printed JSON and is replaced in full on every save. Entry order is not meaningful and not preserved.
- **Saves are atomic.** The launcher writes `/_pico/gamedata.tmp` and renames it over `gamedata.json`
  only once it is complete, so losing power mid-save leaves the previous file intact. On the next boot a
  leftover `gamedata.tmp` is deleted when `gamedata.json` is present, but **promoted to
  `gamedata.json` when it is missing**: a crash between the two steps would otherwise leave the temp
  file as the only surviving copy. Do not delete it blindly.
- **If the file cannot be parsed, the launcher refuses to save for the rest of that session** and logs
  the error, rather than overwriting your data with the little it managed to read. Fix or remove the
  file to start saving again. (Earlier versions overwrote it, so a tool writing invalid JSON wiped
  everything.)
- Duplicate `gameCode` values are fine: entries are never merged by code. Entry keys (file names)
  must be unique, which JSON already guarantees.
- The launcher reads the file one game at a time, so the only limit on its size is the DS's
  memory. Each game takes about 575 bytes once loaded, and with 3000 games about 750 KB are still
  free. On a DS Lite 3000 games load in about 2 seconds and save in under one. If the games do not
  fit, the launcher starts without them and does not save over the file, as with a file it cannot
  parse.
