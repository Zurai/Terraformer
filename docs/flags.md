# Flags

<!-- Written by tools/re/flags.py from data/flags.txt and a ROM. Change the names there, not here. -->

What each flag of a save means, for the save editor (*Dev Tools > Save editor > Flags*), the dev switch
`TERRA_SET_FLAGS`, seeds and scripts. All numbers are hex. How flags are stored, and which are free:
[memory-map.md](memory-map.md#flags).

- **Name**: from `data/flags.txt`, which the save editor shows as well. None: nobody has found out yet
- **Set**, **Asked**: the maps whose scripts do that, with their numbers. Read from the ROM and not played; a
  place can be missing, e.g. if the engine itself does it or the number is put together at run time
- Found out what one does? Right-click it in the save editor or add a line to `data/flags.txt`, then run
  `python tools/re/flags.py ROM`. `--flag 1B8` shows every command that uses one

## Story (000-0FF)

001 to 00C are used over again by many scenes, for the steps within one.

| Flag | Address | Name | Set | Asked |
|---|---|---|---|---|
| 000 | `$7E:06C0` bit 0 |  |  | map 1115 (1115) |
| 001 | `$7E:06C0` bit 1 | Engine: Scratch flag of many scenes | Crysta (10), Crysta - Elder's house (11), Crysta - Elder's - Group of guys (12), Crysta - Elder's - Entrance (13) and 111 more | Crysta (10), Crysta - Elder's house (11), Crysta - Elder's - Group of guys (12), Crysta - Elder's - Entrance (13) and 130 more |
| 002 | `$7E:06C0` bit 2 | Engine: Scratch flag of many scenes | Crysta - Elder's - Cellar - Sealed Chest Room (33), Safarium (77), Tierfelz cave (87), Louran (109) and 39 more | Crysta - Elder's - Group of guys (12), Crysta - Elder's - Cellar (14), Crysta - Elder's - Cellar - -1st Floor (32), Crysta - Elder's - Cellar - Sealed Chest Room (33) and 55 more |
| 003 | `$7E:06C0` bit 3 |  | Crysta - Elder's - Cellar - Sealed Chest Room (33), Loire (190), Tower 1 (256), Tower 2 (263) and 18 more | Crysta - Elder's - Cellar - Sealed Chest Room (33), Ark's trip through the portal (148), Loire (190), Loire - Luciens Hotel (195) and 26 more |
| 004 | `$7E:06C0` bit 4 |  | Ark's trip through the portal (148), Loire - Luciens Hotel - Bed rooms 2 (198), Loire - House (207), Loire (250) and 7 more | Ark's trip through the portal (148), Loire (190), Norfest (411), Louran - north side - room 2 - cellar (464) and 9 more |
| 005 | `$7E:06C0` bit 5 |  | Loire Castle - 2nd Floor - Room 1 - Room 3 (Throne Room) (168), Louran - north side - room 2 - cellar (464), Storkolm - House - Cellar - Chest (515), Astarica - Altar (637) and 6 more | Ark's trip through the portal (148), Loire Castle - 2nd Floor - Room 1 - Room 3 (Throne Room) (168), Louran - north side - room 2 - cellar (464), Storkolm - House - Cellar - Chest (515) and 9 more |
| 006 | `$7E:06C0` bit 6 |  | Ark's trip through the portal (148), Storkolm - House - Cellar - Chest (515), Astarica - Altar (637), Dragoon Castle - Entrance (1054) and 1 more | Ark's trip through the portal (148), Loire Castle - 2nd Floor - Room 1 - Room 3 (Throne Room) (168), Storkolm - House - Cellar - Chest (515), Astarica - Altar (637) and 3 more |
| 007 | `$7E:06C0` bit 7 |  | Storkolm - House - Cellar - Chest (515), Astarica - Altar (637), Dragoon Castle (1076) | Crysta - Elder's - Group of guys (12), Crysta - Elder's - Cellar - -1st Floor (32), Ark's trip through the portal (148), Astarica - Altar (637) and 1 more |
| 008 | `$7E:06C1` bit 0 |  | Loire (190), Norfest (400), Norfest - early forest (404), Storkolm - House - Cellar - Chest (515) and 3 more | Crysta - Elder's - Group of guys (12), Crysta - Elder's - Cellar (14), Loire (190), Canyon - Boss (Mud Man) (537) and 2 more |
| 009 | `$7E:06C1` bit 1 |  | Loire (190), Dragoon Castle (1076) | Crysta - Elder's - Group of guys (12), Crysta - Elder's - Cellar (14), Crysta - Elder's - Cellar - -1st Floor (32), Loire (190) and 1 more |
| 00A | `$7E:06C1` bit 2 |  | Crysta - Elder's - Cellar - Sealed Chest Room (33), Ark's trip through the portal (148), Loire (190), Loire - Shop (199) and 3 more | Crysta - Elder's - Group of guys (12), Crysta - Elder's - Cellar - Sealed Chest Room (33), Ark's trip through the portal (148), Loire (190) and 3 more |
| 00B | `$7E:06C1` bit 3 |  | Crysta - Elder's - Group of guys (12), Ark's trip through the portal (148), Storkolm - House - Cellar - Chest (515) | Crysta - Elder's - Group of guys (12), Ark's trip through the portal (148), Storkolm - House - Cellar - Chest (515), Dragoon Castle (1076) |
| 00C | `$7E:06C1` bit 4 |  | Storkolm - House - Cellar - Chest (515) | Storkolm - House - Cellar - Chest (515) |
| 014 | `$7E:06C2` bit 4 |  | Crysta (10), Crysta - Elder's - Entrance (13), Nature restored (71), Loire Castle - Room 1 - Room 2 - Room 1 (Kitchen) (164) and 8 more |  |
| 01B | `$7E:06C3` bit 3 |  |  | Safarium (77) |
| 01C | `$7E:06C3` bit 4 |  |  | Safarium (77) |
| 01D | `$7E:06C3` bit 5 |  |  | Safarium (77) |
| 01E | `$7E:06C3` bit 6 |  | Grecliff - Cave (336), Eklemata - ice cave (383), Eklemata (385) | Safarium (77) |
| 01F | `$7E:06C3` bit 7 |  |  | Safarium (77) |
| 020 | `$7E:06C4` bit 0 | Crysta: Woke up (end of the first scene, map 15) | Crysta - Elder's - Ark (15) | Crysta - Elder's - Ark (15), Chapter - Text (297) |
| 021 | `$7E:06C4` bit 1 | Crysta: Elder talked after the village froze | Crysta - Elder's - Entrance (13) | Crysta - Elder's house (11), Crysta - Elder's - Entrance (13), Crysta - Elder's - Cellar - Sealed Chest Room (33) |
| 022 | `$7E:06C4` bit 2 | Crysta: Seal on the box broken | Crysta - Elder's - Cellar - Sealed Chest Room (33) | Crysta (10), Crysta - Elder's house (11), Crysta - Elder's - Group of guys (12), Crysta - Elder's - Entrance (13) and 16 more |
| 023 | `$7E:06C4` bit 3 | Crysta: Yomi's scene done, village frozen |  | Crysta (10), Crysta - Elder's - Group of guys (12), Crysta - Elder's - Entrance (13), Crysta - Elder's - Cellar (14) and 16 more |
| 024 | `$7E:06C4` bit 4 |  | Crysta - Weaver's - Elle (20) | Crysta - Weaver's - Elle (20) |
| 025 | `$7E:06C4` bit 5 | Crysta: Elder's chests appear (chest condition, map 11) | Crysta - Elder's house (11) | Crysta - Elder's house (11) |
| 026 | `$7E:06C4` bit 6 | Crysta: Elder scolded Ark, house can be left | Crysta - Elder's house (11) | Crysta - Elder's house (11), Crysta - Elder's - Entrance (13) |
| 027 | `$7E:06C4` bit 7 | Crysta: Guys at the blue door asked Ark, elder gone out |  | Crysta - Elder's house (11), Crysta - Elder's - Group of guys (12), Crysta - Weaver's (19), Crysta - Weaver's - Elle (20) |
| 028 | `$7E:06C5` bit 0 | Crysta: Apologized to the weaver, blue door breakable | Crysta - Weaver's (19) | Crysta - Elder's house (11), Crysta - Elder's - Group of guys (12), Crysta - Elder's - Cellar (14), Crysta - Weaver's (19) and 1 more |
| 029 | `$7E:06C5` bit 1 |  |  | Crysta - Elder's - Ark (15), Crysta - Weaver's - Elle (20) |
| 02A | `$7E:06C5` bit 2 |  | Crysta - Elder's - Ark (15) | Crysta (10), Crysta - Elder's house (11), Crysta - Elder's - Group of guys (12), Crysta - Elder's - Entrance (13) and 23 more |
| 02B | `$7E:06C5` bit 3 |  | Crysta - Weaver's - Elle (20) | Crysta - Elder's - Ark (15), Crysta - Weaver's - Elle (20) |
| 02C | `$7E:06C5` bit 4 |  | Crysta - Elder's - Ark (15) | Crysta (10), Crysta - Elder's house (11), Crysta - Elder's - Group of guys (12), Crysta - Elder's - Entrance (13) and 23 more |
| 02D | `$7E:06C5` bit 5 | Crysta: Elle gave the cape | Crysta - Weaver's - Elle (20) | Crysta - Weaver's - Elle (20), Crysta - Fortune Teller (31), Loire - Fortune Teller (209), Nirlake - Fortunes (955) and 1 more |
| 02E | `$7E:06C5` bit 6 | Crysta: Ark helps the guys with the blue door |  |  |
| 02F | `$7E:06C5` bit 7 | Crysta: Ark said no, the guys went in alone |  | Crysta - Elder's - Group of guys (12), Crysta - Elder's - Cellar (14), Crysta - Elder's - Cellar - -1st Floor (32) |
| 030 | `$7E:06C6` bit 0 |  | Crysta - Weaver's - Elle (20) | Crysta - Weaver's - Elle (20) |
| 035 | `$7E:06C6` bit 5 |  | Crysta - Mill - 2nd Floor (25) | Crysta - Elder's - Entrance (13), Crysta - Mill (23), Crysta - Mill - 2nd Floor (25) |
| 037 | `$7E:06C6` bit 7 |  | Crysta - Elder's - Cellar - Sealed Chest Room (33), Loire - Shop (199), Loire (246), Freedom - Hotel - Room 2 (850) and 2 more | Crysta - Elder's - Cellar - Sealed Chest Room (33) |
| 038 | `$7E:06C7` bit 0 | Lumina: Halts on the way to the tree seen | Lumina (70) | Lumina (70) |
| 039 | `$7E:06C7` bit 1 |  | Nature restored (71) | Nature restored (71), Lumina (72), map 1113 (1113) |
| 03A | `$7E:06C7` bit 2 |  | Nature restored (71), Lumina (72), map 1113 (1113) | Nature restored (71), Lumina (72), map 1113 (1113) |
| 03B | `$7E:06C7` bit 3 |  |  | Crysta - Elder's house (11) |
| 03C | `$7E:06C7` bit 4 | Crysta: Ark looked at the village gate | Crysta (10), Crysta - Elder's - Cellar - Sealed Chest Room (33) | Crysta (10), Crysta - Fortune Teller (31), Loire - Fortune Teller (209), Nirlake - Fortunes (955) and 1 more |
| 03D | `$7E:06C7` bit 5 |  | Crysta - Elder's - Ark (15) | Crysta - Elder's - Ark (15) |
| 03E | `$7E:06C7` bit 6 |  | Crysta - Elder's - Ark (15) | Crysta - Elder's - Ark (15) |
| 03F | `$7E:06C7` bit 7 |  | Crysta - Elder's - Group of guys (12) | Crysta - Elder's - Group of guys (12) |
| 040 | `$7E:06C8` bit 0 | Birds: Wind is back |  | Sanctuar (restored) (76), Safarium (77), Windvale (80), Restore Wind Room (81) |
| 041 | `$7E:06C8` bit 1 | Birds: King of Birds asked for the wind | Safarium (77) | Safarium (77) |
| 042 | `$7E:06C8` bit 2 | Crysta: Scene about the vanished guys shown | Crysta - Elder's - Group of guys (12) | Crysta - Elder's - Group of guys (12) |
| 043 | `$7E:06C8` bit 3 | Birds: King of Birds gave his reward for the wind | Safarium (77) | Sanctuar (restored) (76), Safarium (77) |
| 044 | `$7E:06C8` bit 4 | Birds: Safarium: remark "no animals" seen | Safarium (83) | Safarium (83) |
| 045 | `$7E:06C8` bit 5 |  | Lhasa (126) | Lhasa (126) |
| 046 | `$7E:06C8` bit 6 | Gobi: Sand storm seen | Gobi (519) | Gobi (519) |
| 047 | `$7E:06C8` bit 7 |  | Louran (97) |  |
| 048 | `$7E:06C9` bit 0 |  | Lhasa (128) | Lhasa (128) |
| 049 | `$7E:06C9` bit 1 |  | Lhasa (132) | Lhasa (121) |
| 04A | `$7E:06C9` bit 2 |  | Lhasa (128) | Lhasa (128) |
| 04B | `$7E:06C9` bit 3 |  | Lhasa (121) | Lhasa (121) |
| 04C | `$7E:06C9` bit 4 |  | Lhasa (132) | Lhasa (132) |
| 04D | `$7E:06C9` bit 5 |  | Lhasa (132) | Lhasa (128), Gobi (519) |
| 04E | `$7E:06C9` bit 6 |  | Lhasa (128) | Lhasa (128) |
| 04F | `$7E:06C9` bit 7 | Lhasa: Monk announced Meihou |  | Lhasa (121) |
| 050 | `$7E:06CA` bit 0 |  |  | Louran (107) |
| 051 | `$7E:06CA` bit 1 |  | Louran (107) | Louran (107) |
| 052 | `$7E:06CA` bit 2 |  | Louran (98) |  |
| 053 | `$7E:06CA` bit 3 |  | Louran (109) | Louran (98) |
| 054 | `$7E:06CA` bit 4 |  | Louran (107) | Louran (107) |
| 055 | `$7E:06CA` bit 5 |  |  | Gobi (519) |
| 056 | `$7E:06CA` bit 6 |  | Loire - Louis (205) | Loire - Louis (205) |
| 057 | `$7E:06CA` bit 7 |  | Loire - Marcel (204), Loire - 1st Ave. - Marcel (213), Loire - Marcel - Room 1 (243) | Loire - Marcel (204), Loire - 1st Ave. - Marcel (213), Loire - Marcel - Room 1 (243) |
| 058 | `$7E:06CB` bit 0 |  | Loire - Marcel (204), Loire - 1st Ave. - Marcel (213), Loire - Marcel - Room 1 (243) | Loire - Marcel (204), Loire - 1st Ave. - Marcel (213), Loire - Marcel - Room 1 (243) |
| 059 | `$7E:06CB` bit 1 | Loire Castle: Three maids in the kitchen seen |  | Loire Castle - Room 1 - Room 2 - Room 1 (Kitchen) (164) |
| 05A | `$7E:06CB` bit 2 | Loire Castle: Suitors' queue: Ark joined | Loire Castle - 2nd Floor - Room 1 - Room 2 (169), Loire Castle - 2nd Floor - Room 1 (171) | Loire Castle - 2nd Floor - Room 1 - Room 2 (169), Loire Castle - 2nd Floor - Room 1 (171) |
| 05B | `$7E:06CB` bit 3 |  | Loire - House (207) | Loire - House (207) |
| 05C | `$7E:06CB` bit 4 |  | Loire - House (207) | Loire - House (207) |
| 05D | `$7E:06CB` bit 5 |  | Loire - Tailor (193), Loire - 2nd Ave. - Tailor (228), Loire - Netty (817) | Loire - Tailor (193), Loire - 2nd Ave. - Tailor (228), Loire - Netty (817) |
| 05E | `$7E:06CB` bit 6 | Loire: First night: the bill in the pub |  | Lhasa (128), Loire - Luciens Hotel (195), Loire - 1st Ave. - Lucien (217), Loire (249) |
| 05F | `$7E:06CB` bit 7 |  | Loire - Luciens Hotel - Bed rooms 2 (198) | Loire Castle (156), Loire - Luciens Hotel (195), Loire - 1st Ave. - Lucien (217), Loire (249) |
| 060 | `$7E:06CC` bit 0 | Loire Castle: Suitors' queue: Ark's turn | Loire Castle - 2nd Floor - Room 1 - Room 2 (169) | Loire Castle - 2nd Floor - Room 1 - Room 2 (169), Loire Castle - 2nd Floor - Room 1 (171) |
| 061 | `$7E:06CC` bit 1 | Loire Castle: Audience: butler | Loire Castle - 2nd Floor - Room 1 - Room 3 (Throne Room) (168) | Molly - House (116), Loire Castle - 2nd Floor - Room 1 - Room 3 (Throne Room) (168), Loire - Luciens Hotel (195), Norfest - Entrance (418) |
| 062 | `$7E:06CC` bit 2 | Loire Castle: Audience: Queen | Loire Castle - 2nd Floor - Room 1 - Room 3 (Throne Room) (168) | Loire Castle - 2nd Floor - Room 1 - Room 3 (Throne Room) (168) |
| 063 | `$7E:06CC` bit 3 | Loire Castle: Audience: Princess | Loire Castle - 2nd Floor - Room 1 - Room 3 (Throne Room) (168) | Loire Castle - 2nd Floor - Room 1 - Room 3 (Throne Room) (168) |
| 064 | `$7E:06CC` bit 4 |  | Loire - Luciens Hotel (195) | Molly - House (116), Loire - Luciens Hotel (195) |
| 065 | `$7E:06CC` bit 5 |  |  | Loire Castle (156), Loire Castle - Room 1 - Room 1 - Room 1 (Bedrooms) (163), Loire Castle - Room 1 - Room 2 - Room 1 (Kitchen) (164), Loire Castle - 2nd Floor - Room 1 - Room 3 (Library) (165) and 11 more |
| 066 | `$7E:06CC` bit 6 |  | Loire Castle - Prision (173) | Loire Castle (156), Loire Castle - Room 1 - Room 1 - Room 1 (Bedrooms) (163), Loire Castle - Room 1 - Room 2 - Room 1 (Kitchen) (164), Loire Castle - 2nd Floor - Room 1 - Room 3 (Library) (165) and 7 more |
| 067 | `$7E:06CC` bit 7 |  | Loire Castle - Prision (173) | Loire Castle - Prision (173) |
| 068 | `$7E:06CD` bit 0 |  | Loire Castle (156), Loire Castle - Room 1 - Room 1 - Room 1 (Bedrooms) (163), Loire Castle - Room 1 - Room 2 - Room 1 (Kitchen) (164), Loire Castle - 2nd Floor - Room 1 - Room 3 (Library) (165) and 7 more | Loire Castle (156), Loire Castle - Room 1 - Room 1 - Room 1 (Bedrooms) (163), Loire Castle - Room 1 - Room 2 - Room 1 (Kitchen) (164), Loire Castle - 2nd Floor - Room 1 - Room 3 (Library) (165) and 7 more |
| 069 | `$7E:06CD` bit 1 |  |  | Loire Castle - Prision (173) |
| 06A | `$7E:06CD` bit 2 |  |  | Loire Castle - Room 1 - Room 3 - 3rd Floor (177) |
| 06B | `$7E:06CD` bit 3 | Loire Castle: King has the Portrait, or is about to | Loire Castle - 2nd Floor - Room 1 (171) | Loire Castle - 2nd Floor - Room 1 (171) |
| 06D | `$7E:06CD` bit 5 |  |  | Loire Castle - 2nd Floor - Room 1 - Room 3 (Throne Room) (168) |
| 06E | `$7E:06CD` bit 6 | Loire Castle: King threw Ark out (after the Portrait) | Loire Castle - 2nd Floor - Room 1 - Room 3 (Throne Room) (168) | Molly - House (116), Lhasa (132), Loire Castle - 2nd Floor - Room 1 - Room 3 (Throne Room) (168), Loire Castle - 2nd Floor - Room 1 - Room 2 (169) and 1 more |
| 06F | `$7E:06CD` bit 7 | Chapters: Chapter text after the portal shown | Chapter - Text (297) | Chapter - Text (297) |
| 070 | `$7E:06CE` bit 0 |  | Chapter - Text (297) |  |
| 071 | `$7E:06CE` bit 1 | Loire Castle: Room next to the throne seen | Loire Castle - 2nd Floor - Room 1 (171) | Crysta - Fortune Teller (31), Ark's trip through the portal (148), Loire Castle - 2nd Floor - Room 1 (171), Loire - Luciens Hotel - Bed rooms (197) and 4 more |
| 072 | `$7E:06CE` bit 2 | Loire: Ark woke up in the inn | Loire - Luciens Hotel - Bed rooms 2 (198) | Toll (113), Toll - House (114), Loire Castle (156), Loire (190) and 15 more |
| 073 | `$7E:06CE` bit 3 | Loire: Innkeeper talked to Ark | Loire - Luciens Hotel - Back room (196) | Loire (190), Loire - Winery (191), Loire - Luciens Hotel - Back room (196), Loire - Luciens Hotel - Bed rooms 2 (198) and 1 more |
| 074 | `$7E:06CE` bit 4 | Towers: Portal can be used | Crysta - Elder's house (11) | Crysta - Elder's house (11), Crysta - Weaver's (19) |
| 075 | `$7E:06CE` bit 5 |  | Loire Castle - Room 1 - Room 3 - 3rd Floor (177) | Loire Castle - Room 1 - Room 3 - 3rd Floor (177) |
| 076 | `$7E:06CE` bit 6 |  | Storkolm - Day (516) |  |
| 077 | `$7E:06CE` bit 7 |  | Loire - Louis (205) | Loire - Louis (205) |
| 078 | `$7E:06CF` bit 0 | Loire: Town grown after the election |  | Toll - House (114), Loire (190), Loire - Winery (191), Loire - Tailor (193) and 9 more |
| 079 | `$7E:06CF` bit 1 | Loire: Town at its largest |  | Loire - Luciens Hotel (195), Loire - 1st Ave. - Lucien (217), Loire (249) |
| 07A | `$7E:06CF` bit 2 | Loire: Vote counted | Loire (190) | Loire (190), Loire - 1st Ave. (211) |
| 07B | `$7E:06CF` bit 3 | Loire: Jean's speech | Loire (190) | Loire (190), Loire - Louis (205), Loire - 1st Ave. (211), Loire - 2nd Ave. (212) and 1 more |
| 07C | `$7E:06CF` bit 4 | Loire: Ballot box set up | Loire (190) | Loire (190) |
| 07D | `$7E:06CF` bit 5 | Loire: Jean counts the votes | Loire (190) | Loire (190) |
| 07E | `$7E:06CF` bit 6 | Loire: Ark voted | Loire (190) | Loire (190), Loire - 1st Ave. (211) |
| 07F | `$7E:06CF` bit 7 |  | Loire (190) | Loire (190) |
| 080 | `$7E:06D0` bit 0 |  |  | Loire (190) |
| 081 | `$7E:06D0` bit 1 | Loire: Jean was elected | Loire (190) | Loire (190), Loire - 1st Ave. (211), Loire - 2nd Ave. (212), Loire - 2nd Part (241) |
| 082 | `$7E:06D0` bit 2 |  | Loire (190) | Toll - House (114), Loire (190), Loire - Louis (205), Loire - 1st Ave. (211) and 2 more |
| 083 | `$7E:06D0` bit 3 | Loire Castle: Toll: opens the way to the eating contest | Toll (113) | Toll (113), Toll - House (114), Loire - Luciens Hotel - Back room (196), Loire - Luciens Hotel - Bed rooms (197) and 1 more |
| 084 | `$7E:06D0` bit 4 | Freedom: Marily gave the clothes | Loire - Tailor back room (194), Loire - 2nd Ave. - Tailor - Room 1 (229) | Loire - Tailor back room (194), Loire - 2nd Ave. - Tailor - Room 1 (229) |
| 085 | `$7E:06D0` bit 5 |  | Loire (190), Loire - Winery (191), Loire - 2nd Ave. - Winery (226) | Loire (190), Loire - Winery (191), Loire - 2nd Ave. - Winery (226) |
| 086 | `$7E:06D0` bit 6 |  | Loire (190), Loire - Winery (191), Loire - 2nd Ave. - Winery (226) | Loire (190), Loire - Winery (191), Loire - 2nd Ave. - Winery (226) |
| 087 | `$7E:06D0` bit 7 |  | Loire - Magazine (841), Loire - Furniture (842) | Loire - Rocco Apartments (829), Loire - Magazine (841), Loire - Furniture (842) |
| 08C | `$7E:06D1` bit 4 |  | Loire - Luciens Hotel - Back room (196) | Loire - Luciens Hotel - Back room (196) |
| 08D | `$7E:06D1` bit 5 |  | Loire - 2nd Ave. - Police (238) |  |
| 08E | `$7E:06D1` bit 6 |  | Loire - Jean (202), Loire - 2nd Ave. - Jean - Room 1 (224), Loire - Jean - 1st Floor (804) | Loire - Jean (202), Loire - 2nd Ave. - Jean - Room 1 (224), Loire - Jean - 1st Floor (804) |
| 08F | `$7E:06D1` bit 7 |  | Loire - Marcel (204), Loire - 1st Ave. - Marcel (213), Loire - Marcel - Room 1 (243) | Loire - Marcel (204), Loire - 1st Ave. - Marcel (213), Loire - Marcel - Room 1 (243) |
| 091 | `$7E:06D2` bit 1 |  | Litz (914) | Litz (914) |
| 092 | `$7E:06D2` bit 2 |  | Litz (914) | Litz (913) |
| 093 | `$7E:06D2` bit 3 |  | Litz (914) |  |
| 094 | `$7E:06D2` bit 4 |  |  | Litz (913) |
| 095 | `$7E:06D2` bit 5 |  |  | Litz (913) |
| 096 | `$7E:06D2` bit 6 |  | Litz (937) | Litz (937) |
| 097 | `$7E:06D2` bit 7 |  | Ship - Night (941) | Ship - Night (941), Litz - Ship (1052) |
| 098 | `$7E:06D3` bit 0 |  | Freedom (843), Freedom (Modern) (854), Freedom (Modern 2) (879) | Freedom (843), Freedom (Modern) (854), Freedom (Modern 2) (879) |
| 099 | `$7E:06D3` bit 1 |  | Freedom (843), Freedom (Modern) (854), Freedom (Modern 2) (879) | Freedom (843), Freedom (Modern) (854), Freedom (Modern 2) (879) |
| 09A | `$7E:06D3` bit 2 | Freedom: Tom showed his skateboard |  | Freedom (843), Freedom (Modern) (854) |
| 09B | `$7E:06D3` bit 3 | Freedom: Eddy's experiment | Freedom - John (844) | Freedom - John (844) |
| 09C | `$7E:06D3` bit 4 | Freedom: Looked at the children's house |  | Colorado (No bridge) (120), Freedom - Children (846), Nirlake (942), Nirlake - Inn (950) and 3 more |
| 09D | `$7E:06D3` bit 5 | Freedom: Sailor with the Royal Letter in the harbour | Freedom Harbour (938) | Freedom Harbour (938) |
| 09E | `$7E:06D3` bit 6 |  | Will's house (E of Nirlake) (953) | Will's house (E of Nirlake) (953) |
| 09F | `$7E:06D3` bit 7 |  |  | Litz (937), Ship (940), Litz - Ship (1052) |
| 0A0 | `$7E:06D4` bit 0 |  |  | Liotto - North (957) |
| 0A1 | `$7E:06D4` bit 1 |  | Liotto (956) | Liotto (956), Liotto - North (957) |
| 0A2 | `$7E:06D4` bit 2 |  | Liotto - North (957) | Liotto (956), Liotto - North (957) |
| 0A3 | `$7E:06D4` bit 3 |  |  | Liotto Harbour (939), Liotto - North (957) |
| 0A4 | `$7E:06D4` bit 4 |  |  | Liotto Harbour (939) |
| 0A5 | `$7E:06D4` bit 5 |  | Liotto Harbour (939) | Liotto Harbour (939) |
| 0A6 | `$7E:06D4` bit 6 |  | Liotto Harbour (939) | Liotto Harbour (939), Liotto - Inn (961), Liotto - Fisherman (966) |
| 0A7 | `$7E:06D4` bit 7 |  |  | Litz - Ship (1052) |
| 0A8 | `$7E:06D5` bit 0 |  |  | Tierfelz cave (85) |
| 0A9 | `$7E:06D5` bit 1 |  | Tierfelz (84), Suncoast (Modern) - Zoo (1019) | Safarium (83), Tierfelz (84), Canyon (530), Suncoast (Modern) - Zoo (1019) |
| 0AA | `$7E:06D5` bit 2 |  | Freedom - Tom (852), Freedom (Modern) - Tom (861), Freedom (Modern) -  Stoma's (903), Litz (913) and 1 more | Litz - Ship (1052) |
| 0AB | `$7E:06D5` bit 3 |  | Ship - Night (941) | Ship - Night (941) |
| 0AC | `$7E:06D5` bit 4 |  | Liotto Harbour (939) | Liotto Harbour (939) |
| 0AD | `$7E:06D5` bit 5 |  | Litz - Ship (1052) | Litz - Ship (1052) |
| 0AF | `$7E:06D5` bit 7 |  | Windvale (80) | Windvale (80) |
| 0B2 | `$7E:06D6` bit 2 |  | Litz (918) | Litz (910), Litz - Church (911), Litz (Modern) (921) |
| 0B3 | `$7E:06D6` bit 3 |  | Will's house (E of Nirlake) (953) | Will's house (E of Nirlake) (953), Yunkou - Hotel - 2nd Floor - Beds (976) |
| 0B4 | `$7E:06D6` bit 4 |  | Dragoon Castle - Entrance (1054) | Lhasa (122), Will's house (E of Nirlake) (953), Yunkou - Lon's - 2nd Floor - Lon (972), Dragoon Castle - Entrance (1054) |
| 0B5 | `$7E:06D6` bit 5 | Freedom: Will's airplane flies | Will's house (E of Nirlake) (953) | Freedom (843), Freedom (Modern) (854), Freedom (Modern) - Children (859), Freedom (Modern) - Children - Room 1 (860) and 2 more |
| 0B6 | `$7E:06D6` bit 6 | Litz: Glassmaker has the Crystal |  | Litz (920), Litz (Modern) (928) |
| 0B7 | `$7E:06D6` bit 7 |  |  | Litz (919), Litz (Modern) (930) |
| 0B8 | `$7E:06D7` bit 0 |  | Lhasa (132) | Lhasa (126) |
| 0B9 | `$7E:06D7` bit 1 |  |  | Crysta - Fortune Teller (31), Quintet - Lab (82), Tierfelz (84), Quintet - Crashpad (117) and 42 more |
| 0BA | `$7E:06D7` bit 2 |  |  | Crysta - Elder's house (11), Crysta - Elder's - Group of guys (12), Yunkou - Hotel - 2nd Floor - Beds (976) |
| 0BB | `$7E:06D7` bit 3 |  |  | Crysta - Elder's house (11), Crysta - Elder's - Group of guys (12), Yunkou - Hotel - 2nd Floor - Beds (976) |
| 0BC | `$7E:06D7` bit 4 | Dragoon Castle: Throne room seen |  | Dragoon Castle - Throne Room (1063), Dragoon Castle (1071) |
| 0BD | `$7E:06D7` bit 5 | Dragoon Castle: Chain is down |  | Dragoon Castle (1071) |
| 0BE | `$7E:06D7` bit 6 |  |  | Dragoon Castle (1064) |
| 0BF | `$7E:06D7` bit 7 |  |  | Dragoon Castle (1064) |
| 0C1 | `$7E:06D8` bit 1 |  | Yunkou - Lon's - 2nd Floor - Lon (972) | Yunkou - Lon's (971) |
| 0C2 | `$7E:06D8` bit 2 | Dragoon Castle: Meilin's words upstairs | Dragoon Castle (1059) | Yunkou - Hotel - 2nd Floor - Beds (976), Dragoon Castle - NE (1057), Dragoon Castle (1059) |
| 0C3 | `$7E:06D8` bit 3 | Dragoon Castle: Meilin's scolding | Dragoon Castle (1071) | Dragoon Castle (1059), Dragoon Castle - Throne Room (1063) |
| 0C4 | `$7E:06D8` bit 4 |  | Dragoon Castle (1064) | Dragoon Castle (1062), Dragoon Castle - Throne Room (1063) |
| 0C5 | `$7E:06D8` bit 5 |  |  | Dragoon Castle (1062), Dragoon Castle - Throne Room (1063) |
| 0C6 | `$7E:06D8` bit 6 |  | Dragoon Castle (1062) | Dragoon Castle (1062), Dragoon Castle - Throne Room (1063) |
| 0C7 | `$7E:06D8` bit 7 |  | Dragoon Castle - Throne Room (1063) | Dragoon Castle - Throne Room (1063) |
| 0C8 | `$7E:06D9` bit 0 |  |  | Dragoon Castle - Entrance (1054) |
| 0C9 | `$7E:06D9` bit 1 |  |  | Dragoon Castle (1062), Dragoon Castle - Throne Room (1063) |
| 0CA | `$7E:06D9` bit 2 |  | Dragoon Castle - Throne Room (1063) | Dragoon Castle - -2nd Floor (1061), Dragoon Castle (1062), Dragoon Castle - Throne Room (1063) |
| 0CB | `$7E:06D9` bit 3 |  | Dragoon Castle (1065) | Dragoon Castle (1062), Dragoon Castle - Throne Room (1063) |
| 0CC | `$7E:06D9` bit 4 |  | Dragoon Castle - -2nd Floor (1061) | Dragoon Castle - Entrance (1054), Dragoon Castle - -2nd Floor (1061), Dragoon Castle (1062) |
| 0CD | `$7E:06D9` bit 5 |  |  | Dragoon Castle - NE (1057) |
| 0CE | `$7E:06D9` bit 6 |  | Yunkou - Lon's - 2nd Floor - Lon (972) | Yunkou - Lon's - 2nd Floor - Lon (972) |
| 0CF | `$7E:06D9` bit 7 |  | Yunkou - Lon's - 2nd Floor - Lon (972) | Yunkou - Lon's - 2nd Floor - Lon (972) |
| 0D0 | `$7E:06DA` bit 0 |  | Yunkou - Lon's - 2nd Floor - Lon (972) | Yunkou - Lon's - 2nd Floor - Lon (972) |
| 0D1 | `$7E:06DA` bit 1 |  | Yunkou - Medicine - 2nd Floor - Doctor (970) | Yunkou - Medicine - 2nd Floor - Doctor (970), Yunkou - Lon's - 2nd Floor - Lon (972) |
| 0D2 | `$7E:06DA` bit 2 |  | Yunkou - Lon's - 2nd Floor - Lon (972) | Yunkou - Lon's - 2nd Floor - Lon (972) |
| 0D3 | `$7E:06DA` bit 3 |  | Yunkou - Hotel - 2nd Floor - Beds (976) | Yunkou - Medicine - 2nd Floor - Doctor (970) |
| 0D4 | `$7E:06DA` bit 4 |  | Yunkou - Hotel - 2nd Floor - Beds (976) | Yunkou (968), Yunkou - Medicine - 2nd Floor - Doctor (970), Yunkou - Hotel - 2nd Floor - Beds (976) |
| 0D5 | `$7E:06DA` bit 5 |  | Yunkou - Medicine - 2nd Floor - Doctor (970) | Yunkou - Hotel - 2nd Floor - Beds (976) |
| 0D6 | `$7E:06DA` bit 6 |  | Yunkou (968) | Yunkou (968) |
| 0D7 | `$7E:06DA` bit 7 |  | Yunkou (968) | Yunkou (968), Dragoon Castle - Entrance (1054) |
| 0D8 | `$7E:06DB` bit 0 |  | Crysta - Elder's - Ark (15) |  |
| 0D9 | `$7E:06DB` bit 1 | Freedom: Woman in the pub has the Wine |  | Loire (190), Loire - Winery (191), Loire - 1st Ave. (211), Loire - 2nd Ave. - Winery (226) and 5 more |
| 0DA | `$7E:06DB` bit 2 |  |  | Loire - Rocco Apartments (829), Loire - Magazine (841), Loire - Furniture (842) |
| 0DB | `$7E:06DB` bit 3 | Loire: Rich has Matis's Painting | Rich's - House - Room 1 (1100) | Loire - Marcel (204), Loire - 1st Ave. - Marcel (213), Loire - Marcel - Room 1 (243), Rich's - House - Room 1 (1100) |
| 0DC | `$7E:06DB` bit 4 | Loire: Matis knows about Rich | Loire - Marcel (204), Loire - 1st Ave. - Marcel (213), Loire - Marcel - Room 1 (243) | Loire (190), Loire - Marcel (204), Loire - 1st Ave. (211), Loire - 1st Ave. - Marcel (213) and 4 more |
| 0DF | `$7E:06DB` bit 7 | Litz: Sailor has the Tin Sheet | Litz (919), Litz (Modern) (930) | Litz (919), Litz (Modern) (930) |
| 0E0 | `$7E:06DC` bit 0 |  |  | Crysta - Fortune Teller (31), Penginea (149), Penginea - Iglo (151), Loire - Fortune Teller (209) and 4 more |
| 0E3 | `$7E:06DC` bit 3 | Loire: Talked to Pierre | Loire - 1st Ave. - Pierre (214), Loire - Pierre - Room 1 (245) | Loire (190), Loire - 1st Ave. (211), Loire - 1st Ave. - Pierre (214), Loire - Pierre - Room 1 (245) |
| 0E4 | `$7E:06DC` bit 4 | Freedom: Will draws the Airfield Plans |  | Will's house (E of Nirlake) (953) |
| 0E7 | `$7E:06DC` bit 7 |  | Will's house (E of Nirlake) (953) | Will's house (E of Nirlake) (953) |
| 0E8 | `$7E:06DD` bit 0 | Loire Castle: Audience: King | Loire Castle - 2nd Floor - Room 1 - Room 3 (Throne Room) (168) | Loire Castle - 2nd Floor - Room 1 - Room 3 (Throne Room) (168) |
| 0E9 | `$7E:06DD` bit 1 | Bridge: Man has the logs | Colorado (No bridge) (120) | Molly - House (116), Colorado (No bridge) (120) |
| 0EA | `$7E:06DD` bit 2 | Nirlake: Cook got the burger | Nirlake - Burger Guy (947), Nirlake (Modern) (1077) | Freedom - Tom (852), Freedom (Modern) - Tom (861), Freedom (Modern) -  Stoma's (903), Nirlake (942) and 3 more |
| 0EB | `$7E:06DD` bit 3 | Nirlake: Burnt down |  | Nirlake- East (943), Will's house (E of Nirlake) (953), Nirlake (Modern) - Hotel - 2nd Floor (1086) |
| 0EC | `$7E:06DD` bit 4 | Nirlake: Rebuilt |  | Freedom - Bell (845), Freedom (Modern) - Bell (857), Nirlake- East (943), Will's house (E of Nirlake) (953) |
| 0ED | `$7E:06DD` bit 5 | Loire: Silent girl has the flower |  | Nomadic people - Tent (137), Yunkou - Apartment - Family (978) |
| 0EE | `$7E:06DD` bit 6 |  | Yunkou - Apartment - Family (978) | Yunkou - Apartment - Family (978) |
| 0EF | `$7E:06DD` bit 7 |  | Yunkou - Apartment - Family (978) | Nomadic people - Tent (137), Yunkou - Apartment - Family (978) |
| 0F2 | `$7E:06DE` bit 2 | Engine: Map 2 entered via COP 18 | Litz (937), Freedom Harbour (938), Liotto Harbour (939) |  |
| 0F3 | `$7E:06DE` bit 3 | Engine: World map entered via COP 17 |  |  |
| 0F4 | `$7E:06DE` bit 4 |  | Liotto Harbour (939) | Litz (937), Freedom Harbour (938), Liotto Harbour (939) |
| 0FB | `$7E:06DF` bit 3 |  | ; cleared: Savescreen (4) | Savescreen (4) |
| 0FC | `$7E:06DF` bit 4 |  | ; cleared: Savescreen (4) | Savescreen (4) |
| 0FE | `$7E:06DF` bit 6 | Story: Ark has the box (menu on SELECT) | Norfest (400), Norfest - early forest (404), Sylvain Castle - Courtyard (470), Sylvain Castle - outside the Royalty Room (471) and 10 more |  |
| 0FF | `$7E:06DF` bit 7 | Engine: Box is shut: a fight or a scene | Ra Tree - Boss (320), Eklemata - Boss (395), Louran - north side - room 2 - cellar (464), Canyon - Boss (Mud Man) (537) and 7 more |  |

## Underworld, dungeons and scenes (100-1FF)

| Flag | Address | Name | Set | Asked |
|---|---|---|---|---|
| 100 | `$7E:06E0` bit 0 | Towers: First talk in front of tower 1 done | Tower 1 (256) | Tower 1 (256) |
| 101 | `$7E:06E0` bit 1 | Towers: Tower 1 done | Restore souls of Weaver's house (60), Restore souls of Mill's house (61), Restore souls of three people outside (62), Restore souls of Elder's house (63) and 1 more | Crysta (10), Crysta - Elder's house (11), Crysta - Elder's - Group of guys (12), Crysta - Elder's - Entrance (13) and 23 more |
| 103 | `$7E:06E0` bit 3 | Towers: Tower 2 done | Restore souls of Weaver's house (60), Restore souls of Mill's house (61), Restore souls of three people outside (62), Restore souls of Elder's house (63) and 1 more | Crysta (10), Crysta - Elder's house (11), Crysta - Elder's - Group of guys (12), Crysta - Elder's - Entrance (13) and 18 more |
| 105 | `$7E:06E0` bit 5 | Towers: Tower 3 done | Restore souls of Weaver's house (60), Restore souls of Mill's house (61), Restore souls of three people outside (62), Restore souls of Elder's house (63) and 1 more | Crysta (10), Crysta - Elder's house (11), Crysta - Elder's - Group of guys (12), Crysta - Elder's - Entrance (13) and 18 more |
| 107 | `$7E:06E0` bit 7 | Towers: Tower 4 done | Restore souls of Weaver's house (60), Restore souls of Mill's house (61), Restore souls of three people outside (62), Restore souls of Elder's house (63) and 1 more | Crysta (10), Crysta - Elder's house (11), Crysta - Elder's - Group of guys (12), Crysta - Elder's - Entrance (13) and 18 more |
| 109 | `$7E:06E1` bit 1 | Towers: Tower 5 done | Restore souls of Weaver's house (60), Restore souls of Mill's house (61), Restore souls of three people outside (62), Restore souls of Elder's house (63) and 1 more | Crysta (10), Crysta - Elder's house (11), Crysta - Weaver's (19), Chicken (118) and 5 more |
| 10B | `$7E:06E1` bit 3 |  | Tower 1 - 2nd Floor (258) | Tower 1 - 2nd Floor (258) |
| 111 | `$7E:06E2` bit 1 |  | Tower 3 - 3rd Floor (273) | Tower 3 - 3rd Floor (273) |
| 112 | `$7E:06E2` bit 2 |  | Tower 3 - 4F (274) | Tower 3 - 4F (274) |
| 113 | `$7E:06E2` bit 3 |  | Tower 1 - 3F (259) |  |
| 114 | `$7E:06E2` bit 4 |  | Tower 1 - 5th Floor (261) | Tower 1 - 5th Floor (261) |
| 115 | `$7E:06E2` bit 5 | Towers: Talked to the face on tower 1 | Tower 1 (256) | Tower 1 (256) |
| 116 | `$7E:06E2` bit 6 |  | Tower 2 - 1F (264) |  |
| 117 | `$7E:06E2` bit 7 |  | Tower 2 - 5th Floor (268) | Tower 2 - 5th Floor (268) |
| 118 | `$7E:06E3` bit 0 |  | Tower 2 - 2F (265) |  |
| 11A | `$7E:06E3` bit 2 |  |  | Tower 3 - 5th Floor (275) |
| 11B | `$7E:06E3` bit 3 |  | Tower 4 - 1st Floor (280) |  |
| 11C | `$7E:06E3` bit 4 |  | Tower 4 - 1st Floor (280) | Tower 4 - 1st Floor (280) |
| 11D | `$7E:06E3` bit 5 |  | Tower 4 - Boss (283) | Tower 4 - 3F (282) |
| 11E | `$7E:06E3` bit 6 |  | Resurrection Secret 1 (298), Resurrection Secret 2 (299) | Resurrection Secret 1 (298), Resurrection Secret 2 (299) |
| 11F | `$7E:06E3` bit 7 | Towers: Mu raised | Resurrection Secret 1 (298), Resurrection Secret 2 (299) | Resurrection Secret 1 (298), Resurrection Secret 2 (299) |
| 120 | `$7E:06E4` bit 0 | Towers: Polynesia raised | Resurrection Secret 1 (298), Resurrection Secret 2 (299) | Resurrection Secret 1 (298), Resurrection Secret 2 (299) |
| 121 | `$7E:06E4` bit 1 | Ra Tree: Remark "an underground cavern" seen | Ra Tree (303) | Ra Tree (303) |
| 127 | `$7E:06E4` bit 7 |  | Canyon (531), map 1148 (1148) | Canyon (531) |
| 128 | `$7E:06E5` bit 0 |  | Canyon (536) | Canyon (536), Canyon - Boss (Mud Man) (537) |
| 129 | `$7E:06E5` bit 1 |  | Eklemata - Boss (395) | Eklemata - Boss (395) |
| 12A | `$7E:06E5` bit 2 | Astarica: The two at the altar seen | Astarica - Altar (637) | Crysta - Fortune Teller (31), Loire - Fortune Teller (209), Astarica - temple (293), Astarica - Altar (637) and 2 more |
| 12B | `$7E:06E5` bit 3 | Great Lakes: Will is saved | Great Lakes Cavern (587) | Great Lakes Cavern (587), Will's house (E of Nirlake) (953) |
| 12F | `$7E:06E5` bit 7 |  |  | Eklemata (371) |
| 130 | `$7E:06E6` bit 0 |  | Zue - entrance (350), Zue (351), Zue - first chests (352), Zue - south of the 1st Rainfall Altar (354) and 3 more | Zue - entrance (350), Zue - first chests (352), Zue (353), Zue - south of the 1st Rainfall Altar (354) and 1 more |
| 132 | `$7E:06E6` bit 2 |  | Louran - inn room (426) | Louran - inn room (426) |
| 133 | `$7E:06E6` bit 3 |  | Louran - north side - room 2 - cellar (464) | Louran (Zombies) (420), Louran west side (Zombies) (421), Louran town center (Zombies) (422), Louran (423) and 16 more |
| 134 | `$7E:06E6` bit 4 |  |  | Louran north side (Zombies) (424), Louran - Graveyard (425) |
| 135 | `$7E:06E6` bit 5 | Sylvain Castle: Scene with the painting seen | Sylvain Castle (472) | Sylvain Castle (472) |
| 137 | `$7E:06E6` bit 7 |  | Norfest - Entrance (418) | Norfest - Entrance (418) |
| 138 | `$7E:06E7` bit 0 |  | Norfest - dark area (408), Sylvain Castle - Courtyard (470) | Sylvain Castle - Courtyard (470) |
| 139 | `$7E:06E7` bit 1 |  | Sylvain Castle (481) | Sylvain Castle (481) |
| 13B | `$7E:06E7` bit 3 |  | Sylvain Castle - outside the Royalty Room (471) | Sylvain Castle - outside the Royalty Room (471) |
| 13C | `$7E:06E7` bit 4 |  | Sylvain Castle (489) | Sylvain Castle - chandelier room (482), Sylvain Castle (489) |
| 13D | `$7E:06E7` bit 5 |  | Sylvain Castle (489) | Sylvain Castle - chandelier room (482), Sylvain Castle (489) |
| 13E | `$7E:06E7` bit 6 |  | Sylvain Castle (489) | Sylvain Castle - chandelier room (482), Sylvain Castle (489) |
| 13F | `$7E:06E7` bit 7 | Norfest: Dark forest: a shape crossed the way | Norfest - dark area (408) | Norfest - dark area (408) |
| 140 | `$7E:06E8` bit 0 | Storkolm: Scene at the village seen | Storkolm - Night (500) | Storkolm - Night (500) |
| 141 | `$7E:06E8` bit 1 | Norfest: Scream from behind, and Meilin | Norfest (411) | Norfest (400), Norfest - early forest (404), Norfest - after the broken bridge (407), Norfest - dark area (408) and 5 more |
| 142 | `$7E:06E8` bit 2 | Louran: By night: remark about the walking corpses seen | Louran - House (427) | Louran - House (427) |
| 143 | `$7E:06E8` bit 3 | Louran: By night: scarf seen | Louran - Mei Ling's room (437) | Louran - Mei Ling's room (437) |
| 144 | `$7E:06E8` bit 4 |  | Louran north side (Zombies) (424) | Louran north side (Zombies) (424) |
| 145 | `$7E:06E8` bit 5 |  |  | Louran north side (Zombies) (424), Louran - north side - room 2 (463) |
| 146 | `$7E:06E8` bit 6 |  | Louran - north side - room 2 (463) | Louran - north side - room 2 (463), Louran - north side - room 2 - cellar (464) |
| 147 | `$7E:06E8` bit 7 |  |  | Louran - north side - room 2 - cellar (464) |
| 148 | `$7E:06E9` bit 0 |  | Storkolm - House (501) | Loire Castle (156), Loire Castle - Room 1 - Room 1 - Room 1 (Bedrooms) (163), Loire Castle - Room 1 - Room 2 - Room 1 (Kitchen) (164), Loire Castle - 2nd Floor - Room 1 - Room 3 (Library) (165) and 13 more |
| 149 | `$7E:06E9` bit 1 |  | Sylvain Castle (490) | Sylvain Castle - Courtyard (470), Sylvain Castle (472), Sylvain Castle - chandelier room (482), Sylvain Castle - Throne room (485) and 1 more |
| 14A | `$7E:06E9` bit 2 | Zue: Altar 1 solved | Zue - Altar 1 (364) | Zue - entrance (350), Zue (351), Zue - first chests (352), Zue - south of the 1st Rainfall Altar (354) and 4 more |
| 14B | `$7E:06E9` bit 3 | Zue: Altar 2 solved | Tower 2 - 5th Floor (268), Zue - Altar 2 (365) | Zue - entrance (350), Zue (351), Zue - first chests (352), Zue - south of the 1st Rainfall Altar (354) and 4 more |
| 14C | `$7E:06E9` bit 4 | Zue: Altar 3 solved | Zue - Altar 3 (366) | Zue - entrance (350), Zue (351), Zue - first chests (352), Zue - south of the 1st Rainfall Altar (354) and 4 more |
| 150 | `$7E:06EA` bit 0 |  | Zue - south of the 1st Rainfall Altar (354) | Zue - south of the 1st Rainfall Altar (354) |
| 152 | `$7E:06EA` bit 2 |  | Louran north side (Zombies) (424) | Lhasa (121), Nomadic people (136), Louran (Zombies) (420), Louran north side (Zombies) (424) and 3 more |
| 153 | `$7E:06EA` bit 3 |  | Sylvain Castle (493) | Sylvain Castle - Courtyard (470), Sylvain Castle - outside the Royalty Room (471), Sylvain Castle (493) |
| 155 | `$7E:06EA` bit 5 |  |  | Canyon (531) |
| 156 | `$7E:06EA` bit 6 |  |  | Canyon (532) |
| 157 | `$7E:06EA` bit 7 |  |  | Canyon (533) |
| 158 | `$7E:06EB` bit 0 |  |  | Canyon (534) |
| 159 | `$7E:06EB` bit 1 |  |  | Canyon (535) |
| 15A | `$7E:06EB` bit 2 |  | Lab - under the machines (552) | Lab (551), Lab - under the machines (552) |
| 15B | `$7E:06EB` bit 3 |  | Lab - under the machines (552) | Lab - Elevator (550), Lab (551), Lab - under the machines (552) |
| 15C | `$7E:06EB` bit 4 |  |  | Sylvain Castle - outside the Royalty Room (471), Lab (560) |
| 15D | `$7E:06EB` bit 5 | Chapters: Wake-up scene on the surface seen | Portal - Overworld (296) | Portal - Overworld (296) |
| 15E | `$7E:06EB` bit 6 |  |  | Portal - Overworld (296), Guiana (520) |
| 15F | `$7E:06EB` bit 7 |  |  | Nature restored (71), Lumina (72), Grecliff - Boss (Infernalos) (333), Guiana (520) and 1 more |
| 160 | `$7E:06EC` bit 0 |  |  | Safarium (83), Tierfelz (84), Tierfelz cave (85), Zue - Stormkeeper (368) and 1 more |
| 161 | `$7E:06EC` bit 1 |  |  | Nature restored (71), Lumina (72), Safarium (77), Windvale (80) and 9 more |
| 162 | `$7E:06EC` bit 2 |  |  | Tierfelz (84), Canyon (530), Canyon - Boss (Mud Man) (537), Suncoast (Modern) - Zoo (1019) |
| 163 | `$7E:06EC` bit 3 |  |  | Sylvain Castle (492), Sylvain Castle - Boss (Bloody Mary) (631), Litz (914), Litz (Modern) (932) |
| 164 | `$7E:06EC` bit 4 |  |  | Lab (559) |
| 165 | `$7E:06EC` bit 5 |  |  | Great Lakes Cavern (579) |
| 166 | `$7E:06EC` bit 6 |  |  | Lab (559) |
| 167 | `$7E:06EC` bit 7 |  |  | Lhasa (126), Lab (559), Neotokio (984) |
| 168 | `$7E:06ED` bit 0 | Great Lakes: Shadow in the cavern seen | Great Lakes Cavern - 2nd waterfall (573) | Great Lakes Cavern - 2nd waterfall (573) |
| 169 | `$7E:06ED` bit 1 |  | Mermaid Tower - 4th sub floor - Boss (Big Fish) (544) | Mermaid Tower - Top (540), Mermaid Tower - entrance (541), Mermaid Tower - 2nd sub floor (542), Mermaid Tower - 3rd sub floor (543) and 2 more |
| 16A | `$7E:06ED` bit 2 |  | Mermaid Tower - entrance (541) | Mermaid Tower - Top (540), Mermaid Tower - entrance (541) |
| 16B | `$7E:06ED` bit 3 |  | Canyon (539) | Canyon (539) |
| 16C | `$7E:06ED` bit 4 |  |  | Eklemata (391) |
| 16D | `$7E:06ED` bit 5 |  |  | Eklemata (392) |
| 16E | `$7E:06ED` bit 6 |  | Sylvain Castle - Entrance (469) | Sylvain Castle (472) |
| 16F | `$7E:06ED` bit 7 | Neotokio: Sewers: stench | Neotokio Sewers (590) | Neotokio Sewers (590) |
| 170 | `$7E:06EE` bit 0 | Neotokio: Sewers: chase with the lion | Neotokio Sewers - narrow passage (595) | Neotokio Sewers - narrow passage (595) |
| 171 | `$7E:06EE` bit 1 | Neotokio: Sewers: lion is tame | Neotokio Sewers (598) | Neotokio Sewers (598) |
| 172 | `$7E:06EE` bit 2 |  | Neotokio Sewers (598) | Crysta - Fortune Teller (31), Loire - Fortune Teller (209), Neotokio Sewers (598), Nirlake - Fortunes (955) and 1 more |
| 173 | `$7E:06EE` bit 3 | Labtower: Scene 1 of 4 seen | Labtower (600) | Labtower (600) |
| 174 | `$7E:06EE` bit 4 | Labtower: Scene 2 of 4 seen | Labtower (600) | Labtower (600) |
| 175 | `$7E:06EE` bit 5 | Labtower: Scene 3 of 4 seen | Labtower (601) | Labtower (601) |
| 176 | `$7E:06EE` bit 6 | Labtower: Scene 4 of 4 seen | Labtower (602) | Labtower (602) |
| 177 | `$7E:06EE` bit 7 | Labtower: Crane seen | Labtower (603) | Labtower (603) |
| 178 | `$7E:06EF` bit 0 |  | Airsrock (521) | Crysta - Fortune Teller (31), Loire - Fortune Teller (209), Airsrock (521), Nirlake - Fortunes (955) and 3 more |
| 179 | `$7E:06EF` bit 1 | Dryvale: Starstone 1 held up |  | Dryvale (517) |
| 17A | `$7E:06EF` bit 2 | Dryvale: Starstone 2 held up |  | Dryvale (517) |
| 17B | `$7E:06EF` bit 3 | Dryvale: Starstone 3 held up |  | Dryvale (517) |
| 17C | `$7E:06EF` bit 4 | Dryvale: Starstone 4 held up |  | Dryvale (517) |
| 17D | `$7E:06EF` bit 5 | Dryvale: Starstone 5 held up |  | Dryvale (517) |
| 17E | `$7E:06EF` bit 6 | Dryvale: First remark seen | Dryvale (517) | Dryvale (517) |
| 17F | `$7E:06EF` bit 7 |  | Astarica - temple (293) | Astarica - temple (293) |
| 180 | `$7E:06F0` bit 0 |  | Desert (634) | Crysta - Fortune Teller (31), Loire - Fortune Teller (209), Desert (634), Nirlake - Fortunes (955) and 1 more |
| 181 | `$7E:06F0` bit 1 |  | Lab (557) | Sylvain Castle (481), Lab - Elevator (550), Lab (557) |
| 182 | `$7E:06F0` bit 2 |  | Lab (558) | Lab - Elevator (550) |
| 183 | `$7E:06F0` bit 3 |  |  | Storkolm - House (502), Storkolm - House - Ark's room (505) |
| 184 | `$7E:06F0` bit 4 |  |  | Storkolm - House - Cellar - Chest (515) |
| 185 | `$7E:06F0` bit 5 |  | Norfest (400), Norfest - early forest (404), Sylvain Castle - Courtyard (470), Sylvain Castle - outside the Royalty Room (471) and 10 more | Storkolm - House - Ark's room (505), Storkolm - House - Cellar - Chest (515) |
| 186 | `$7E:06F0` bit 6 |  |  | Chapter - Text (297), Storkolm - Night (500), Storkolm - House - Ark's room (505), Dryvale (517) |
| 187 | `$7E:06F0` bit 7 |  | Airship (658) | Airship (658) |
| 188 | `$7E:06F1` bit 0 | Airship: Time Bomb 1 set |  | Airship (658) |
| 189 | `$7E:06F1` bit 1 | Airship: Time Bomb 2 set |  | Airship (659) |
| 18A | `$7E:06F1` bit 2 | Airship: Time Bomb 3 set |  | Airship (660) |
| 18B | `$7E:06F1` bit 3 | Airship: Time Bomb 4 set |  | Airship (660) |
| 18C | `$7E:06F1` bit 4 | Airship: Time Bomb 5 set |  | Airship (654) |
| 18D | `$7E:06F1` bit 5 | Airship: Time Bomb 6 set |  | Airship (654) |
| 18E | `$7E:06F1` bit 6 | Airship: Time Bomb 7 set |  | Airship (653) |
| 190 | `$7E:06F2` bit 0 |  | Airship (659) | Airship (659) |
| 191 | `$7E:06F2` bit 1 |  | Airship (660) | Airship (660) |
| 192 | `$7E:06F2` bit 2 | Labtower: Lasers seen | Labtower (604) | Labtower (604) |
| 193 | `$7E:06F2` bit 3 | Labtower: Fyda seen |  | Labtower (607) |
| 194 | `$7E:06F2` bit 4 | Airship: Take-off seen | Airship Middle (651) | Airship Middle (651) |
| 195 | `$7E:06F2` bit 5 |  |  | Airship Bottom (652), Airship (662) |
| 196 | `$7E:06F2` bit 6 | Airship: Finale begins (no way back) | Airship Bottom (652) | Crysta (10), Crysta - Elder's house (11), Crysta - Elder's - Group of guys (12), Crysta - Elder's - Entrance (13) and 22 more |
| 197 | `$7E:06F2` bit 7 |  | Crysta (10), Crysta - Elder's - Group of guys (12), Crysta - Elder's - Entrance (13), Crysta - Elder's - Two guys (16) and 8 more | Crysta (10), Crysta - Elder's house (11), Crysta - Elder's - Group of guys (12), Crysta - Elder's - Entrance (13) and 14 more |
| 198 | `$7E:06F3` bit 0 | Airship: Portal after it seen | Portal - Underworld (295) | Portal - Underworld (295) |
| 199 | `$7E:06F3` bit 1 |  | Crysta - Elder's house (11) | Crysta (10), Crysta - Elder's house (11) |
| 19A | `$7E:06F3` bit 2 |  | Crysta (10) | Crysta (10) |
| 19B | `$7E:06F3` bit 3 |  |  | Tower 5 - 1st Floor (285) |
| 19C | `$7E:06F3` bit 4 | Ra Tree: Yomi talked about the Giant Leaves | Ra Tree - flower room (315) | Ra Tree - flower room (315) |
| 19D | `$7E:06F3` bit 5 |  | Portal - Overworld (296) | Portal - Overworld (296) |
| 19E | `$7E:06F3` bit 6 |  |  | Grecliff - south room (343) |
| 19F | `$7E:06F3` bit 7 | Storkolm: Wolves leave Ark alone | Storkolm - Night (500) | Storkolm - Night (500) |
| 1A0 | `$7E:06F4` bit 0 | Ra Tree: Lily is saved | Ra Tree (313) | Ra Tree (313), Ra Tree - flower room (315) |
| 1A1 | `$7E:06F4` bit 1 |  |  | Great Lakes Cavern (587) |
| 1A2 | `$7E:06F4` bit 2 |  | Louran (Zombies) (420) | Louran (Zombies) (420) |
| 1A3 | `$7E:06F4` bit 3 | Zue: Remark at the rock wall seen | Zue - river area (359) | Zue - river area (359) |
| 1A4 | `$7E:06F4` bit 4 |  |  | Eklemata - Boss (395) |
| 1A5 | `$7E:06F4` bit 5 |  |  | Lab - Boss (Megatron) (561) |
| 1A6 | `$7E:06F4` bit 6 |  | Tower 5 - 5th Floor - Part B (290) | Tower 5 - 5th Floor - Part B (290) |
| 1A7 | `$7E:06F4` bit 7 | Eklemata: Yeti in the hot spring seen | Eklemata (394) | Eklemata (394) |
| 1A8 | `$7E:06F5` bit 0 |  | Neotokio - Police (985) | Neotokio - Police (985), Neotokio - Underground (992) |
| 1A9 | `$7E:06F5` bit 1 | Neotokio: Sewers: scream | Neotokio Sewers - behind crawlhole (594) | Neotokio Sewers (590), Neotokio Sewers - behind crawlhole (594) |
| 1AA | `$7E:06F5` bit 2 | Neotokio: Sewers: lion seen | Neotokio Sewers (591) | Neotokio Sewers (590) |
| 1AB | `$7E:06F5` bit 3 |  | Neotokio - Underground (992) | Neotokio - Underground (992) |
| 1AC | `$7E:06F5` bit 4 |  | ; cleared: Crysta - Elder's - Ark (15) | Crysta (10), Crysta - Elder's house (11), Crysta - Elder's - Group of guys (12), Crysta - Elder's - Entrance (13) and 17 more |
| 1AD | `$7E:06F5` bit 5 | Lab: Scene at the computer seen | Lab (558) | Lab (558) |
| 1AE | `$7E:06F5` bit 6 |  | Lab (558) | Lab (558) |
| 1AF | `$7E:06F5` bit 7 |  | Portal - Overworld (296) | Portal - Overworld (296), Resurrection Secret 1 (298), Resurrection Secret 2 (299), Warp to overworld (513) |
| 1B0 | `$7E:06F6` bit 0 |  | Storkolm - Night (500) | Lhasa (122), Storkolm - Night (500) |
| 1B1 | `$7E:06F6` bit 1 |  | Great Lakes Cavern - Boss (Hitoderon) (588), Sylvain Castle - Boss (Bloody Mary) (631) | Crysta (10) |
| 1B2 | `$7E:06F6` bit 2 |  | Crysta - Weaver's - Elle (20) | Crysta - Weaver's - Elle (20) |
| 1B3 | `$7E:06F6` bit 3 |  | Crysta - Elder's house (11) | Crysta - Elder's house (11) |
| 1B4 | `$7E:06F6` bit 4 | Ending: The last scene | Crysta - Elder's - Ark (15) | Storkolm - House (503) |
| 1B5 | `$7E:06F6` bit 5 |  | Louran - House (431) | Louran - House (431) |
| 1B6 | `$7E:06F6` bit 6 |  |  | Ra Tree - Boss (320) |
| 1B7 | `$7E:06F6` bit 7 | Storkolm: Meilin said goodbye | Storkolm - Night (500) | Norfest (400), Norfest - early forest (404), Norfest - after the broken bridge (407), Norfest - dark area (408) and 5 more |
| 1B8 | `$7E:06F7` bit 0 | Eklemata: Remark before the avalanche seen | Eklemata (372) | Eklemata (372) |

## Towns and quests (200-33F)

| Flag | Address | Name | Set | Asked |
|---|---|---|---|---|
| 200 | `$7E:0700` bit 0 |  | Nomadic people - Tent (137) | Yunkou - Apartment - Family (978) |
| 201 | `$7E:0700` bit 1 | Yunkou: Family: done | Yunkou - Apartment - Family (978) | Yunkou - Apartment - Family (978), Suncoast (Modern) - Hotel - 2nd Floor (1024) |
| 202 | `$7E:0700` bit 2 | Freedom: Bell's message: Ark was asked | Freedom - Bell (845), Freedom (Modern) - Bell (857) | Freedom - Bell (845), Freedom (Modern) - Bell (857), Nirlake - Lovers (951), Dragoon Castle (1062) and 1 more |
| 203 | `$7E:0700` bit 3 | Freedom: Bell's message: Amanda knows | Nirlake - Lovers (951), Nirlake (Modern) - Apartments - Room 2 (1095) | Freedom - Bell (845), Freedom (Modern) - Bell (857), Nirlake - Lovers (951), Nirlake (Modern) - Apartments - Room 2 (1095) |
| 204 | `$7E:0700` bit 4 |  | Freedom - Bell (845), Freedom (Modern) - Bell (857) | Freedom - Bell (845), Freedom - Bar (847), Freedom (Modern) - Bell (857), Freedom (Modern) - Hotel - Pub (870) and 1 more |
| 205 | `$7E:0700` bit 5 |  | Colorado (No bridge) (120) | Colorado (No bridge) (120), Dragoon Castle - NE (1057) |
| 206 | `$7E:0700` bit 6 |  | Freedom - Bell (845), Freedom (Modern) - Bell (857) | Freedom - Bell (845), Freedom (Modern) - Bell (857) |
| 207 | `$7E:0700` bit 7 | Freedom: Bell's thanks |  | Freedom - Bell (845), Freedom - Bar (847), Freedom (Modern) - Bell (857), Freedom (Modern) - Hotel - Pub (870) and 1 more |
| 208 | `$7E:0701` bit 0 |  | Freedom - Bar (847) | Freedom - Bar (847) |
| 209 | `$7E:0701` bit 1 | Freedom: Bell's thanks, second part | Freedom - Bell (845), Freedom (Modern) - Bell (857) |  |
| 20A | `$7E:0701` bit 2 |  | Suncoast - House (Beef guy) (1014) | Suncoast - House (Beef guy) (1014) |
| 20B | `$7E:0701` bit 3 | Freedom: Stoma has the Tasty Meat |  | Freedom - Tom (852), Freedom (Modern) - Tom (861), Freedom (Modern) -  Stoma's (903), Suncoast - Cows (1005) and 2 more |
| 20C | `$7E:0701` bit 4 | Freedom: Stoma has the Tinned Sardines |  | Freedom - Tom (852), Freedom (Modern) - Tom (861), Freedom (Modern) -  Stoma's (903), Litz (919) and 1 more |
| 20D | `$7E:0701` bit 5 | Suncoast: Mayor has the Airfield Plans |  | Suncoast - Cows (1005), Suncoast - House (Beef guy) (1014), Suncoast - Square (1016), Suncoast (Modern) - Apartments - 2nd Floor - Room 1 (1029) and 1 more |
| 20E | `$7E:0701` bit 6 | Litz: Sailor knows about Stoma | Litz (919), Litz (Modern) (930) |  |
| 20F | `$7E:0701` bit 7 | Freedom: Eddy's light |  | Loire (190), Loire - 1st Ave. (211), Freedom (Modern) - John (855), Freedom (Modern) - John - 1st floor (881) and 2 more |
| 210 | `$7E:0702` bit 0 | Nirlake's letters: Rich has his | Rich's - House - Room 1 (1100) | Nirlake- East (943), Nirlake - Ruins (954), Nirlake (Modern) (1077), Nirlake (Modern) - Tourist (1078) and 3 more |
| 211 | `$7E:0702` bit 1 | Nirlake's letters: Matis has his |  | Loire - Marcel (204), Loire - 1st Ave. - Marcel (213), Loire - Marcel - Room 1 (243), Nirlake- East (943) and 5 more |
| 212 | `$7E:0702` bit 2 | Nirlake's letters: Marily has hers | Loire - 2nd Ave. - Mary - Room 1 (236), Loire - Marry (835) | Loire - 2nd Ave. - Mary - Room 1 (236), Loire - Marry (835), Nirlake- East (943), Nirlake - Ruins (954) and 4 more |
| 213 | `$7E:0702` bit 3 | Nirlake's letters: Eddy has his |  | Freedom (Modern) - John (855), Freedom (Modern) - John - 1st floor (881), Nirlake- East (943), Nirlake - Ruins (954) and 4 more |
| 214 | `$7E:0702` bit 4 | Nirlake's letters: Bell has his |  | Freedom - Bell (845), Freedom (Modern) - Bell (857), Nirlake- East (943), Nirlake - Ruins (954) and 4 more |
| 215 | `$7E:0702` bit 5 | Nirlake's letters: Pierre has his |  | Loire - 1st Ave. - Pierre (214), Loire - Pierre - Room 1 (245), Nirlake- East (943), Nirlake - Ruins (954) and 4 more |
| 216 | `$7E:0702` bit 6 | Nirlake's letters: The winemaker has one |  | Loire (190), Loire - Winery (191), Loire - 2nd Ave. - Winery (226), Nirlake- East (943) and 5 more |
| 217 | `$7E:0702` bit 7 | Nirlake's letters: The sailor in Litz has one |  | Litz (919), Litz (Modern) (930), Nirlake- East (943), Nirlake - Ruins (954) and 4 more |
| 218 | `$7E:0703` bit 0 | Nirlake's letters: Will has his | Will's house (E of Nirlake) (953) | Will's house (E of Nirlake) (953) |
| 21A | `$7E:0703` bit 2 |  | Nirlake - Burger Guy (947), Nirlake (Modern) (1077) | Nirlake - Burger Guy (947), Nirlake (Modern) (1077) |
| 21B | `$7E:0703` bit 3 |  | Nirlake - Burger Guy (947), Nirlake (Modern) (1077) | Nirlake - Burger Guy (947), Nirlake (Modern) (1077) |
| 21C | `$7E:0703` bit 4 |  | Nirlake - Burger Guy (947), Nirlake (Modern) (1077) | Nirlake - Burger Guy (947), Nirlake (Modern) (1077) |
| 21D | `$7E:0703` bit 5 |  | Nirlake - Burger Guy (947), Nirlake (Modern) (1077) | Nirlake - Burger Guy (947), Nirlake (Modern) (1077) |
| 21E | `$7E:0703` bit 6 |  | Nirlake - Burger Guy (947), Nirlake (Modern) (1077) | Nirlake - Burger Guy (947), Nirlake (Modern) (1077) |
| 220 | `$7E:0704` bit 0 |  |  | Loire - 2nd Ave. - Tourist (237), Loire - Tourist (836), Freedom (Modern) - Tourist (878), Suncoast (?) - Tourist (1008) and 2 more |
| 221 | `$7E:0704` bit 1 |  |  | Loire - 2nd Ave. - Tourist (237), Loire - Tourist (836), Freedom (Modern) - Tourist (878), Suncoast (?) - Tourist (1008) and 2 more |
| 222 | `$7E:0704` bit 2 |  |  | Loire - 2nd Ave. - Tourist (237), Loire - Tourist (836), Freedom (Modern) - Tourist (878), Suncoast (?) - Tourist (1008) and 2 more |
| 223 | `$7E:0704` bit 3 |  |  | Loire - 2nd Ave. - Tourist (237), Loire - Tourist (836), Freedom (Modern) - Tourist (878), Suncoast (?) - Tourist (1008) and 2 more |
| 224 | `$7E:0704` bit 4 |  |  | Loire - 2nd Ave. - Tourist (237), Loire - Tourist (836), Freedom (Modern) - Tourist (878), Suncoast (?) - Tourist (1008) and 2 more |
| 225 | `$7E:0704` bit 5 |  | Safarium (83) | Safarium (83) |
| 226 | `$7E:0704` bit 6 |  | Safarium (83) | Safarium (83) |
| 227 | `$7E:0704` bit 7 |  |  | Loire - 1st Ave. - Pierre (214), Loire - Pierre - Room 1 (245) |
| 228 | `$7E:0705` bit 0 |  | Freedom (Modern) - Bell - 1st floor (883) | Freedom - Bell (845), Freedom (Modern) - Bell (857), Freedom (Modern) - Bell - 1st floor (883) |
| 229 | `$7E:0705` bit 1 |  | Freedom - Bell (845), Freedom (Modern) - Bell (857) | Freedom - Bell (845), Freedom (Modern) - Bell (857), Freedom (Modern) - Bell - Room 1 (858) |
| 22A | `$7E:0705` bit 2 | Freedom: Bell's telephone | Freedom (Modern) - Bell - Room 1 (858) | Freedom - Bell (845), Freedom (Modern) - Bell (857), Freedom (Modern) - Bell - Room 1 (858), Suncoast (Modern) - Hotel - 2nd Floor (1024) |
| 22C | `$7E:0705` bit 4 | Louran: Temjin takes it to his grave | Louran (104) | Louran (104), Louran - Graveyard (425) |
| 22D | `$7E:0705` bit 5 |  | Louran (104) | Louran (104) |
| 22E | `$7E:0705` bit 6 | Louran: Temjin's grave is empty | Louran - Graveyard (425) | Louran - Graveyard (425) |
| 230 | `$7E:0706` bit 0 |  | Suncoast - Square (1016), Suncoast (Modern) - Apartments - 2nd Floor - Room 1 (1029) | Suncoast - Square (1016), Suncoast (Modern) - Apartments - 2nd Floor - Room 1 (1029) |
| 231 | `$7E:0706` bit 1 |  | Liotto - Soccer Fan - Backroom (964) | Liotto (956), Liotto - Soccer Fan (963), Liotto - Soccer Fan - Backroom (964) |
| 232 | `$7E:0706` bit 2 |  |  | Ship (940), Liotto (956), Liotto - Girl with Ape (965) |
| 233 | `$7E:0706` bit 3 |  | Indus River (909) | Indus River (909) |
| 234 | `$7E:0706` bit 4 |  | Tierfelz (84), Suncoast (Modern) - Zoo (1019) | Tierfelz (84), Indus River (909), Suncoast (Modern) - Zoo (1019) |
| 235 | `$7E:0706` bit 5 |  | Sanctuar (78) | Sanctuar (78) |
| 236 | `$7E:0706` bit 6 |  | Freedom (Modern) - Children - Room 1 (860), Freedom (Modern) - Child prison - back room (885) | Freedom (Modern) - Children - Room 1 (860), Freedom (Modern) - Child prison - back room (885) |
| 237 | `$7E:0706` bit 7 |  | Nomadic people (136) | Nomadic people (136), Nomadic people - Tent (137) |
| 238 | `$7E:0707` bit 0 |  |  | Suncoast (Modern) - Hotel - 2nd Floor - Room 1 (1028) |
| 239 | `$7E:0707` bit 1 |  | Litz (918), Litz (Modern) (932) | Litz (918), Litz (Modern) (932) |
| 23A | `$7E:0707` bit 2 |  | Freedom - Bell (845), Freedom (Modern) - Bell (857) | Freedom - Bell (845), Freedom (Modern) - Bell (857) |
| 23B | `$7E:0707` bit 3 |  | Loire - Luciens Hotel (195) | Loire - Luciens Hotel (195) |
| 23C | `$7E:0707` bit 4 |  |  | Loire - Luciens Hotel (195) |
| 23D | `$7E:0707` bit 5 |  | Lhasa (126) | Lhasa (122) |
| 23E | `$7E:0707` bit 6 |  | Lhasa (122) | Lhasa (122) |
| 23F | `$7E:0707` bit 7 |  | Lhasa (122) | Lhasa (122) |
| 240 | `$7E:0708` bit 0 |  | Chest - Weapons (66) | Chest - Weapons (66) |
| 241 | `$7E:0708` bit 1 |  | Chest - Weapons (66) | Chest - Weapons (66) |
| 242 | `$7E:0708` bit 2 |  | Chest - Weapons (66) | Chest - Weapons (66) |
| 243 | `$7E:0708` bit 3 |  | Chest - Main (Explain Event) (65), Chest - Weapons (66), Chest - Armor (67), Chest - Items (68) | Chest - Main (Explain Event) (65), Chest - Weapons (66), Chest - Armor (67), Chest - Items (68) |
| 244 | `$7E:0708` bit 4 |  | Chest - Main (Explain Event) (65), Chest - Weapons (66), Chest - Armor (67), Chest - Items (68) | Crysta - Elder's - Cellar - Sealed Chest Room (33), Chest - Main (Explain Event) (65), Chest - Weapons (66), Chest - Armor (67) and 1 more |
| 245 | `$7E:0708` bit 5 |  | Safarium (77) | Safarium (77) |
| 246 | `$7E:0708` bit 6 |  | Lhasa (132) | Lhasa (132) |
| 247 | `$7E:0708` bit 7 | Crysta: Farewell to Elle |  | Portal - Underworld (295) |
| 248 | `$7E:0709` bit 0 |  | Tierfelz cave (87) | Tierfelz cave (87) |
| 249 | `$7E:0709` bit 1 |  | Loire Castle - Eating challenge (189), Freedom - Hotel (848), Freedom (Modern) - Hotel (865), Freedom (Modern) - House (886) | Loire Castle - Eating challenge (189), Freedom - Hotel (848), Freedom (Modern) - Hotel (865), Freedom (Modern) - House (886) |
| 24A | `$7E:0709` bit 2 |  | Maze game (73) | Maze game (73) |
| 24B | `$7E:0709` bit 3 |  | Liotto (956) | Liotto (956) |
| 24C | `$7E:0709` bit 4 |  | Neotokio - Noodles (993) | Neotokio - Noodles (993) |
| 24D | `$7E:0709` bit 5 |  | Loire - 1st Ave. - Lucien - Room 1 (218), Loire (248), Freedom - Hotel (848), Freedom (Modern) - Hotel (865) and 9 more | Loire - 1st Ave. - Lucien - Room 1 (218), Loire - 1st Ave. - Lucien - Room 1 - Room 2 (220), Loire (248), Loire - 1st Floor - Room 1 (800) and 20 more |
| 24E | `$7E:0709` bit 6 |  | Freedom - Hotel (848), Freedom (Modern) - Hotel (865), Freedom (Modern) - House (886) | Freedom - Hotel (848), Freedom (Modern) - Hotel (865), Freedom (Modern) - House (886) |
| 24F | `$7E:0709` bit 7 |  | Freedom (843), Freedom (Modern) (854), Freedom (Modern 2) (879) | Freedom (843), Freedom (Modern) (854), Freedom (Modern 2) (879) |
| 250 | `$7E:070A` bit 0 | Loire: Tourist office | Loire - 2nd Ave. - Tourist (237), Loire - Tourist (836), Freedom (Modern) - Tourist (878), Suncoast (?) - Tourist (1008) and 2 more | Loire - 2nd Ave. - Tourist (237), Loire - Tourist (836), Freedom (Modern) - Tourist (878), Suncoast - Cows (1005) and 4 more |
| 251 | `$7E:070A` bit 1 |  | Loire - 2nd Ave. - Tourist (237), Loire - Tourist (836), Freedom (Modern) - Tourist (878), Suncoast (?) - Tourist (1008) and 2 more | Loire - 2nd Ave. - Tourist (237), Loire - Tourist (836), Freedom (Modern) - Tourist (878), Suncoast - Cows (1005) and 4 more |
| 252 | `$7E:070A` bit 2 |  | Loire - 2nd Ave. - Tourist (237), Loire - Tourist (836), Freedom (Modern) - Tourist (878), Suncoast (?) - Tourist (1008) and 2 more | Loire - 2nd Ave. - Tourist (237), Loire - Tourist (836), Freedom (Modern) - Tourist (878), Suncoast - Cows (1005) and 4 more |
| 257 | `$7E:070A` bit 7 |  | Lhasa (126) | Lhasa (126) |
| 258 | `$7E:070B` bit 0 | Freedom: King of Birds bought at the black market | Freedom (Modern) - Blk Mkt (875), Freedom (Modern) - Black Market (898) | Safarium (77), Freedom (Modern) - Blk Mkt (875), Freedom (Modern) - Black Market (898) |
| 259 | `$7E:070B` bit 1 |  | Loire - Winery (191), Loire - 2nd Ave. - Winery (226) | Loire (190), Loire - Winery (191), Loire - 2nd Ave. - Winery (226) |
| 25A | `$7E:070B` bit 2 |  | Loire Castle - Room 1 - Room 2 - Room 1 (Kitchen) (164) | Loire Castle - Room 1 - Room 2 - Room 1 (Kitchen) (164) |
| 25B | `$7E:070B` bit 3 | Loire: Voice through the portal | Ark's trip through the portal (148) | Ark's trip through the portal (148) |
| 25C | `$7E:070B` bit 4 |  |  | Loire (190), Loire - Winery (191), Loire - Tailor (193), Loire - Tailor back room (194) and 13 more |
| 25D | `$7E:070B` bit 5 |  | Ship (940) | Litz - Ship (1052) |
| 25E | `$7E:070B` bit 6 | Freedom: A gift of the mermaids was given | Mermaid Tower - entrance (541) | Mermaid Tower - entrance (541) |
| 25F | `$7E:070B` bit 7 |  |  | Ark's trip through the portal (148) |
| 260 | `$7E:070C` bit 0 |  | Freedom (843), Freedom (Modern) (854), Freedom (Modern 2) (879) | Freedom (843), Freedom (Modern) (854), Freedom (Modern 2) (879) |
| 261 | `$7E:070C` bit 1 |  | Freedom (843), Freedom (Modern) (854), Freedom (Modern 2) (879) | Freedom (843), Freedom (Modern) (854), Freedom (Modern 2) (879) |
| 262 | `$7E:070C` bit 2 |  | Freedom (843), Freedom (Modern) (854), Freedom (Modern 2) (879) | Freedom (843), Freedom (Modern) (854), Freedom (Modern 2) (879) |
| 263 | `$7E:070C` bit 3 |  | Quintet - General (810) | Quintet - Dev. Dept (808) |
| 264 | `$7E:070C` bit 4 | Sylvain Castle: Scene with the oil can seen |  | Sylvain Castle (489) |
| 265 | `$7E:070C` bit 5 |  | Resort Island (700) | Resort Island (700) |
| 266 | `$7E:070C` bit 6 |  |  | Sylvain Castle - outside the Royalty Room (471) |
| 280 | `$7E:0710` bit 0 |  | Tower 1 - 1st Floor (257) | Tower 1 - 1st Floor (257) |
| 281 | `$7E:0710` bit 1 |  | Tower 1 - 1st Floor (257) |  |
| 282 | `$7E:0710` bit 2 |  | Tower 1 - 2nd Floor (258) |  |
| 283 | `$7E:0710` bit 3 |  | Tower 1 - 2nd Floor (258) |  |
| 284 | `$7E:0710` bit 4 |  | Tower 3 - 3rd Floor (273) | Tower 2 - 1F (264) |
| 285 | `$7E:0710` bit 5 |  |  | Tower 2 - 1F (264) |
| 286 | `$7E:0710` bit 6 |  | Tower 2 - 2F (265) | Tower 2 - 2F (265) |
| 287 | `$7E:0710` bit 7 |  | Tower 2 - 2F (265) | Tower 2 - 2F (265) |
| 288 | `$7E:0711` bit 0 |  | Tower 2 - 3rd Floor (266) | Tower 2 - 3rd Floor (266) |
| 289 | `$7E:0711` bit 1 |  | Tower 2 - 3rd Floor (266) | Tower 2 - 3rd Floor (266) |
| 28A | `$7E:0711` bit 2 |  | Tower 2 - 3rd Floor (266) | Tower 2 - 3rd Floor (266) |
| 28B | `$7E:0711` bit 3 |  | Tower 2 - 3rd Floor (266) | Tower 2 - 3rd Floor (266) |
| 28C | `$7E:0711` bit 4 |  | Tower 2 - 2F (265) | Tower 2 - 2F (265) |
| 28D | `$7E:0711` bit 5 |  | Tower 2 - 2F (265) |  |
| 28E | `$7E:0711` bit 6 |  | Tower 2 - 3rd Floor (266) | Tower 2 - 3rd Floor (266) |
| 28F | `$7E:0711` bit 7 |  | Tower 2 - 3rd Floor (266) |  |
| 290 | `$7E:0712` bit 0 |  | Tower 2 - 4th Floor (267) | Tower 2 - 4th Floor (267) |
| 291 | `$7E:0712` bit 1 |  | Tower 2 - 4th Floor (267) |  |
| 292 | `$7E:0712` bit 2 | Crysta: Blue door broken |  | Crysta - Elder's - Group of guys (12), Crysta - Elder's - Cellar (14), Crysta - Elder's - Cellar - -1st Floor (32) |
| 293 | `$7E:0712` bit 3 |  | Nature restored (71), Lumina (72), map 1113 (1113) | Guiana (520) |
| 296 | `$7E:0712` bit 6 | Crysta: Elder sent Ark out of the village | Crysta - Elder's house (11), Crysta - Elder's - Entrance (13) | Crysta (10), Crysta - Elder's house (11) |
| 297 | `$7E:0712` bit 7 | Eklemata: Avalanche came down | Eklemata (391) |  |
| 298 | `$7E:0713` bit 0 |  | Sylvain Castle (475) | Sylvain Castle - Courtyard (470), Sylvain Castle (472), Sylvain Castle - chandelier room (482), Sylvain Castle - Throne room (485) and 1 more |
| 299 | `$7E:0713` bit 1 | Norfest: Remark about somebody behind Ark seen | Norfest - east side path (410) | Norfest - east side path (410), Norfest - Entrance (418) |
| 29A | `$7E:0713` bit 2 |  | Ra Tree (311) | Ra Tree (311) |
| 29C | `$7E:0713` bit 4 | Eklemata: Cave below the avalanche is open |  | Eklemata (391) |
| 29D | `$7E:0713` bit 5 |  | Sylvain Castle - Entrance (469) |  |
| 29E | `$7E:0713` bit 6 |  | Astarica - backroom (635) | Astarica - backroom (635) |
| 29F | `$7E:0713` bit 7 |  |  | Dragoon Castle (1071) |
| 2A0 | `$7E:0714` bit 0 |  | Dragoon Castle (1075) | Dragoon Castle (1075) |
| 2A1 | `$7E:0714` bit 1 |  |  | Dragoon Castle (1062) |
| 2A3 | `$7E:0714` bit 3 |  | Dragoon Castle (1062) |  |
| 2A4 | `$7E:0714` bit 4 |  | Dragoon Castle - -2nd Floor (1061) |  |
| 2A5 | `$7E:0714` bit 5 | Freedom: Ladies have the Fancy Clothes | Freedom - Three Girls (853), Freedom (Modern) - Three Girls (863), Freedom (Modern) - 3 girls' (906) | Loire (190), Loire - Tailor (193), Loire - 1st Ave. (211), Loire - 2nd Ave. - Tailor (228) and 5 more |
| 2A6 | `$7E:0714` bit 6 | Labtower: Shutter opened by Fyda's lever |  | Labtower (607) |
| 2A7 | `$7E:0714` bit 7 | Labtower: Shutter opened by the cannon |  | Labtower (618) |
| 2A8 | `$7E:0715` bit 0 | Airship: Ark is aboard | Labtower (623) | Labtower (621) |
| 2A9 | `$7E:0715` bit 1 |  | Loire - Magazine (841) | Loire - Rocco Apartments - Room 1 (Home) (831), Loire - Magazine (841) |
| 2AB | `$7E:0715` bit 3 |  |  | Loire - Rocco Apartments - Room 1 (Home) (831) |
| 2AD | `$7E:0715` bit 5 |  |  | Dragoon Castle (1067) |
| 2AE | `$7E:0715` bit 6 |  |  | Dragoon Castle (1067) |
| 2AF | `$7E:0715` bit 7 |  |  | Portal - Underworld (295), Portal - Overworld (296), Airsrock (521) |
| 2B0 | `$7E:0716` bit 0 |  |  | Neotokio (984) |
| 2B1 | `$7E:0716` bit 1 | Bridge: Bridge stands |  | Colorado (No bridge) (120) |
| 2B2 | `$7E:0716` bit 2 |  | Loire - 1st Ave. - Pierre (214), Loire - Pierre - Room 1 (245) |  |
| 2B6 | `$7E:0716` bit 6 |  | Loire - 1st Ave. - Pierre (214), Loire - Pierre - Room 1 (245) |  |
| 2B7 | `$7E:0716` bit 7 |  | Loire - 1st Ave. - Pierre (214), Loire - Pierre - Room 1 (245) |  |
| 2B8 | `$7E:0717` bit 0 |  | Loire - 1st Ave. - Pierre (214), Loire - Pierre - Room 1 (245) |  |
| 2B9 | `$7E:0717` bit 1 |  | Loire - 1st Ave. - Pierre (214), Loire - Pierre - Room 1 (245) |  |
| 2BA | `$7E:0717` bit 2 |  | Loire - 1st Ave. - Pierre (214), Loire - Pierre - Room 1 (245) |  |
| 2BB | `$7E:0717` bit 3 | Loire: Largest Loire: a door instead of a table | Freedom - Three Girls (853), Freedom (Modern) - Three Girls (863), Freedom (Modern) - 3 girls' (906) |  |
| 2BC | `$7E:0717` bit 4 |  | Zue - river area (359) | Zue - river area (359) |
| 2BD | `$7E:0717` bit 5 |  |  | Chicken - House (119) |
| 2BE | `$7E:0717` bit 6 |  | Tierfelz (84), Tierfelz cave (85), Suncoast (Modern) - Zoo (1019) | Tierfelz (84), Suncoast (Modern) - Zoo (1019) |
| 2C5 | `$7E:0718` bit 5 |  | Great Lakes Cavern (587) |  |
| 2C6 | `$7E:0718` bit 6 |  | Mermaid Tower - 4th sub floor - Boss (Big Fish) (544) |  |
| 2C7 | `$7E:0718` bit 7 |  | Sylvain Castle (495) | Sylvain Castle (495) |
| 2C8 | `$7E:0719` bit 0 |  | Astarica - Altar (637) |  |
| 2C9 | `$7E:0719` bit 1 |  | Loire - Magazine (841) | Loire - Magazine (841) |

## Ours (3D0-3FF)

Set by the randomizer. 3E8 to 3FB: gifts 1 to 20 were received.

| Flag | Address | Name | Set | Asked |
|---|---|---|---|---|
| 3D1 | `$7E:073A` bit 1 | Randomizer: Plants: item given |  |  |
| 3D2 | `$7E:073A` bit 2 | Randomizer: Birds: item given |  |  |
| 3D3 | `$7E:073A` bit 3 | Randomizer: Wind: item given |  |  |
| 3D4 | `$7E:073A` bit 4 | Randomizer: Animals: item given |  |  |
| 3D5 | `$7E:073A` bit 5 | Randomizer: Humans: item given |  |  |
| 3D6 | `$7E:073A` bit 6 | Randomizer: Wind raised in the wind room |  |  |
| 3D7 | `$7E:073A` bit 7 | Randomizer: Gull still offers the flight to Windvale |  |  |
| 3D8 | `$7E:073B` bit 0 | Randomizer: Overworld leads to Lumina, map 72 |  |  |
| 3D9 | `$7E:073B` bit 1 | Randomizer: Overworld leads to Lumina, map 71 |  |  |
| 3DA | `$7E:073B` bit 2 | Randomizer: Never set (do not change) |  |  |
| 3DB | `$7E:073B` bit 3 | Randomizer: Spring in the Ra Tree gave its item |  |  |
| 3DC | `$7E:073B` bit 4 | Randomizer: Periton's nest in Grecliff gave its item |  |  |
| 3DD | `$7E:073B` bit 5 | Randomizer: Snowgrass in Eklemata gave its item |  |  |
| 3DE | `$7E:073B` bit 6 | Randomizer: Always set (do not change) |  |  |
| 3DF | `$7E:073B` bit 7 | Randomizer: Overworld leads to Louran by night |  |  |
| 3E0 | `$7E:073C` bit 0 | Randomizer: Overworld leads to the eating contest |  |  |
| 3E1 | `$7E:073C` bit 1 | Randomizer: Ark was in Storkolm |  |  |
| 3E2 | `$7E:073C` bit 2 | Randomizer: Nana in the Mermaid Tower gave her item |  |  |
| 3E3 | `$7E:073C` bit 3 | Randomizer: Enough Starstones |  |  |
| 3E4 | `$7E:073C` bit 4 | Randomizer: Last switch in the Labtower is locked |  |  |
| 3E5 | `$7E:073C` bit 5 | Randomizer: Goblet in Astarica gave its item |  |  |
| 3E6 | `$7E:073C` bit 6 | Randomizer: Seven Time Bombs are in the pack |  |  |
| 3E7 | `$7E:073C` bit 7 | Randomizer: Columbus gave his item |  |  |
| 3FC | `$7E:073F` bit 4 | Randomizer: Gulls fly without a talk |  |  |
| 3FD | `$7E:073F` bit 5 | Randomizer: All nine logs are in the pack |  |  |

## Overworld (400-4FF)

What the overworld looks like, and where its entrances lead.

| Flag | Address | Name | Set | Asked |
|---|---|---|---|---|
| 402 | `$7E:0740` bit 2 |  | Crysta - Elder's house (11) |  |
| 404 | `$7E:0740` bit 4 | Overworld: The grown Freedom |  | Safarium (77) |
| 405 | `$7E:0740` bit 5 | Overworld: The largest Freedom |  |  |
| 407 | `$7E:0740` bit 7 |  |  | Rich's - House (1099), Rich's - House - Room 1 (1100), Rich's - House - 2nd Floor (1101) |
| 408 | `$7E:0741` bit 0 |  |  | Quatros - Tent (142) |
| 409 | `$7E:0741` bit 1 | Overworld: Airfields are open | Will's house (E of Nirlake) (953) |  |
| 40A | `$7E:0741` bit 2 | Overworld: Labtower is there | Norfest (400), Norfest - early forest (404), Sylvain Castle - Courtyard (470), Sylvain Castle - outside the Royalty Room (471) and 10 more |  |
| 40B | `$7E:0741` bit 3 |  | Colorado (No bridge) (120) | Colorado (No bridge) (120) |
| 40C | `$7E:0741` bit 4 |  | Colorado (No bridge) (120) |  |
| 40D | `$7E:0741` bit 5 | Overworld: Polynesia is there | Resurrection Secret 1 (298), Resurrection Secret 2 (299) |  |
| 40E | `$7E:0741` bit 6 | Overworld: Mu is there | Resurrection Secret 1 (298), Resurrection Secret 2 (299) |  |
| 40F | `$7E:0741` bit 7 | Overworld: Airfield of Suncoast |  | Suncoast - Square (1016), Suncoast (Modern) - Apartments - 2nd Floor - Room 1 (1029) |
| 415 | `$7E:0742` bit 5 | Overworld: The grown Litz |  |  |
| 416 | `$7E:0742` bit 6 | Overworld: The grown Suncoast |  | Safarium (83), Tierfelz (84), Suncoast - Cows (1005), Suncoast - House (Beef guy) (1014) and 1 more |

## Chests (500-5FF)

500 + the number of the chest: it was opened. The save editor lists them by map, `tools/re/chests.py` has them all. Here only what scripts ask for, and ours.

| Flag | Address | Name | Set | Asked |
|---|---|---|---|---|
| 512 | `$7E:0762` bit 2 |  | ; cleared: Loire Castle - Storage (174), Litz - Ship - Storage (1053) | Loire Castle - Storage (174), Litz - Ship - Storage (1053) |
| 589 | `$7E:0771` bit 1 |  |  | Crysta - Weaver's - Elle (20) |
| 5F7 | `$7E:077E` bit 7 | Randomizer: Items of the start were given |  |  |
| 5F8 | `$7E:077F` bit 0 | Randomizer: Sealed chest room: left chest opened |  |  |
| 5F9 | `$7E:077F` bit 1 | Randomizer: Sealed chest room: right chest opened |  |  |

## Shops, and ours (600-7FF)

600 + n: ware n of the seed was sold. 740 + n: shop n was opened. 7A0 on: given by the save editor. 7C0 + n: event n was paid. 7D0 on: gifts from the 21st on. 7F0 on: kept when the pack was full. 707 to 713 are not wares but the game's; wares 107 to 113 have 72C to 738 instead.

| Flag | Address | Name | Set | Asked |
|---|---|---|---|---|
| 707 | `$7E:07A0` bit 7 | Zue: Soul 1 of 4 for altar 1 is free | Zue (353) | Zue (353), Zue - Altar 1 (364) |
| 708 | `$7E:07A1` bit 0 | Zue: Soul 2 of 4 for altar 1 is free | Zue - south of the 1st Rainfall Altar (354) | Zue - south of the 1st Rainfall Altar (354), Zue - Altar 1 (364) |
| 709 | `$7E:07A1` bit 1 | Zue: Soul 3 of 4 for altar 1 is free | Zue (355) | Zue (355), Zue - Altar 1 (364) |
| 70A | `$7E:07A1` bit 2 | Zue: Soul 4 of 4 for altar 1 is free | Zue - behind the crawlway (356) | Zue - behind the crawlway (356), Zue - Altar 1 (364) |
| 70B | `$7E:07A1` bit 3 | Zue: Soul 1 of 4 for altar 2 is free | Zue (357) | Zue (357), Zue - Altar 2 (365) |
| 70C | `$7E:07A1` bit 4 | Zue: Soul 2 of 4 for altar 2 is free | Zue - north exit (358) | Zue - north exit (358), Zue - Altar 2 (365) |
| 70D | `$7E:07A1` bit 5 | Zue: Soul 3 of 4 for altar 2 is free | Zue - river area (359) | Zue - river area (359), Zue - Altar 2 (365) |
| 70E | `$7E:07A1` bit 6 | Zue: Soul 4 of 4 for altar 2 is free | Zue - river area (359) | Zue - river area (359), Zue - Altar 2 (365) |
| 70F | `$7E:07A1` bit 7 | Zue: Soul 1 of 4 for altar 3 is free | Zue (360) | Zue (360), Zue - Altar 3 (366) |
| 710 | `$7E:07A2` bit 0 | Zue: Soul 2 of 4 for altar 3 is free | Zue (360) | Zue (360), Zue - Altar 3 (366) |
| 711 | `$7E:07A2` bit 1 | Zue: Soul 3 of 4 for altar 3 is free | Zue (362) | Zue (362), Zue - Altar 3 (366) |
| 712 | `$7E:07A2` bit 2 | Zue: Soul 4 of 4 for altar 3 is free | Zue (363) | Zue (363), Zue - Altar 3 (366) |
| 713 | `$7E:07A2` bit 3 | Ra Tree: Way to Lily is open | Ra Tree (309) | Ra Tree (309) |
| 739 | `$7E:07A7` bit 1 | Randomizer: Wares 107-113 have flags of their own |  |  |
| 7C9 | `$7E:07B9` bit 1 | Randomizer: Nirlake's nine letters are in the pack |  |  |
| 7CA | `$7E:07B9` bit 2 | Randomizer: Mu's cave gave its item |  |  |
| 7CB | `$7E:07B9` bit 3 | Randomizer: Polynesia's temple gave its item |  |  |
| 7CC | `$7E:07B9` bit 4 | Randomizer: Mu's cave: asked for its item |  |  |
| 7CD | `$7E:07B9` bit 5 | Randomizer: Polynesia's temple: asked for its item |  |  |

## Crystals (900-9FF)

900 + the number of the crystal: it was taken.

| Flag | Address | Name | Set | Asked |
|---|---|---|---|---|
| 950 | `$7E:07EA` bit 0 |  |  | Yunkou - Apartment - Family (978) |
| 954 | `$7E:07EA` bit 4 |  |  | Freedom - Bell (845), Freedom (Modern) - Bell (857) |
| 956 | `$7E:07EA` bit 6 |  |  | Suncoast - Square (1016), Suncoast (Modern) - Apartments - 2nd Floor - Room 1 (1029) |
| 95B | `$7E:07EB` bit 3 |  |  | Neotokio - Noodles (993) |
| 95C | `$7E:07EB` bit 4 |  |  | Liotto (956) |
| 95D | `$7E:07EB` bit 5 |  |  | Tierfelz cave (87) |
| 95E | `$7E:07EB` bit 6 |  |  | Loire Castle - Eating challenge (189) |
| 95F | `$7E:07EB` bit 7 |  |  | Maze game (73) |
