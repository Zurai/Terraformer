# Memory map

What we know of the game's memory, and which bytes of it are ours. **Look here before you take
a flag, a byte of RAM or a piece of ROM, and enter what you took.** Nothing else notices when
two features use the same one.

The truth is the `#define` in the source; this page tells you where to look for it.

## RAM

WRAM is `g_ram[]`, `$7E:0000` is index 0 and `$7F:0000` index 0x10000.

| Address | What | Written by us |
|---|---|---|
| `$7E:047C` | map that is asked for | warps |
| `$7E:047E` | map: 0 boot, 1 title, 2 and 5 overworld, 3 Underworld, 4 save screen | |
| `$7E:0482` | map before | |
| `$7E:0484` `$0490` | direction and mode of the arrival | warps |
| `$7E:0492` `$0494` | where Ark arrives, in pixels | warps |
| `$7E:0498` | enemies left in the room | `terra_enemy.c` |
| `$7E:0648` | item in Ark's hand | |
| `$7E:064A` `$064C` | weapon, armor | `terra_gear.c` |
| `$7E:0657` `$065D` | max HP, HP | |
| `$7E:0690` | experience, 3 bytes BCD | |
| `$7E:0694` | gems, 4 bytes BCD | `TerraSetGems` |
| `$7E:06C0` | flags, one bit each, see below | `TerraSetFlag` |
| `$7E:07C8` on | potions set aside, flags 0x840 on | `terra_pack.c` |
| `$7E:07D3`-`$07D8` | number of the seed and its check word | `terra_newgame.c` |
| `$7E:07E0` on | crystals taken, as flags 0x900 + n | the game |
| `$7E:07ED` | Magirocks, BCD | `TerraRockAdd` |
| `$7E:0DEA` | which object is Ark | |
| `$7E:1000` on | objects on the map, 0x40 bytes each | |
| `$7F:8000` on | inventory | `terra_state.c` |

The game saves up to `$7E:07FF`. What a feature has to remember in a run must be in there, as
flags if possible. A file beside the save goes wrong as soon as somebody loads a save state.

## Flags

Flag n is bit `n & 7` of `$7E:06C0 + n / 8`. Use `TerraFlag()` and `TerraSetFlag()`.
[flags.md](flags.md) lists all that are known, with the maps that use them; the names are in
`data/flags.txt`, and the save editor shows them. A chest's flag in the lists of the
ROM is counted from 0x500. Ours are numbers the game does not use:

| Flags | For | File |
|---|---|---|
| 0x3D0-0x3DF | revivals: deeds done, wind, spring, nest ... 0x3DA is never set, 0x3DE always | `terra_revive.c` |
| 0x3E0-0x3E2 | feast, Storkolm, Nana | `terra_revive.c` |
| 0x3E3 0x3E5 0x3E6 | the goal: stars, goblet, bombs handed out | `terra_star.c` |
| 0x3E4 | a switch that is not there | `terra_revive.c` |
| 0x3E7 | Columbus | `terra_quest.c` |
| 0x3E8-0x3FB | gifts 1-20 received | `terra_run.c` |
| 0x3FC | gulls | `terra_revive.c` |
| 0x3FD | nine logs | `terra_bridge.c` |
| 0x5F7 | the "have" lines of the seed were given | `terra_story.c` |
| 0x600-0x72B | 0x600 + n: ware n, a place of the seed, was sold. Not 0x707-0x713, those are the game's (souls in Zue, way to Lily) | `terra_shop.c` |
| 0x72C-0x738 | the same for wares 0x107-0x113 | `terra_shop.c` |
| 0x739 | this save has them there, see `Move()` | `terra_shop.c` |
| 0x740-0x79F | seen in a shop | `terra_shop.c` |
| 0x7A0 on | items given by the save editor | `terra_tower.c` |
| 0x7C0 on | events paid, 0x7C9 letters, 0x7CA-0x7CD Mu and Polynesia | `terra_town.c`, `terra_tower.c` |
| 0x7D0-0x7EF | gifts from the 21st on | `terra_run.c` |
| 0x7F0 on | items kept when the pack was full | `terra_pack.c` |

A flag must never change its meaning once it was in a release: it is in people's saves.

## ROM

`RomPtr(0x97F010)` points into the image in memory. Patches compare the original bytes first
and leave everything alone when they do not match; do the same. These parts are empty in the
original and hold code, lists or texts of ours:

| From | For | File |
|---|---|---|
| `$82:FA00` `$82:FB00` `$82:FBFC` `$83:F980`-`$83:FF77` | lists of objects with a crystal more, in gaps | `terra_town.c`, `kRock` |
| `$95:F010` | texts of signs | `terra_sign.c` |
| `$97:E6A0` | people in the towns | `terra_town.c` |
| `$97:F010` | goal | `terra_star.c` |
| `$97:F040` | gear | `terra_gear.c` |
| `$97:F100` `$F190` `$F210` `$F280` | quests | `terra_quest.c` |
| `$97:F2F0` | text box | `terra_box.c` |
| `$97:F300` | list of crystals | `terra_rock.c` |
| `$97:F340` `$F3D0` `$F460` | texts of the towns, payments | `terra_town.c` |
| `$97:F540` `$F5F0` `$F690` | text box at the towers, its texts | `terra_box.c` |
| `$97:F790` | Mu and Polynesia | `terra_tower.c` |
| `$97:F7D0` | text box, wind | `terra_box.c` |
| `$97:FBFC` | flower girl | `terra_flower.c` |
| `$97:FF80` | music of a map | `terra_skip.c` |
| `$97:FFB0` to the end | Ark holds something up | `terra_box.c` |
| `$98:E3C0` `$E460` | gulls | `terra_revive.c` |
| `$98:E420` | end of a gift's text | `terra_pack.h` |
| `$98:F120` | Temjin's grave | `terra_grave.c` |
| `$99:FF00`-`$FF57` | chests of the sealed room, text of a chest. `$FF5A` is in use | `terra_story.c` |
| `$A3:CE60` | credits with our lines | `terra_run.c` |

Free does not mean "zero": a run of `$00` or `$FF` can be a table. Look with
`tools/re/disasm.py` whether anything points there, and keep a few bytes of distance.

## Formats

Each reader explains its format at the top: `tools/re/chests.py` (chests), `exits.py` (exits),
`script.py` (objects on a map and their scripts), `items.py` (names), `worldmap.py`
(overworld), `cop_table.py` (length of every COP command). To find out what the game does in a
scene, switch on the COP trace (Dev Tools > Logs) and look into `cop_trace.log`.
