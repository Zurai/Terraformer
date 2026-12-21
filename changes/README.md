# Change notes

Every feature brings one file along, named after its branch: `feature/town-growth`
has `changes/town-growth.md`. A release joins them into `CHANGELOG.md` and the text
on GitHub, and empties this folder. One file each, so that branches never conflict.

```markdown
runs: continue

## Seeds
- What is new, for players, in one sentence

## Not tested yet
- What nobody has played yet
```

- `runs`: what happens to a run that was started with the last release.
  `continue`: it goes on. `restart`: it needs the old version. `unchecked`: nobody
  has looked yet; no release is made with that
- Sections: Seeds, Game, Menus and trackers, Fixes, Experimental, Not tested yet
- English, from the player's view: what they see, not which file changed. No spoilers
  beyond what the settings say
- Fixes only for what the last release had. A bug that came and went within the same
  build is no news

`python scripts/changelog.py check` looks for mistakes, `preview` shows the result.
