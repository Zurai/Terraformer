# Testing

| | Needs a ROM | Where |
|---|---|---|
| Linters, file checks, unit tests, Windows build | no | GitHub, and with you |
| Seeds | yes | only with you |
| The game itself | yes | only with you |

GitHub has no ROM and never will. A green pull request therefore says that the code is sound,
not that a seed can be won. **Say in the pull request which of the ROM checks you ran.**

## What GitHub checks

[.github/workflows/checks.yml](../.github/workflows/checks.yml) runs for every pull request
and every push to `main` and the build branches:

| Job | What | The same with you |
|---|---|---|
| Files and change note | no ROM data or files of a player, `VERSION` and `TERRA_RANDO_VERSION` agree, the branch brings a change note | `python scripts/check_tree.py` and `python scripts/changelog.py check --base build-<n>` |
| Linters | Python and shell scripts | `ruff check` and `shellcheck --severity=warning scripts/*.sh tools/*.sh` |
| Tests | unit tests on Linux, with the address and undefined behavior sanitizers | see below, without the sanitizers on MinGW |
| Windows build without a ROM | everything compiles and links, without a warning in `src/terra_*` | [building.md](building.md#without-a-rom) |
| All checks | the four above passed | |

"All checks" is what the rules of `main` and `build-*` ask for: without it GitHub merges
nothing there, and it refuses direct pushes. A new job counts once it is in the `needs` of
that one; the settings of the repository stay as they are.

`check_tree.py` looks at the files git knows: `git add` new ones first.

## Unit tests

```sh
cmake -S tests -B build-tests -G Ninja
cmake --build build-tests
ctest --test-dir build-tests --output-on-failure
```

They cover what works without the game: reading seed files (`test_seed.c`), settings and seed
codes (`test_settings.cpp`), replacing files (`test_file.c`), and the scripts
(`test_tools.py`). `tests/check.h` has the one macro they use. To look for bad lines in a seed
file, run `test_seed FILE`.

A bug in this part of the code is fixed together with a test that fails without the fix.

## Seeds

```sh
cmake --build build --target terra_rando terra_play
mkdir -p /tmp/seeds && cd /tmp/seeds       # both write files into the current folder
terra_rando ROM --many 1000 | python .../tools/rando/verify.py ROM --expect 1000
terra_play ROM 500
```

- `verify.py` plays every seed by its own rules, see
  [architecture.md](architecture.md#the-logic-exists-twice-on-purpose). `--expect` makes it
  fail when fewer seeds arrive than were ordered, e.g. because the generator stopped
- `terra_play` plays them by what the location tracker says, and fails if that leads nowhere
- A change that should not touch the seeds: make 150 with the old and the new generator and
  compare the files. They have to be identical

## The game

Use a **copy** of your play folder: saves, `config.ini` and `randomizer.ini` are written. In the
copy's `config.ini` set `Volume = 0` if you run many.

### Scripts

`Terraformer.exe --no-launcher --script FILE ROM` plays a script, with
`SNESRECOMP_WINDOW_HIDDEN=1` without a window. One command per line, `#` starts a comment:

| Command | |
|---|---|
| `wait N` | N frames |
| `press BUTTON N` | holds it for N frames, e.g. `press right+b 30` |
| `loadstate N`, `savestate N` | slot N |
| `reset` | the console's button |
| `turbo on`, `turbo off` | as fast as possible |
| `poke ADDR BYTES` | writes once, e.g. `poke 65D 0200`; `pokefor ADDR BYTES N` for N frames |
| `until ADDR == VALUE N` | waits for a byte, N frames at most; also `!=`, and `until16` for a word |
| `dump NAME` | memory and picture, into `SNESRECOMP_DUMP_DIR` |
| `screenshot`, `quit` | |

Addresses and values are hex, addresses count from `$7E:0000`. Two runs of the same script are
not the same to the byte, as the game's random numbers depend on timing. Compare what you look
for and not the whole memory.

### Does an old run go on?

Load a save state and its seed file from the last release in the new build and play through the
place that changed. "It loads" is only enough if nothing about flags, items or rooms changed.

### Look at it

Text boxes, shops, icons and everything else on the screen: in 4:3, 16:9 and a window that is
wider still, also at the left and right edge of a map.

## Dev switches

Environment variables, read at the start. Hex unless it says otherwise.

| Switch | |
|---|---|
| `TERRA_SEED=FILE` | this seed for every game, whatever the save says |
| `TERRA_NEW_GAME=normal` or a name or a code | answers "Select Game" |
| `TERRA_ENTER_SEED=CODE` | stands in for the clipboard in "Enter Seed" |
| `TERRA_CHEST_ITEM=ITEM`, `TERRA_GIFT_ITEM=ITEM` | every chest or gift holds it |
| `TERRA_GIVE_ITEMS=7C,3F` | puts them into the pack once |
| `TERRA_SET_ITEMS=4F,5D` | with the warp tour: they are in the pack, the last one in hand |
| `TERRA_SET_FLAGS=074,-1AF,905` | with the warp tour: sets flags, `-` clears one, `9xx` is crystal xx |
| `TERRA_WARP_TOUR=101,257` | goes from map to map; decimal, or `map@x:y:dir:mode` |
| `TERRA_ENEMY_SWAP=257:1E` | other enemies, see `terra_enemy.h`; `TERRA_ENEMY_LIST=1` lists them |
| `TERRA_SCALE=0`-`3` | scaling of enemies, as in the seed's `scale` line |
| `TERRA_SINK=25` | these continents stay under water |
| `TERRA_MUSIC=SONG` | always this one |
| `TERRA_SAY=TEXT` | says it on every map |
| `TERRA_WIDE=0` or `1` | 4:3 or 16:9 |

Logs: `TERRA_DEV_LOGS=1` (maps and flags), `TERRA_CHEST_LOG=1`, `TERRA_COP_TRACE=new` or `all`,
`TERRA_MUSIC_LOG=1`. All but the last are under Dev Tools > Logs as well.

Pictures: `TERRA_WIDE_SHOTS=FOLDER` the whole wide picture of every map, or every n frames with
`TERRA_WIDE_EVERY=n`; `TERRA_WINDOW_SHOTS=FOLDER` the windows of the trackers.

The menu: `TERRA_UI_OPEN=1` opens it, `TERRA_UI_TOUR` goes through all pages and its relatives
(`TERRA_UI_TOUR_...`, `TERRA_MAP_TOUR`) click and type. They are explained beside their
`getenv` in `terra_ui.cpp`, `terra_ui_menu.cpp` and `terra_maptracker.cpp`. `TERRA_TEST_LOAD`, `_WAIT` and `_BACK`
belong to the test plan (`terra_testplan.h`), `TERRA_DISCORD` to `terra_discord.h`.
