# Terraformer

A randomizer for **Terranigma** (Super Nintendo, European English version) that
runs as a native Windows program. It is not a ROM patch: the program runs your
own ROM and builds the randomizer into it, with an in-game menu, item and
location trackers and seeds that are made inside the game.

Built on [snesrecomp](https://github.com/RetroPortingToolKit/snesrecomp).

**Questions, feedback or someone to race?** [Join the Discord](https://discord.gg/Yfazxz7Ts3).

> **Early test version.** Expect bugs and rough edges. The logic is checked by
> tools over thousands of seeds, but much less by hand.

> **You need your own copy of the game.** No ROM is included, neither here nor
> in any release. This project is not affiliated with Square Enix or Quintet.

## Requirements

- Windows 10 or 11, 64 bit, with OpenGL
- Your own ROM of **Terranigma (Europe)**, the English version

  | | |
  |---|---|
  | Size | 4 MiB, without a copier header |
  | CRC32 | `974523ff` |
  | SHA-256 | `93ba50d853e98e1ca227a2ca72389c0e3ac18d6b50c946b3f618c16c2d3edd38` |

  Other versions (German, French, Spanish, Japanese, hacks) are refused.
- A controller or a keyboard

## Quick start

1. Download `terraformer-<version>-windows-x64.zip` from
   [Releases](../../releases) and unpack it into a folder you can write to
   (not `Program Files`).
2. Start `Terraformer.exe`. The program is not signed, so Windows
   SmartScreen may ask: *More info*, then *Run anyway*.
3. In the launcher, click **Browse For ROM**, pick your ROM and click **Play**.
   The ROM is remembered for the next start.
4. In the game, press Start at the title and choose an empty save slot. The
   **Select Game** screen appears: pick **New Seed** (**Enter Seed** for a code
   you were given, **Normal Game** for the unchanged game) and press A.
5. Enter a name and play.

To change the randomizer settings, do it **before** step 4: open the menu
(**Insert**, the key left of `1`, or the right stick button) and go to
*Randomizer > New games*. Every save keeps its own seed and settings. To play
the same game as someone else (e.g. for a race), use the same version and the
same code: *Generate seed* there makes one, *Copy seed* in *Randomizer > This
game* gives the one of the running game, and *Enter Seed* starts it. The code
holds the settings, too.

## The goal

Find the Starstones (five by default), hold them up in front of the skulls in
Dryvale, then use the last switch in the Labtower: the airship takes Ark to the
finale. The number of Starstones can be changed, and the way through Dryvale can
be skipped.

## Controls

| Game button | Keyboard | Controller |
|---|---|---|
| D-pad | Arrow keys | D-pad or left stick |
| A / B | X / Z | as on the SNES |
| X / Y | S / A | as on the SNES |
| L / R | C / V | L1 / R1 |
| Start / Select | Enter / Right Shift | Start / Back |

| Hotkey | Keyboard | Controller |
|---|---|---|
| Menu | Insert or the key left of `1` | right stick button |
| Save state menu | Home | left stick button, or Select + R |
| Bug report | Delete | free to assign |
| Rewind | F12 | Select + right stick button |
| Fast forward (hold) | Tab | |
| Load / save state 1-10 | F1-F10 / Shift+F1-F10 | |
| Full screen | Alt+Enter | |

All hotkeys can be changed under *Settings > Shortcuts*, the game buttons under
*Settings > Controls*.

## Features

### Randomizer

- **Seeds are made in the game**, with a spoiler log (*Randomizer > This game*)
- **Shuffled**: chests, tower rewards, Magirock crystals, NPC gifts, shops
- **Jetty in Greenland** (optional): the ship lands there; else the gull flies to it with birds and wind
- **The world as items**: the continents, Mu and Polynesia rise from the sea
  when found; the portal between Underworld and surface, the box (the game's menu), the ship and
  the airplane have to be found
- **Revivals as items**: plants, birds, wind, animals and humans; what they
  would open stays closed until then
- **Key items** in the pool, from the Giant Leaves to the Sewer Key, and five
  items that only quests ask for (Mushroom, Red Scarf, ...)
- **Random start**: begin at one of many places of the world
- **Shopsanity** (on by default): every weapon and armor for sale is a check,
  optionally all rings and pins of the magic shops; random, fair or original
  prices
- **Progressive weapons and armor** (optional); the RocSpear stays an item of its own
- **Exclude checks** (*Randomizer > Exclude checks*): checks you do not want to
  do only hold a small filler, and the location tracker leaves them out
- **Town growth**: the quests that make the towns grow, and what the grown towns
  have, can be part of the seed; or the towns are grown from the start
- **Enemizer** (experimental, off by default): every enemy becomes another one
- **Enemy scaling** to Ark's level and gear
- **Time Bombs** as items (optional, all seven at once or one by one)
- **Shorter game**: scenes at the start are skipped, all towers are open, a
  short ending with statistics

### Trackers

- **Location tracker** beside the picture or in a window of its own: what can be
  reached right now, by area. Click a place to skip it, right click to rename it.
  The names are the same under *Exclude checks* and are kept in `check_names.txt`.
- **Map tracker** in a window of its own: the overworld and the Underworld with
  a box on every place with checks, green if all of it is in reach, yellow for
  some of it, red for nothing. The mouse over a box lists its checks. Red boxes
  can be hidden.
- **Item tracker** with the game's own icons: beside the picture, in a window of
  its own, or over the picture with nothing behind it, for streams. Size and
  shape can be set, or drag every item to its own place on the picture, beside the
  life or the gems. 16:9 and the normal picture each keep their own places.

Switch them on under *Randomizer > Location tracker*, *Map tracker* and *Item
tracker*.

### Comfort

- In-game menu with search, for mouse, keyboard or controller
- **Widescreen** (*Settings > Graphics*, off by default): rooms and world maps show
  more at the left and right, from 16:9 to 21:9 as the window has it
- Volume in the menu (*Settings > Sound*)
- **Save and quit** in the pause (Start, then Select): saves and goes to the title
  screen, the save continues where the seed began
- Save states with preview, rewind, fast forward
- Put on better weapons and armor automatically, no text box at level up
- Less slowdown (on by default; fights that lagged on the console get faster
  and harder)
- Ark wears the colors of his armor, or colors of your choice
- Shuffled or random music from the game's own tracks, also for bosses and scenes

## Reporting bugs

Press **Delete** (or *Dev Tools > Logs > Report a bug*). The game pauses, you
describe what happened and press Ctrl+Enter or click *OK*. A folder appears in `bugs\` with your
text, a screenshot, version, seed, place, inventory, a save state and a memory
dump.

Open an issue, describe the bug and attach `report.json` and the screenshot. Don't post
`state.sav` or `wram.bin` publicly, they contain data of the game; send them
directly if asked.

## Updating

Unpack the new version into a new folder and copy over `saves\`, `seeds\`,
`rom.cfg`, `config.ini`, `keybinds.ini` and `randomizer.ini`. Save states may
not load across versions; the saves made in the game do.

## Known limits

- The European game runs with 60 Hz timing instead of the original 50 Hz, so it
  is faster than on a PAL console
- Windows only
- A complete run with all of the newest options has not been played yet
- The developer tools (*Dev Tools*: save editor, warp) can break a save

## Building from source

For developers. Needs Git, Python 3.11+, MinGW-w64 GCC with CMake and Ninja
(MSYS2) and Rust (GNU toolchain).

```sh
git submodule update --init --recursive
bash tools/regen.sh --rom "/path/to/Terranigma (Europe).sfc"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
bash scripts/package_windows.sh build
```

`tools/regen.sh` writes `src/gen/` from your ROM; it is never committed. Only
two tiny interrupt routines are translated ahead of time, everything else of the
game is run from your ROM while you play.

| Path | What lives there |
|---|---|
| `src/terra_*` | randomizer, menu and trackers |
| `recomp/` | analysis input and hook points |
| `tools/rando/` | seed generator tools and checks |
| `tools/re/` | reverse engineering scripts |
| `docs/` | how it all works, and recipes for changes |
| `tests/` | tests that need no ROM |

Want to change something? [CONTRIBUTING.md](CONTRIBUTING.md) is the short way in,
[docs/](docs/README.md) the long one: architecture, memory map, how-tos, testing.

Work happens on the build branch (`build-<n>`), features on `feature/<name>` branches
from there. Each brings a note along in [changes/](changes/), which become the
[changelog](CHANGELOG.md) of the next release.

## License

The source of this project is under the [PolyForm Noncommercial License
1.0.0](LICENSE): free to use and change, not for commercial use. The licenses of
the parts it is built from are in the `licenses` folder of a release. None of
them covers the game.
