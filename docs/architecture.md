# Architecture

## The idea

Terraformer is not a ROM hack. [snesrecomp](https://github.com/RetroPortingToolKit/snesrecomp)
runs the player's own ROM in a native program; almost all of the game is interpreted, two tiny
interrupt routines are translated ahead of time. We change the game in three ways, and most
features use all of them:

1. **Patches**: bytes in the *ROM image in memory* are replaced when a seed is loaded, and put
   back when it is not. The file of the player is never written
2. **Polls**: C functions that look at the RAM once per frame and change it
3. **Hooks**: C functions that run right before one instruction of the game (`mod_hook`)

```mermaid
flowchart LR
    subgraph Ours
        UI[Menu, trackers<br>terra_ui, terra_tracker ...]
        R[Generator<br>terra_rando]
        S[Seed reader<br>terra_seed]
        F[Features<br>terra_tower, terra_shop ...]
    end
    UI -- settings --> R
    R -- seeds/ID.txt --> S
    S -- what is where --> F
    F -- patches --> ROM[(ROM image)]
    F -- polls --> RAM[(RAM)]
    G[The game] -- hooks --> F
    G --- ROM
    G --- RAM
```

The generator and the running game meet only in the seed file. The generator reads nothing
but a clean copy of the ROM, which is why it also runs as a command line tool.

## What runs when

### Start

The order is easy to get wrong, because the window exists before the ROM does.

1. `window_base_width` → `TerraTrackerBaseWidth()` → `TerraUiLoadSettings()` reads
   `randomizer.ini`. **There is no ROM yet**: the list of start places is unknown, so
   `TerraRandoSettingSet()` takes any well-formed start
2. `GameInitialize()` in `game_rtl.c`: every `Terra...Install()` arms its hooks. Once
3. `on_machine_ready` → `TerraUiMachineReady()`: `TerraRandoInit()` gets a copy of the
   unpatched ROM, `TerraRandoCheckStart()` makes up for step 1, then `TerraWorldInit()` and
   `TerraNewGameApplySeed()`, the first patches

### Every frame

```mermaid
sequenceDiagram
    participant H as Host
    participant G as Game
    participant T as Terraformer
    H->>G: run one frame
    G-->>T: hooks, while it runs
    H->>T: AfterRunFrame (main.c): every ...Poll()
    H->>T: GameDrawPpuFrame (game_rtl.c)
    H->>T: TerraUiRenderGl, right before the swap
```

- **The order of the polls in `AfterRunFrame` counts.** `TerraMapsPoll` is first, as the
  others ask which map it is; `TerraNewGamePoll` second, as it may load another seed. Where a
  header says "after TerraTowerPoll", it means this list
- Polls also run on the title screen and while a map loads. Ask `TerraMapsCurrent() > 1`, or
  `TerraBoxFreeFrames()` if Ark has to be able to move
- While the menu pauses the game no frame is run, so no poll either; the drawing goes on
- Everything above is one thread. Two others exist: `terra_discord.cpp` keeps its line to
  Discord, and `terra_maptracker.cpp` draws pictures of rooms from the ROM

### Another seed

The number of the seed is in the RAM that the game saves (`terra_newgame.h`). Whenever it
changes, be it by a new game, a loaded save, a save state or the rewind, `TerraNewGamePoll()`
loads the file and calls `TerraNewGameApplySeed()`.

That function is **the one list of all modules that patch the ROM for a seed**. Every
`...Init()` in it has to do three things: put back what it changed for the last seed, do
nothing more if the new one does not ask for it, and give the same result when it is called
twice. The order counts where two touch the same bytes: `TerraStoryInit` comes before
`TerraTownInit`, `TerraTowerInit` before `TerraReviveInit`.

### A save state is loaded

Also on every step of the rewind: `GameStateLoaded()` in `game_rtl.c`. Any module that
compares this frame with the last one has to forget the last one here. `TerraRunStateLoaded()`
does it for the statistics.

## The files

Each `src/terra_<name>.h` begins with what the feature is and how the game does it by itself.

Three features are cut into parts, `terra_<name>_<part>.cpp`: the generator, the menu and the
trackers. What the parts share is in `terra_<name>_internal.h`, which begins with a list of them;
only the parts include it. Everybody else goes by `terra_<name>.h`.

| Part | Files |
|---|---|
| Host | `main.c` (hooks of the program, the list of polls), `game_rtl.c` (frame, hooks armed, save states), `terra_gl_swap.c`, `terra_speed.c`, `terra_region` (the game's check for a European console) |
| Seeds | `terra_rando` (generator: `_rom`, `_world`, `_start`, `_settings`, `_code`, `_places`, `_logic`, `_fill`, `_play`, `_text`, `_checks`), `terra_seed` (reader), `terra_newgame` (which save has which seed), `terra_select` (its screen), `terra_places` (names of all checks) |
| Places that give items | `terra_chest`, `terra_gift`, `terra_rock`, `terra_shop`, `terra_tower`, `terra_revive` |
| Story and quests | `terra_story`, `terra_skip`, `terra_star`, `terra_quest`, `terra_town`, `terra_bridge`, `terra_cliff`, `terra_flower`, `terra_grave`, `terra_king` |
| Items | `terra_state` (pack, gems, flags), `terra_pack` (when it is full), `terra_gear` (progressive gear), `terra_icon` |
| Enemies | `terra_scale`, `terra_enemy` |
| World | `terra_maps` (which map, warps), `terra_world` (overworld tiles) |
| Words on the screen | `terra_box` (the game's text box), `terra_msg` (messages at the edge), `terra_sign` |
| Picture and sound | `terra_wide`, `terra_look` (`terra_look_moves`: its table), `terra_music`, `terra_sound` |
| Menu | `terra_ui` (`_settings`, `_parts`, `_menu`, `_newgame`, `_seed`, `_cosmetics`, `_pages`, `_controls`, `_dev`, `_bug`), `terra_checklist`, `terra_editor`, `terra_testplan`, `terra_bug`, `terra_keys`, `terra_pad`, `terra_pause`, `terra_discord` |
| Trackers | `terra_checks` (what is open now), `terra_tracker` (`_items`, `_over`, `_arrange`, `_checks`, `_settings`), `terra_maptracker`, `terra_area` and `terra_room` (pictures of maps), `terra_window`, `terra_run` (statistics) |
| Help for developers | `terra_cop_trace`, `terra_file` (files that are replaced in one step) |

Beside `src/`: `recomp/*.cfg` names the hooks, `data/` has the names of maps and flags,
`tools/rando/` checks the generator, `tools/re/` reads the formats of the ROM, `scripts/` is
for change notes and packages, `tests/` needs no ROM.

## How an item gets to Ark

A chest, as the shortest example:

1. The generator writes `chest 001 4011`: the chest with flag `$001` holds item `$4011`, the box
2. `terra_seed.c` reads it; `TerraSeedChest(0x001, &item)` knows it from then on
3. Ark opens the chest. The hook at `$87:93F1` calls `TerraChestItem()` (`terra_chest.c`)
4. An item of the game goes the game's own way. One of ours (`TERRA_ITEM_IS_OURS`) means
   nothing to the game, so the hook has our text shown and `TerraOurItemFromChest()` does
   what the item does
5. The chest's own flag is what remembers it. `TerraItemCollected()` asks the place, not a
   list of found items: **who has an item is never stored twice**

## The logic exists twice, on purpose

The generator knows what can be reached with what and fills the seed by it (`terra_rando_places.cpp`,
`terra_rando_logic.cpp`). The location tracker asks the same code (`TerraRandoChecks()` in
`terra_rando_checks.cpp`), so both are right or wrong together.
`tools/rando/verify.py` was written without a line in common and plays every seed by its own
rules. When you change the logic, change both, and do not copy from one to the other: the
second opinion is the point.

## Known limits

- A few functions are still long: `TerraUiRenderGl`, `TerraUiHandleEvent` and `CosmeticsPage` in the
  menu, `Places` and `Fill` in the generator
- The thread that draws rooms reads the ROM image and the flags while the game runs. It is
  waited for before the ROM is patched (`MapTrackerRomChanges()`); the flags are read as they
  are, so a picture can be one change behind until it is drawn again
- Free ROM and RAM are handed out by hand, see [memory-map.md](memory-map.md). Nothing finds
  an overlap for you
- Until 0.24.2 a sale of wares 0x107-0x113 (magic shop of Yunkou) set the game's own flags
  0x707-0x713, and the other way round. They have 0x72C-0x738 now. A save from before cannot say
  which it was: such a ware is for sale again unless Ark has it and a seed has only one (`Move()`
  in `terra_shop.c`), and a soul in Zue that only a sale set free stays free
- The seed's number ends up in the save, the seed's file does not. A save without its file
  in `seeds/` plays as the unchanged game and says so
