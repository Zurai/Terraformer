runs: continue

## Menus and trackers
- Save editor: about 200 more flags have a name, those of the story as well as our own
- A seed file with lines that cannot be read says so when the game is loaded and in the menu, instead of leaving items out in silence

## Fixes
- A start place chosen for new seeds was forgotten when the game was started again
- Loading a save state or rewinding could count as a hit, a death or a defeated enemy in the statistics
- The map tracker could draw the wrong picture of a room after another seed or save was loaded
- Settings, flag names and the lists of skipped checks are written in one step: a crash at the wrong moment leaves the old file, not half a new one
- Buying in the magic shop of Yunkou could count as a soul set free in Zue or as the way to Lily, and those could mark wares there as sold. In a game already begun, such wares are for sale again unless you carry them
- Hotkeys: a letter could show as "?" in the menu
