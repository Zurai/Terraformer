# Changelog

What is new in each release of Terraformer. The notes of the coming one are in
[changes/](changes/).

## 0.23.0 (2026-12-24)

Runs from the last version go on: copy `saves\` and `seeds\` into the new folder.

### Seeds

- The randomizer is now at version 23: the same seed name gives another seed than in v0.22.0
- The start with the chickens no longer puts Ark on a post of their pen, where one step up locked him in
- Every new seed has a code such as `TF-2W0A0-XS700-P0Y53-S3MZ6`. It holds the seed and all its settings: whoever enters it gets the same game, whatever is set in their own menu
- "New Game" now asks for *New Seed*, *Enter Seed* or *Normal Game*. *Enter Seed* takes a code from the clipboard, shows its settings and starts it; your own settings stay as they are
- *Generate seed* in *Randomizer > New games* makes a seed without starting it or writing a spoiler log, e.g. to hand out its code before a race
- A code with a typo is refused, and so is one of another version

### Game

- Randomizer: no fanfare when somebody hands over an item, the music simply goes on as with a chest

### Menus and trackers

- *Copy seed* in *Randomizer > This game* puts the code of the running game into the clipboard. Games from before this version have no code

### Not tested yet

- The three jewels in Sylvain Castle without their fanfare
- A race with codes on several computers

## 0.22.0 (2026-12-24)

Runs from the last version go on: copy `saves\` and `seeds\` into the new folder.

### Seeds

- The randomizer is now at version 22: the same seed name gives another seed than in v0.21.0
- The boss of the Ra Tree needs the Ra Dewdrops only. New seeds no longer wait for the Giant Leaves there

### Game

- After a boss it goes on after about two seconds. The game used to wait up to 14 seconds for a button
- The ship in Litz: the door to its hold is no longer locked, and it sets sail only once you have emptied the chest in there
- When someone gives you an item, Ark holds it up for a second and a half instead of seven
- The sailor in Litz gives you his item as soon as he has the Tin Sheet, without a second visit
- Nana and the two mermaids in the Mermaid Tower say only what matters
- Tower 4: the closing words come right after the last enemy

### Menus and trackers

- **Volume** in the menu, *Settings > Sound*. It is the same setting as in the launcher and on the volume keys. While the menu pauses the game, its last second plays again as you move the slider

### Fixes

- Wares that Freedom shares with other towns are no longer shown as open there while North America is closed
- The map tracker follows between the 3rd and the 4th floor of tower 1
- Icons of wares with a shortened name, like the Nirlake Letter and the Sardines, are no longer garbled
- Widescreen: people at the right edge no longer vanish, and the light cones in Dragoon Castle reach into the margins
- The location tracker's hint for the family in Yunkou now says where the Pretty Flower comes from and who gets it

### Not tested yet

- The shorter pause after a boss that was really fought. The end of each fight was only simulated
- The new pace of the item scenes, apart from the ones in the Mermaid Tower, Astarica, Litz and the desert
- The map tracker between the 3rd and the 4th floor of tower 1: a likely cause is fixed, but the bug could not be reproduced
- Emptying the chest in the hold of the ship in Litz and then setting sail, played in one go

## 0.21.0 (2026-12-23)

Runs from the last version go on: copy `saves\` and `seeds\` into the new folder.

### Seeds

- The randomizer is now at version 21: the same seed name gives another seed than in v0.2.0
- **Town growth relevant**: what a town only has once it has grown is part of the seed and may hold something important. It replaces *Items in grown towns*
- **Shuffle town quest items**: 14 new checks around the people whose quests make the towns grow, such as the Wine, the Camera and the nine Nirlake Letters (one item)
- **Towns are fully grown** as soon as the humans are back, or **Loire only needs a vote**: two options for shorter runs
- **Mu and Polynesia are items**, and their two caves in the Underworld are checks. Mu can also be the place of a random start
- **Exclude checks** (*Randomizer > Exclude checks*): checks you do not want to do only hold a small filler, and the location tracker leaves them out
- Sylvain Castle waits for the humans, like the towns
- The Speed Shoes never lie behind the door in Dragoon Castle that only they open

### Game

- **Save and quit**: Start, then *Save and quit* or just Select, saves the game and goes to the title screen. The save continues where the seed began, or skip the title screen with *Straight back to the start*. Not in fights and scenes
- **Towns grow at once** when all is done for it, not only after Ark leaves. The quests work in any order
- Loire is much shorter: no scenes between the King and the vote, the ballot box is open, and the town grows right after the vote. Jean always wins
- Shorter scenes in Dragoon Castle, Astarica, Lhasa, the Great Lakes, Freedom and with Stoma
- Will hands over the Airfield Plans in the first talk after his rescue
- The music can be shuffled or random, for maps, bosses and scenes (*Enhancements > Cosmetics*)
- Items that lie about in a room look like what the seed has put there, and gems like the gold bars of enemies

### Menus and trackers

- **Widescreen** (*Settings > Graphics*): rooms, towns, dungeons and both world maps show more at the left and right. It fits the shape of the window, from 16:9 to 21:9. Off by default. Small rooms, menus and some scenes keep black sides
- **Map tracker**, in a window of its own: both worlds with a box on every place with checks, green, yellow or red by what is in reach. Zoom in on a town or dungeon for a map of its rooms and every check in them, or let it follow Ark
- **Item tracker over the picture**, with nothing behind it, for streams: drag it anywhere, change its size, or put every item in its own place. 16:9 and 4:3 each keep their own layout
- Item tracker and location tracker can be windows of their own too
- Location tracker: right click renames a check, done places can stay in the list, and it tells what a town still needs to grow
- The game's window opens where it was last, in the same size
- *Go to Crysta* and *Go to the start* are gone, *Save and quit* does that

### Fixes

- The mechs in the Labtower are scaled like every other enemy and no longer kill at once
- Lhasa: Ark could not move any more after Kumari's gift
- The winemaker in the largest Loire gives his item right away, it could not be had
- The cook in Nirlake can still make his burger after you told him to give up
- World map: coasts of sunken continents ended in straight lines, and an island that sank took the shore of its neighbor along
- The text in the caves of Mu and Polynesia names what they really wait for: tower 5
- The location tracker showed shops in Freedom and the bosses of the Ra Tree as open too early
- A rock lifted in a room with a free-standing item showed that item's picture

### Experimental

- **Enemizer** (*Randomizer > Enemizer*): every enemy becomes another one, bosses stay. Off by default, can be switched at any time. It still has problems in some rooms, such as Grecliff, the Great Lakes Cavern, Louran and tower 1

### Not tested yet

- A whole run with all of the new options: town quests, excluded checks, random music
- A start on Mu, played by hand
- Sylvain Castle, the children's house in Freedom and Stoma in a new seed
- With widescreen, enemies at the new edges can be awake earlier. The wider the window, the earlier

## 0.2.0 (2026-12-19)

The randomizer is now at version 19. **Start a new seed with this version.** Finish a run from v0.1.x with the old version, because the borders of the continents have moved.

### Seeds

- Continents, portal, ship and airplane are shuffled together with the revivals and key items, and can be in many more places
- A random start on the overworld has at least three open checks, and the ship is no longer a gift there
- Without the box and spear, only peaceful places count until you can get to Crysta
- New setting *Quest items*: Mushroom, Red Scarf, Portrait, Tin Sheet and the caravan's Crystal are checks
- The maze needs plants and animals, and every gull needs birds

### Game

- Continents follow their coasts, and entrances on sunken land are shut
- Enemies scaled down to your level still hurt when you have good armor
- Shorter scenes with Kumari, the skeleton in the desert, Bell and Amanda. The gate in tower 1 opens at once
- The shop in Crysta gets its larger stock once Elle has the Crystal Thread
- New gear is only put on once you have the box
- Bug reports: Enter starts a new line, Ctrl+Enter is OK

### Not tested yet

- The Tin Sheet and Portrait places
- The route to *Dungeon, item* in Dragoon Castle
- How the new enemy damage feels over a whole run

## 0.1.2 (2026-12-19)

- Bug reports are `report.json` instead of `report.md`. Attach it and the screenshot to an issue

## 0.1.1 (2026-12-19)

- The project is now called **Terraformer**. The game and the randomizer (version 18) are unchanged
