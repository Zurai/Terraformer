# Building

Windows with [MSYS2](https://www.msys2.org/). Nothing else is supported or tested.

## Tools

In the *MINGW64* shell of MSYS2:

```sh
pacman -S --needed git mingw-w64-x86_64-gcc mingw-w64-x86_64-cmake \
                   mingw-w64-x86_64-ninja mingw-w64-x86_64-python
```

The full build also needs [Rust](https://rust-lang.org/tools/install/) 1.85 or newer, with the
GNU toolchain, for the analyzer that `tools/regen.sh` runs (`snesrecomp/docs/GETTING_STARTED.md`). The first configure
downloads SDL3.

## The game

```sh
git clone https://github.com/Zurai/Terraformer.git
cd Terraformer
git submodule update --init --recursive
bash tools/regen.sh --rom "/path/to/Terranigma (Europe).sfc"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
build/Terraformer.exe
```

`regen.sh` checks the ROM against `rom_identity.txt` and writes `src/gen/`. Run it again when
a file in `recomp/` or the `snesrecomp` submodule changes. That folder is derived from the
ROM and must never be committed.

## Without a ROM

```sh
cmake -S . -B build-norom -G Ninja -DCMAKE_BUILD_TYPE=Release -DSNESRECOMP_SETUP_HOST=ON
cmake --build build-norom
```

This compiles and links every file of ours and is what GitHub does. The program it makes
cannot run the game. It refuses to configure while there is something in `src/gen/`, so use
a second clone or worktree for it.

## The other programs

| Target | What |
|---|---|
| `terra_rando` | the seed generator as a command line tool |
| `terra_play` | plays seeds by what the location tracker says |

Both are left out of a normal build: `cmake --build build --target terra_rando terra_play`.
The [tests](testing.md) are a CMake project of their own in `tests/`.

## When something goes wrong

| Message | Reason |
|---|---|
| `snesrecomp submodule missing` | the submodules were not fetched |
| it asks for generated C in `src/gen` | `regen.sh` has not run yet |
| `SNESRECOMP_SETUP_HOST=ON but ... contains generated C` | see *Without a ROM* |
| the menu says it cannot draw | the output method is SDL, or the linker ignored `--wrap` |
| no console output | the program has no console: look into `logs/session-*.log`, or write `[Logging]` and `Console=1` into a `logging.ini` beside it |
