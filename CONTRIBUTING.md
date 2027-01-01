# Contributing

Thank you for looking under the hood. This page is the short way from a fresh clone to a
merged pull request; the details are in [docs/](docs/README.md).

## What you need to know first

- **No ROM data, ever.** Not in a commit, an issue, a log or a picture of a memory dump. You
  need your own copy of *Terranigma (Europe)*, the English version. `src/gen/`, save states
  (`*.sav`) and `wram.bin` hold parts of the game: they stay on your computer. A check in
  every pull request looks for that, but do not rely on it
- **Running games must go on.** A player may be ten hours into a seed when the next version
  comes out. What that means for a change is in
  [docs/how-to.md](docs/how-to.md#keep-running-seeds-alive)
- The license is [PolyForm Noncommercial](LICENSE), for your changes as well

## Your first change

1. [Build it](docs/building.md) and start a seed
2. Branch off the newest build branch, not off `main`:
   `git switch -c feature/what-it-does origin/build-<n>`. A fix for what is already released
   is `hotfix/...` off `main`
3. Make the change. [docs/architecture.md](docs/architecture.md) says how the parts work
   together, [docs/how-to.md](docs/how-to.md) has recipes for the usual ones
4. Write a change note, `changes/what-it-does.md`, in the words of a player:
   [changes/README.md](changes/README.md)
5. Run the [checks](docs/testing.md). Those without a ROM run on GitHub as well; those with
   one only you can run
6. Open a pull request against the build branch. Nothing gets into `main` or a build branch
   any other way, not even from the maintainer, and only when "All checks" is green. It is
   merged with a merge commit, never squashed or rebased: branches get the build branch
   merged in again later

[CLAUDE.md](CLAUDE.md) has the same rules in more detail, with releases and the maintainer's
own test plan. It is written for coding agents, and nothing in it is a secret. Paths like
`D:\SNESDev` there are the maintainer's computer; you do not need them.

## Style

- C11 for what talks to the game, C++17 for windows, trackers and the generator. Four spaces,
  at most about 120 columns. No formatter runs over the code, so please leave lines alone that
  you do not change
- `TerraSomething()` is public and declared in `terra_something.h`; everything else is
  `static` or in a nameless namespace. `s_` is a variable of the file, `g_` a global one,
  `k` a constant table
- **Comments in plain English, about the why**: what the game does by itself, why that is a
  problem, which address says so. The header of a module explains the whole feature; every
  public function says what it does, what it returns when it cannot, and when to call it
- Addresses are written as in a debugger, `$87:822F` for ROM and `$7E:06C0` for RAM. Say how
  you know, e.g. the routine that uses it. The next person cannot guess it
- Our files compile without warnings, and the pipeline insists on it

## Reporting a bug

See [README.md](README.md#reporting-bugs). Do not attach `state.sav` or `wram.bin` in public.
