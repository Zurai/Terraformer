# How to ...

Recipes for the usual changes. Each ends with the [checks](testing.md) and a change note.

## Keep running seeds alive

A seed file made by an older version is loaded by the new one, and a save has the flags and
items of its time. So:

- **New behavior hangs on a line of the seed file.** `town full` or `world 2` are examples:
  an old file does not have the line and plays as it did
- A line that is unknown is skipped. A line that is known but wrong is reported
  (`TerraSeedBadLines()`) and skipped
- Flags, item numbers and keywords are never used again for something else
- If that is not possible, the change note says `runs: restart`, and it is talked about before
  anything is merged

The same name may give another seed after a change of the generator. That is fine: the
version is part of every seed code.

## Add a setting for new seeds

1. `terra_rando.h`: a field in `TerraRandoSettings`
2. A number in `enum SET_...` (`terra_rando_internal.h`) and its name in `kSettingName`
   (`terra_rando_settings.cpp`), both at the same place. Also in `terra_rando_settings.cpp`: the default in `TerraRandoDefaults()`; yes/no settings in `SettingSwitch()`,
   numbers and lists in `SmallSetting()`, anything else in
   `TerraRandoSettingGet()` and `TerraRandoSettingSet()`; what excludes what in
   `TerraRandoNormalize()`
3. The seed code packs every setting by itself if step 2 is one of the two functions. Else look
   at `TerraRandoCode()` and its counterpart in `terra_rando_code.cpp`. A code is only read by the version that made it
4. `terra_ui_newgame.cpp`: the group it belongs to (`ShuffleGroup()`, `StartGroup()` ...), with a tip. `randomizer.ini` and the spoiler log get it by
   themselves
5. `tools/rando/verify.py` if the logic depends on it. `--many` draws random settings; make
   sure that it draws yours

## Add a place that holds an item

1. Find out how the game gives the item: chest list, COP $54 or $60, a shop, something else
2. If it is none of those, write a line for it in `terra_seed.h` and `terra_seed.c`, and the
   module that reads it
3. `Places()` in `terra_rando_places.cpp`: the place, its door and what is needed to get there
4. `terra_places.c`: its name and area. (`tools/rando/names.py` takes over names that were
   changed in the game)
5. `verify.py`: where it is and what it needs, **from what you know of the game and not from
   step 3**
6. `TerraItemCollected()` and `terra_checks.cpp`: how the tracker sees that it was taken

## Add an item the game does not know

Ours are numbers from `$4000` on (`terra_seed.h`). It needs a name (`TerraItemName`), a text
when it is found (`TerraOurItemMessage`), a picture (`terra_icon.cpp`), something that happens,
and a way to tell from the places whether Ark has it (`TerraItemCollected`). Do not store it a
second time.

## Add a hook

A hook runs a C function before one instruction of the game.

1. `recomp/bank<xx>.cfg`: say in a comment what stands there, then
   ```
   mod_hook        93F1 TerraChestItem
   ```
   With `mod_hook_target <from> <to>` it may also continue somewhere else
2. Run `tools/regen.sh` and build
3. The function:
   ```c
   uint32 TerraChestItem(CpuState *cpu, uint32 pc24)
   {
       cpu->A = ...;       /* the instruction sees it */
       return 0;           /* go on here; or a declared target */
   }
   ```
4. Arm it in the module's `...Install()`: `snes_mod_hook_arm(0x8793F1u, true);`

All the rules are in `snesrecomp/docs/MOD_HOOK.md`. A poll is simpler; take a hook only if a
frame later is too late.

## Add a module

1. `src/terra_name.h`, beginning with what it is for and how the game does it, and
   `src/terra_name.c`; enter it in `CMakeLists.txt`
2. Where it is called from, see [architecture.md](architecture.md#what-runs-when):
   - arms hooks: `...Install()` in `GameInitialize()`
   - patches the ROM for a seed: `...Init()` in `TerraNewGameApplySeed()`. It must be able to
     take everything back
   - does something every frame: `...Poll()` in `AfterRunFrame()`
   - compares two frames: `...StateLoaded()` in `GameStateLoaded()`
3. Its flags and ROM go into [memory-map.md](memory-map.md), the names of the flags into
   `data/flags.txt` (then `python tools/re/flags.py ROM`), its row into architecture.md

## Show a text in the game

`TerraBoxSay()` for something that just happened, as soon as Ark can move. `TerraStoryEncode()`
turns text into the game's letters; its header lists the codes for colors, lines and pages. A
line holds about 20 letters. Look at it in 4:3, 16:9 and wider.

## Write a file

Settings, statistics, notes: `TerraFileBegin()` and `TerraFileCommit()`. They write beside the
old file and replace it at the end, so a crash leaves the old one. What belongs to a seed or a
save goes into `TerraSeedRunDir()` or `RtlSaveRoot`, never to a fixed path: a loaded test
would overwrite the player's own.
