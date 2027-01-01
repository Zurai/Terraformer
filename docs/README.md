# Developer documentation

It lives beside the code so that one pull request can change both.

| Page | For the question |
|---|---|
| [building.md](building.md) | How do I get from a clone to a running game? |
| [architecture.md](architecture.md) | What runs when, and which file does what? |
| [memory-map.md](memory-map.md) | Which flags, RAM and ROM bytes are ours? Where is room for more? |
| [flags.md](flags.md) | What does flag 1B8 mean, and where is it used? |
| [how-to.md](how-to.md) | How do I add an item, a setting, a hook, a seed line? |
| [testing.md](testing.md) | How do I check a change? Which switches help? What does GitHub check? |

What is not here, because it stands where it is used:

- **The seed file**: every line is described in [src/terra_seed.h](../src/terra_seed.h)
- **A feature**: the comment at the top of its header, `src/terra_<name>.h`
- **The logic**, what can be reached with what: the top of
  [src/terra_rando.cpp](../src/terra_rando.cpp)
- **Formats of the ROM**: the top of the script in [tools/re/](../tools/re/) that reads them
- **The framework**: `snesrecomp/docs/`, above all `MOD_HOOK.md`
- **Rules for branches and releases**: [CLAUDE.md](../CLAUDE.md)

## Words used everywhere

| Word | Meaning |
|---|---|
| Ark | the hero; the player |
| check, place | something that holds an item of the seed: a chest, a gift, a ware |
| seed | a shuffled game: the file `seeds/<id>.txt`, and the number in the save |
| flag | one of the game's story bits, `$7E:06C0` on; some of them are ours |
| COP | the game's script commands: the 65816 instruction COP and a number |
| crystal, rock | a free-standing Magirock |
| tower 1-5 | the five towers of the Underworld; each revives a continent |
| box | the game's menu, an item here |
| host | the framework's desktop program around the emulated machine |
| hook, `mod_hook` | our C function that runs before an instruction of the game |
