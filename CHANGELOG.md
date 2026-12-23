# Changelog

What is new in each release of Terraformer. The notes of the coming one are in
[changes/](changes/).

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
