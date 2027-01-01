/* Names of the places, see terra_places.h. */

#include "terra_places.h"
#include "terra_file.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static TerraPlaceName s_place[] = {
    {'c', 0x1, "Crysta", "Elder's house, upper chest"},
    {'c', 0x2, "Crysta", "Elder's house, lower chest"},
    {'c', 0xF8, "Crysta", "Basement, left chest"},
    {'c', 0xF9, "Crysta", "Basement, right chest"},
    {'g', 0xC8C9C8, "Crysta", "Elle's gift"},
    {'s', 0x1, "Crysta", "Shop, ware 1"},
    {'s', 0x2, "Crysta", "Shop, ware 2"},
    {'s', 0x3, "Crysta", "Shop, ware 3"},
    {'s', 0x4, "Crysta", "Shop, ware 4"},
    {'s', 0x5, "Crysta", "Shop, ware 5"},
    {'s', 0x6, "Crysta", "Shop, once Elle has the Crystal Thread, ware 1"},
    {'s', 0x7, "Crysta", "Shop, once Elle has the Crystal Thread, ware 2"},
    {'s', 0x8, "Crysta", "Shop, once Elle has the Crystal Thread, ware 3"},
    {'s', 0x9, "Crysta", "Shop, once Elle has the Crystal Thread, ware 4"},
    {'s', 0xA, "Crysta", "Shop, once Elle has the Crystal Thread, ware 5"},
    {'s', 0x95, "Crysta", "Magic shop, ware 1"},
    {'s', 0x96, "Crysta", "Magic shop, ware 2"},
    {'r', 0x1, "Tower 1", "2nd floor, item"},
    {'r', 0x2, "Tower 1", "3rd floor, item"},
    {'c', 0x80, "Tower 1", "3rd floor, chest"},
    {'r', 0x3, "Tower 1", "4th floor, item"},
    {'t', 0x1, "Tower 1", "Tower completion"},
    {'c', 0x81, "Tower 2", "1st floor, chest"},
    {'r', 0x4, "Tower 2", "1st floor, item"},
    {'c', 0x82, "Tower 2", "2nd floor, chest"},
    {'r', 0x5, "Tower 2", "2nd floor, item"},
    {'r', 0x6, "Tower 2", "4th floor, item"},
    {'t', 0x2, "Tower 2", "Tower completion"},
    {'c', 0x83, "Tower 3", "1st floor, chest"},
    {'r', 0x7, "Tower 3", "4th floor, item"},
    {'c', 0x84, "Tower 3", "Sleepless Seal's chest"},
    {'r', 0x8, "Tower 3", "Basement, item"},
    {'t', 0x3, "Tower 3", "Tower completion"},
    {'c', 0x86, "Tower 4", "Above the pit, chest"},
    {'r', 0x9, "Tower 4", "Above the pit, item"},
    {'c', 0x87, "Tower 4", "2nd floor, left chest"},
    {'c', 0x88, "Tower 4", "2nd floor, right chest"},
    {'r', 0xA, "Tower 4", "2nd floor, item"},
    {'c', 0x89, "Tower 4", "3rd floor, the Crystal Thread's chest"},
    {'r', 0xB, "Tower 4", "3rd floor, item"},
    {'t', 0x4, "Tower 4", "Tower completion"},
    {'t', 0x5, "Tower 5", "Tower completion"},
    {'c', 0xB2, "Ra Tree", "Entrance, Right Husk"},
    {'c', 0xEC, "Ra Tree", "Entrance, Far Left Husk"},
    {'c', 0xED, "Ra Tree", "Entrance, Middle Husk"},
    {'c', 0xA4, "Ra Tree", "Red Garden, Right Husk"},
    {'c', 0xAC, "Ra Tree", "Red Garden, Left Husk"},
    {'c', 0x8A, "Ra Tree", "Pre-Boss Hall, Platform Upper Husk"},
    {'c', 0x9A, "Ra Tree", "Pre-Boss Hall, Platform Lower Husk"},
    {'c', 0xD6, "Ra Tree", "Pre-Boss Hall, Bottom Husk"},
    {'c', 0x9B, "Ra Tree", "Pre-Boss Hall, Bottom right Husk"},
    {'c', 0x9C, "Ra Tree", "Pre-Boss Hall, Husk before Boss"},
    {'c', 0x8B, "Ra Tree", "Three Husk Room, Bottom Husk"},
    {'c', 0xD3, "Ra Tree", "Three Husk Room, Right Husk"},
    {'c', 0xD4, "Ra Tree", "Three Husk Room, Left Husk"},
    {'r', 0xD, "Ra Tree", "Flower room, item in the water"},
    {'c', 0x8C, "Ra Tree", "Flower room, chest"},
    {'c', 0x8D, "Ra Tree", "Spring Flower Waterfall, Husk"},
    {'r', 0xE, "Ra Tree", "Spring Flower Waterfall, Item"},
    {'g', 0xD7C2DD, "Ra Tree", "Spring Flower"},
    {'e', 0x1, "Ra Tree", "Parasite (boss)"},
    {'g', 0xD68324, "Ra Tree", "Spirit of the Ra Tree, after the boss"},
    {'c', 0x13, "Ra Tree", "Grown Lumina with animals, chest"},
    {'s', 0xB, "Ra Tree", "Lumina, shop, ware 1"},
    {'s', 0xC, "Ra Tree", "Lumina, shop, ware 2"},
    {'s', 0xD, "Ra Tree", "Lumina, shop, ware 3"},
    {'s', 0xE, "Ra Tree", "Grown Lumina, shop, ware 1"},
    {'s', 0xF, "Ra Tree", "Grown Lumina, shop, ware 2"},
    {'s', 0x10, "Ra Tree", "Grown Lumina, shop, ware 3"},
    {'s', 0x11, "Ra Tree", "Grown Lumina, shop, ware 4"},
    {'s', 0x12, "Ra Tree", "Grown Lumina, shop, ware 5"},
    {'s', 0x13, "Ra Tree", "Grown Lumina, shop, ware 6"},
    {'g', 0xD0A844, "Grecliff", "Periton's nest"},
    {'c', 0xA1, "Grecliff", "After the 1st shaft, chest"},
    {'r', 0xF, "Grecliff", "After the 1st shaft, item"},
    {'c', 0x9D, "Grecliff", "First Room, Top chest"},
    {'c', 0x8E, "Grecliff", "Golem rocks, the RocSpear's chest"},
    {'c', 0xA0, "Grecliff", "Upper cliffs, chest"},
    {'r', 0x10, "Grecliff", "Upper cliffs, item"},
    {'r', 0x11, "Grecliff", "Cliff after the cave, item"},
    {'c', 0xA2, "Grecliff", "Cliff after the cave, chest"},
    {'r', 0x12, "Grecliff", "Far cliffs, item"},
    {'c', 0xA3, "Grecliff", "Far cliffs, chest"},
    {'c', 0x9E, "Grecliff", "After the 2nd shaft, chest"},
    {'r', 0x13, "Grecliff", "Cave, item"},
    {'e', 0x2, "Grecliff", "Dark Twins (boss)"},
    {'e', 0x3, "Sanctuar", "Windvale, wind room"},
    {'g', 0xD894A3, "Sanctuar", "King of Birds, after the wind is back"},
    {'r', 0x63, "Sanctuar", "King of Birds Nest, item"},
    {'s', 0x18, "Sanctuar", "Shop, ware 1"},
    {'s', 0x19, "Sanctuar", "Shop, ware 2"},
    {'s', 0x1A, "Sanctuar", "Shop, ware 3"},
    {'s', 0x14, "Sanctuar", "Shop with the birds, ware 1"},
    {'s', 0x15, "Sanctuar", "Shop with the birds, ware 2"},
    {'s', 0x16, "Sanctuar", "Shop with the birds, ware 3"},
    {'s', 0x17, "Sanctuar", "Shop with the birds, ware 4"},
    {'s', 0x99, "Sanctuar", "Magic shop, ware 1"},
    {'s', 0x9A, "Sanctuar", "Magic shop, ware 2"},
    {'s', 0x9B, "Sanctuar", "Magic shop, ware 3"},
    {'c', 0xD8, "Zue", "First room, left chest"},
    {'c', 0xD9, "Zue", "First room, right chest"},
    {'c', 0xDA, "Zue", "Behind the crawlway, left chest"},
    {'c', 0xFA, "Zue", "Behind the crawlway, right chest"},
    {'c', 0x9F, "Zue", "Entrance, chest across the water"},
    {'c', 0xD7, "Zue", "South of the 1st altar, chest"},
    {'c', 0xA5, "Zue", "North exit, chest"},
    {'r', 0x14, "Zue", "North exit, item"},
    {'c', 0xA6, "Zue", "River, left of two chests"},
    {'c', 0xA7, "Zue", "River, right of two chests"},
    {'c', 0xA8, "Zue", "River, chest in the west"},
    {'r', 0x16, "Zue", "River, item in the west"},
    {'r', 0x15, "Zue", "River, item in the southeast"},
    {'e', 0x4, "Zue", "Stormkeeper (boss)"},
    {'r', 0x5D, "Safarium", "Tierfelz cave, prize"},
    {'s', 0x1B, "Safarium", "Shop, ware 1"},
    {'s', 0x1C, "Safarium", "Shop, ware 2"},
    {'s', 0x1D, "Safarium", "Shop, ware 3"},
    {'s', 0x1E, "Safarium", "Shop, ware 4"},
    {'s', 0x9C, "Safarium", "Magic shop, ware 1"},
    {'s', 0x9D, "Safarium", "Magic shop, ware 2"},
    {'s', 0x9E, "Safarium", "Magic shop, ware 3"},
    {'s', 0x9F, "Safarium", "Magic shop, ware 4"},
    {'s', 0xA0, "Safarium", "Magic shop, ware 5"},
    {'r', 0x17, "Eklemata", "First valley, item"},
    {'g', 0xD0DFC1, "Eklemata", "Snowgrass"},
    {'c', 0xAE, "Eklemata", "Ice cave, chest"},
    {'c', 0xB0, "Eklemata", "Ice cave, chest behind the vine"},
    {'r', 0x18, "Eklemata", "Avalanche slope, item"},
    {'c', 0xA9, "Eklemata", "Avalanche slope, chest"},
    {'c', 0xAA, "Eklemata", "Post avalanche - chest in alcove"},
    {'r', 0x1A, "Eklemata", "Small cave, item"},
    {'r', 0x19, "Eklemata", "Upper valley, item"},
    {'c', 0xAB, "Eklemata", "Cave after the avalanche, left chest"},
    {'c', 0xAD, "Eklemata", "Cave after the avalanche, right chest"},
    {'e', 0x5, "Eklemata", "Dark Morph (boss)"},
    {'g', 0xC9EDFD, "Greenland", "Penginea, penguin"},
    {'r', 0x48, "Greenland", "Penginea, igloo, item"},
    {'c', 0xEE, "Greenland", "Cave in the west, chest"},
    {'g', 0xC98429, "Lhasa", "Kumari"},
    {'s', 0x30, "Lhasa", "Shop, ware 1"},
    {'s', 0x31, "Lhasa", "Shop, ware 2"},
    {'s', 0x32, "Lhasa", "Shop, ware 3"},
    {'s', 0x33, "Lhasa", "Shop, ware 4"},
    {'s', 0x1F, "Indus River", "Shop, ware 1"},
    {'s', 0x20, "Indus River", "Shop, ware 2"},
    {'s', 0x21, "Indus River", "Shop, ware 3"},
    {'s', 0x22, "Indus River", "Shop, ware 4"},
    {'s', 0x23, "Indus River", "Shop, ware 5"},
    {'s', 0xA1, "Indus River", "Magic shop, ware 1"},
    {'s', 0xA2, "Indus River", "Magic shop, ware 2"},
    {'s', 0xA3, "Indus River", "Magic shop, ware 3"},
    {'s', 0xA4, "Indus River", "Magic shop, ware 4"},
    {'s', 0x29, "Caravan", "Shop at the top, ware 1"},
    {'s', 0x2A, "Caravan", "Shop at the top, ware 2"},
    {'s', 0x2B, "Caravan", "Shop at the top, ware 3"},
    {'s', 0x2C, "Caravan", "Shop in the middle, ware 1"},
    {'s', 0x2D, "Caravan", "Shop in the middle, ware 2"},
    {'s', 0x2E, "Caravan", "Shop in the middle, ware 3"},
    {'s', 0x2F, "Caravan", "Shop in the middle, ware 4"},
    {'r', 0x49, "Louran", "By day, item"},
    {'c', 0x90, "Louran", "Inn, chest"},
    {'r', 0x20, "Louran", "Square, item"},
    {'c', 0xBB, "Louran", "Square, box puzzle, upper chest"},
    {'c', 0xBC, "Louran", "Square, box puzzle, lower chest"},
    {'c', 0x91, "Louran", "East side, south house, chest"},
    {'r', 0x21, "Louran", "East side, narrow path house, item"},
    {'c', 0x92, "Louran", "East side, narrow path house, chest"},
    {'c', 0x8F, "Louran", "West side, Meilin's room, the scarf"},
    {'r', 0x1F, "Louran", "Town center behind the wall, item"},
    {'c', 0xFB, "Louran", "North side, chest"},
    {'c', 0xBE, "Louran", "North side, northeast house, chest"},
    {'c', 0xBF, "Louran", "North side, first house, chest"},
    {'r', 0x22, "Louran", "North side, house, item"},
    {'r', 0x23, "Louran", "North side, cellar, item"},
    {'r', 0x24, "Louran", "North side, last house, item"},
    {'g', 0xD8F12B, "Louran", "North side, graveyard, the rich man's grave"},
    {'s', 0x24, "Louran", "By day, shop, ware 1"},
    {'s', 0x25, "Louran", "By day, shop, ware 2"},
    {'s', 0x26, "Louran", "By day, shop, ware 3"},
    {'s', 0x27, "Louran", "By day, shop, ware 4"},
    {'s', 0x28, "Louran", "By day, shop, ware 5"},
    {'r', 0x59, "Loire Castle", "Storage, item"},
    {'c', 0xB, "Loire Castle", "King's room, chest"},
    {'r', 0x5A, "Loire Castle", "King's room, item"},
    {'r', 0x5E, "Loire Castle", "Eating contest, prize"},
    {'s', 0x34, "Loire", "Shop, ware 1"},
    {'s', 0x35, "Loire", "Shop, ware 2"},
    {'s', 0x36, "Loire", "Shop, ware 3"},
    {'s', 0x37, "Loire", "Shop, ware 4"},
    {'s', 0x38, "Loire", "Weapon shop, ware 1"},
    {'s', 0x39, "Loire", "Weapon shop, ware 2"},
    {'s', 0x3A, "Loire", "Weapon shop, ware 3"},
    {'s', 0x3B, "Loire", "Weapon shop, ware 4"},
    {'s', 0xA5, "Loire", "Magic shop, ware 1"},
    {'s', 0xA6, "Loire", "Magic shop, ware 2"},
    {'s', 0xA7, "Loire", "Magic shop, ware 3"},
    {'s', 0xA8, "Loire", "Magic shop, ware 4"},
    {'s', 0xA9, "Loire", "Magic shop, ware 5"},
    {'s', 0xAA, "Loire", "Magic shop, ware 6"},
    {'g', 0xCAA7F6, "Loire", "Flower girl"},
    {'g', 0xCADFE7, "Loire", "After the election, winemaker"},
    {'g', 0xCAE90B, "Loire", "After the election, Marily the tailor"},
    {'g', 0xCAC9FB, "Loire", "After the election, Matis the painter"},
    {'g', 0xCAF3D4, "Loire", "After the election, Pierre the tinkerer"},
    {'s', 0x3C, "Loire", "Grown town, shop, ware 1"},
    {'s', 0x3D, "Loire", "Grown town, shop, ware 2"},
    {'s', 0x3E, "Loire", "Grown town, shop, ware 3"},
    {'s', 0x3F, "Loire", "Grown town, shop, ware 4"},
    {'s', 0x40, "Loire", "Grown town, shop, ware 5"},
    {'s', 0x41, "Loire", "Grown town, weapon shop, ware 1"},
    {'s', 0x42, "Loire", "Grown town, weapon shop, ware 2"},
    {'s', 0x43, "Loire", "Grown town, weapon shop, ware 3"},
    {'s', 0x44, "Loire", "Grown town, weapon shop, ware 4"},
    {'s', 0x45, "Loire", "Grown town, weapon shop, ware 5"},
    {'s', 0x46, "Loire", "Grown town, weapon shop, ware 6"},
    {'s', 0xAB, "Loire", "Grown town, magic shop, ware 1"},
    {'s', 0xAC, "Loire", "Grown town, magic shop, ware 2"},
    {'s', 0xAD, "Loire", "Grown town, magic shop, ware 3"},
    {'s', 0xAE, "Loire", "Grown town, magic shop, ware 4"},
    {'s', 0xAF, "Loire", "Grown town, magic shop, ware 5"},
    {'s', 0xB0, "Loire", "Grown town, magic shop, ware 6"},
    {'s', 0xB1, "Loire", "Grown town, magic shop, ware 7"},
    {'s', 0xB2, "Loire", "Grown town, magic shop, ware 8"},
    {'s', 0xB3, "Loire", "Grown town, magic shop, ware 9"},
    {'s', 0xB4, "Loire", "Grown town, magic shop, ware 10"},
    {'s', 0xB5, "Loire", "Grown town, magic shop, ware 11"},
    {'s', 0x47, "Loire", "Largest town, weapon shop, ware 1"},
    {'s', 0x48, "Loire", "Largest town, weapon shop, ware 2"},
    {'s', 0x49, "Loire", "Largest town, weapon shop, ware 3"},
    {'s', 0x4A, "Loire", "Largest town, armor shop, ware 1"},
    {'s', 0x4B, "Loire", "Largest town, armor shop, ware 2"},
    {'s', 0x4C, "Loire", "Largest town, armor shop, ware 3"},
    {'s', 0xB6, "Loire", "Largest town, magic shop, ware 1"},
    {'s', 0xB7, "Loire", "Largest town, magic shop, ware 2"},
    {'s', 0xB8, "Loire", "Largest town, magic shop, ware 3"},
    {'s', 0xB9, "Loire", "Largest town, magic shop, ware 4"},
    {'s', 0xBA, "Loire", "Largest town, magic shop, ware 5"},
    {'s', 0xBB, "Loire", "Largest town, magic shop, ware 6"},
    {'s', 0xBC, "Loire", "Largest town, magic shop, ware 7"},
    {'s', 0xBD, "Loire", "Largest town, magic shop, ware 8"},
    {'s', 0xBE, "Loire", "Largest town, magic shop, ware 9"},
    {'s', 0xBF, "Loire", "Largest town, magic shop, ware 10"},
    {'s', 0xC0, "Loire", "Largest town, magic shop, ware 11"},
    {'s', 0x4D, "Loire", "Largest town, hidden shop, ware 1"},
    {'s', 0x4E, "Loire", "Largest town, hidden shop, ware 2"},
    {'s', 0x4F, "Loire", "Largest town, hidden shop, ware 3"},
    {'c', 0xB4, "Norfest", "Early forest, chest"},
    {'r', 0x1C, "Norfest", "Before the broken bridge, item"},
    {'c', 0xC9, "Norfest", "After the broken bridge, chest"},
    {'c', 0xCA, "Norfest", "Dark forest, chest"},
    {'c', 0xCB, "Norfest", "Dark Forest Lake, chest"},
    {'r', 0x1D, "Norfest", "Northern path, item"},
    {'c', 0xCC, "Norfest", "Western forest, chest"},
    {'r', 0x1E, "Norfest", "Dead end in the west, item"},
    {'c', 0x97, "Norfest", "Storkolm, house, chest"},
    {'c', 0x96, "Norfest", "Storkolm, house, the portrait"},
    {'c', 0xBA, "Sylvain Castle", "Outside the royal room, chest"},
    {'c', 0x93, "Sylvain Castle", "Storage, upper chest"},
    {'c', 0x94, "Sylvain Castle", "Storage, lower chest"},
    {'c', 0x95, "Sylvain Castle", "Chandelier room, the Ruby's chest"},
    {'c', 0xB7, "Sylvain Castle", "Chandelier room, right chest"},
    {'r', 0x25, "Sylvain Castle", "West corridor, item"},
    {'c', 0xB9, "Sylvain Castle", "West corridor, chest"},
    {'r', 0x26, "Sylvain Castle", "North hall, item"},
    {'c', 0xB6, "Sylvain Castle", "North hall, chest"},
    {'c', 0xB5, "Sylvain Castle", "1st floor dead end, chest"},
    {'r', 0x27, "Sylvain Castle", "East tower, item"},
    {'c', 0xB8, "Sylvain Castle", "East tower, chest"},
    {'g', 0xD1A42A, "Sylvain Castle", "Courtyard, the Sapphire in the acid"},
    {'g', 0xD1A4CE, "Sylvain Castle", "Fireplace, the Black Opal"},
    {'g', 0xD1A5F1, "Sylvain Castle", "Serpent carving, the Topaz"},
    {'g', 0xD7F136, "Sylvain Castle", "Columbus, for the four jewels"},
    {'g', 0xD39F8F, "Mermaid Tower", "Nana"},
    {'c', 0xFF, "Mermaid Tower", "Behind the Big Fish, chest"},
    {'g', 0xCC806F, "Mermaid Tower", "Mermaids at the entrance"},
    {'c', 0xCE, "Great Lakes", "First room, chest"},
    {'c', 0x98, "Great Lakes", "2nd waterfall, left chest"},
    {'c', 0xCD, "Great Lakes", "2nd waterfall, right chest"},
    {'r', 0x28, "Great Lakes", "Before the flood room, item"},
    {'c', 0xCF, "Great Lakes", "Before the flood room, chest"},
    {'c', 0xDB, "Great Lakes", "Underwater room, chest"},
    {'g', 0xCFA6E8, "Great Lakes", "Hitoderon (boss)"},
    {'c', 0x10, "Litz", "First house, chest; in the grown town an item in the cannery"},
    {'c', 0x12, "Litz", "Ship in the harbour, storage chest"},
    {'g', 0xCBE27B, "Litz", "Sailor, for the Tin Sheet"},
    {'r', 0x4F, "Litz", "Grown town, item behind the houses"},
    {'r', 0x60, "Litz", "Grown town, item in a house"},
    {'s', 0x69, "Litz", "Weapon shop, ware 1"},
    {'s', 0x6A, "Litz", "Weapon shop, ware 2"},
    {'s', 0x6B, "Litz", "Weapon shop, ware 3"},
    {'s', 0x6C, "Litz", "Weapon shop, ware 4"},
    {'s', 0x6D, "Litz", "Grown town, weapon shop, ware 1"},
    {'s', 0x6E, "Litz", "Grown town, weapon shop, ware 2"},
    {'s', 0x6F, "Litz", "Grown town, weapon shop, ware 3"},
    {'s', 0x70, "Litz", "Grown town, weapon shop, ware 4"},
    {'s', 0x71, "Litz", "Grown town, weapon shop, ware 5"},
    {'r', 0x4A, "Freedom", "House at the harbour, item"},
    {'g', 0xCB8063, "Freedom", "Harbour, the sailor's Royal Letter"},
    {'r', 0x54, "Freedom", "Bell's house, item"},
    {'e', 0x7, "Freedom", "Stoma, for the Tasty Meat"},
    {'e', 0x8, "Freedom", "Stoma, for the Tinned Sardines"},
    {'r', 0x4E, "Freedom", "Grown town, Tom's room, item"},
    {'s', 0x50, "Freedom", "Shop, also in Litz and Nirlake, ware 1"},
    {'s', 0x51, "Freedom", "Shop, also in Litz and Nirlake, ware 2"},
    {'s', 0x52, "Freedom", "Shop, also in Litz and Nirlake, ware 3"},
    {'s', 0x53, "Freedom", "Shop, also in Litz and Nirlake, ware 4"},
    {'s', 0x54, "Freedom", "Shop, also in Litz and Nirlake, ware 5"},
    {'s', 0x55, "Freedom", "Weapon shop, ware 1"},
    {'s', 0x56, "Freedom", "Weapon shop, ware 2"},
    {'s', 0x57, "Freedom", "Weapon shop, ware 3"},
    {'s', 0x58, "Freedom", "Weapon shop, ware 4"},
    {'s', 0x59, "Freedom", "Weapon shop, ware 5"},
    {'s', 0x5A, "Freedom", "Weapon shop, ware 6"},
    {'s', 0xC1, "Freedom", "Magic shop, ware 1"},
    {'s', 0xC2, "Freedom", "Magic shop, ware 2"},
    {'s', 0xC3, "Freedom", "Magic shop, ware 3"},
    {'s', 0xC4, "Freedom", "Magic shop, ware 4"},
    {'s', 0xC5, "Freedom", "Magic shop, ware 5"},
    {'s', 0xC6, "Freedom", "Magic shop, ware 6"},
    {'s', 0xC7, "Freedom", "Magic shop, later in the story, ware 1"},
    {'s', 0xC8, "Freedom", "Magic shop, later in the story, ware 2"},
    {'s', 0xC9, "Freedom", "Magic shop, later in the story, ware 3"},
    {'s', 0xCA, "Freedom", "Magic shop, later in the story, ware 4"},
    {'s', 0xCB, "Freedom", "Magic shop, later in the story, ware 5"},
    {'s', 0xCC, "Freedom", "Magic shop, later in the story, ware 6"},
    {'s', 0xCD, "Freedom", "Magic shop, later in the story, ware 7"},
    {'s', 0x5B, "Freedom", "Grown town, weapon shop, ware 1"},
    {'s', 0x5C, "Freedom", "Grown town, weapon shop, ware 2"},
    {'s', 0x5D, "Freedom", "Grown town, weapon shop, ware 3"},
    {'s', 0x5E, "Freedom", "Grown town, armor shop, ware 1"},
    {'s', 0x5F, "Freedom", "Grown town, armor shop, ware 2"},
    {'s', 0x60, "Freedom", "Grown town, armor shop, ware 3"},
    {'s', 0xCE, "Freedom", "Grown town, magic shop, ware 1"},
    {'s', 0xCF, "Freedom", "Grown town, magic shop, ware 2"},
    {'s', 0xD0, "Freedom", "Grown town, magic shop, ware 3"},
    {'s', 0xD1, "Freedom", "Grown town, magic shop, ware 4"},
    {'s', 0xD2, "Freedom", "Grown town, magic shop, ware 5"},
    {'s', 0xD3, "Freedom", "Grown town, magic shop, ware 6"},
    {'s', 0xD4, "Freedom", "Grown town, magic shop, ware 7"},
    {'s', 0xD5, "Freedom", "Grown town, magic shop, ware 8"},
    {'s', 0xD6, "Freedom", "Grown town, magic shop, ware 9"},
    {'s', 0xD7, "Freedom", "Grown town, magic shop, later, ware 1"},
    {'s', 0xD8, "Freedom", "Grown town, magic shop, later, ware 2"},
    {'s', 0xD9, "Freedom", "Grown town, magic shop, later, ware 3"},
    {'s', 0xDA, "Freedom", "Grown town, magic shop, later, ware 4"},
    {'s', 0xDB, "Freedom", "Grown town, magic shop, later, ware 5"},
    {'s', 0xDC, "Freedom", "Grown town, magic shop, later, ware 6"},
    {'s', 0xDD, "Freedom", "Grown town, magic shop, later, ware 7"},
    {'s', 0xDE, "Freedom", "Grown town, magic shop, later, ware 8"},
    {'s', 0xDF, "Freedom", "Grown town, magic shop, later, ware 9"},
    {'s', 0xE0, "Freedom", "Grown town, magic shop, later, ware 10"},
    {'s', 0x61, "Freedom", "Largest town, weapon shop, ware 1"},
    {'s', 0x62, "Freedom", "Largest town, weapon shop, ware 2"},
    {'s', 0x63, "Freedom", "Largest town, weapon shop, ware 3"},
    {'s', 0x64, "Freedom", "Largest town, weapon shop, ware 4"},
    {'s', 0x65, "Freedom", "Largest town, armor shop, ware 1"},
    {'s', 0x66, "Freedom", "Largest town, armor shop, ware 2"},
    {'s', 0x67, "Freedom", "Largest town, armor shop, ware 3"},
    {'s', 0x68, "Freedom", "Largest town, armor shop, ware 4"},
    {'s', 0xEF, "Freedom", "Largest town, magic shop, ware 1"},
    {'s', 0xF0, "Freedom", "Largest town, magic shop, ware 2"},
    {'s', 0xF1, "Freedom", "Largest town, magic shop, ware 3"},
    {'s', 0xF2, "Freedom", "Largest town, magic shop, ware 4"},
    {'s', 0xF3, "Freedom", "Largest town, magic shop, ware 5"},
    {'s', 0xF4, "Freedom", "Largest town, magic shop, ware 6"},
    {'s', 0xF5, "Freedom", "Largest town, magic shop, ware 7"},
    {'s', 0xF6, "Freedom", "Largest town, magic shop, ware 8"},
    {'s', 0xF7, "Freedom", "Largest town, magic shop, ware 9"},
    {'s', 0xF8, "Freedom", "Largest town, magic shop, ware 10"},
    {'s', 0xF9, "Freedom", "Largest town, magic shop, ware 11"},
    {'s', 0xFA, "Freedom", "Largest town, magic shop, ware 12"},
    {'s', 0xFB, "Freedom", "Largest town, magic shop, ware 13"},
    {'s', 0xFC, "Freedom", "Largest town, magic shop, ware 14"},
    {'s', 0xFD, "Freedom", "Largest town, magic shop, ware 15"},
    {'c', 0x11, "Nirlake", "Storage, chest; in the new town an item"},
    {'g', 0xCCE030, "Nirlake", "Burnt or new town, man with the letters"},
    {'g', 0xCCCAFB, "Nirlake", "Will's house in the east, the Airfield Plans"},
    {'r', 0x4B, "Nirlake", "Grown town, item"},
    {'s', 0x7F, "Nirlake", "Grown town, weapon shop, ware 1"},
    {'s', 0x80, "Nirlake", "Grown town, weapon shop, ware 2"},
    {'s', 0x81, "Nirlake", "Grown town, weapon shop, ware 3"},
    {'c', 0xC, "Nirlake", "Will's house in the east, the tin sheet"},
    {'r', 0x57, "Liotto", "Restaurant's back room, item"},
    {'r', 0x5C, "Liotto", "Cream-a-Cat, prize"},
    {'s', 0x72, "Liotto", "Shop, ware 1"},
    {'s', 0x73, "Liotto", "Shop, ware 2"},
    {'s', 0x74, "Liotto", "Shop, ware 3"},
    {'s', 0x75, "Liotto", "Shop, ware 4"},
    {'s', 0x76, "Liotto", "Shop, ware 5"},
    {'s', 0x77, "Liotto", "Shop, ware 6"},
    {'s', 0x78, "Liotto", "Shop, ware 7"},
    {'r', 0x58, "Yunkou", "Behind the top right building, Item"},
    {'r', 0x50, "Yunkou", "Apartment of the family, item"},
    {'s', 0x79, "Yunkou", "Shop, ware 1"},
    {'s', 0x7A, "Yunkou", "Shop, ware 2"},
    {'s', 0x7B, "Yunkou", "Shop, ware 3"},
    {'s', 0x7C, "Yunkou", "Shop, ware 4"},
    {'s', 0x7D, "Yunkou", "Shop, ware 5"},
    {'s', 0x7E, "Yunkou", "Shop, ware 6"},
    {'s', 0xFE, "Yunkou", "Magic shop, ware 1"},
    {'s', 0xFF, "Yunkou", "Magic shop, ware 2"},
    {'s', 0x100, "Yunkou", "Magic shop, ware 3"},
    {'s', 0x101, "Yunkou", "Magic shop, ware 4"},
    {'s', 0x102, "Yunkou", "Magic shop, ware 5"},
    {'s', 0x103, "Yunkou", "Magic shop, ware 6"},
    {'s', 0x104, "Yunkou", "Magic shop, ware 7"},
    {'s', 0x105, "Yunkou", "Magic shop, ware 8"},
    {'s', 0x106, "Yunkou", "Magic shop, ware 9"},
    {'s', 0x107, "Yunkou", "Magic shop, ware 10"},
    {'s', 0x108, "Yunkou", "Magic shop, ware 11"},
    {'s', 0x109, "Yunkou", "Magic shop, ware 12"},
    {'s', 0x10A, "Yunkou", "Magic shop, ware 13"},
    {'s', 0x10B, "Yunkou", "Magic shop, ware 14"},
    {'s', 0x10C, "Yunkou", "Magic shop, later in the story, ware 1"},
    {'s', 0x10D, "Yunkou", "Magic shop, later in the story, ware 2"},
    {'s', 0x10E, "Yunkou", "Magic shop, later in the story, ware 3"},
    {'s', 0x10F, "Yunkou", "Magic shop, later in the story, ware 4"},
    {'s', 0x110, "Yunkou", "Magic shop, later in the story, ware 5"},
    {'s', 0x111, "Yunkou", "Magic shop, later in the story, ware 6"},
    {'s', 0x112, "Yunkou", "Magic shop, later in the story, ware 7"},
    {'s', 0x113, "Yunkou", "Magic shop, later in the story, ware 8"},
    {'s', 0x114, "Yunkou", "Magic shop, later in the story, ware 9"},
    {'s', 0x115, "Yunkou", "Magic shop, later in the story, ware 10"},
    {'s', 0x116, "Yunkou", "Magic shop, later in the story, ware 11"},
    {'s', 0x117, "Yunkou", "Magic shop, later in the story, ware 12"},
    {'s', 0x118, "Yunkou", "Magic shop, later in the story, ware 13"},
    {'s', 0x119, "Yunkou", "Magic shop, later in the story, ware 14"},
    {'s', 0x11A, "Yunkou", "Magic shop, later in the story, ware 15"},
    {'c', 0xC1, "Dragoon Castle", "Northeast room, chest"},
    {'r', 0x4D, "Dragoon Castle", "Northeast room, item"},
    {'c', 0xC2, "Dragoon Castle", "Side room, upper chest"},
    {'c', 0xC3, "Dragoon Castle", "Side room, lower chest"},
    {'r', 0x53, "Dragoon Castle", "2nd basement, item"},
    {'r', 0x52, "Dragoon Castle", "Dungeon, item"},
    {'c', 0xC4, "Dragoon Castle", "Dungeon, chest"},
    {'r', 0x56, "Suncoast", "Mayor, stone on the shelf"},
    {'g', 0xCCF8B0, "Suncoast", "Ranch, rancher"},
    {'s', 0x8E, "Suncoast", "Shop, also in grown towns, ware 1"},
    {'s', 0x8F, "Suncoast", "Shop, also in grown towns, ware 2"},
    {'s', 0x90, "Suncoast", "Shop, also in grown towns, ware 3"},
    {'s', 0x91, "Suncoast", "Shop, also in grown towns, ware 4"},
    {'s', 0x92, "Suncoast", "Shop, also in grown towns, ware 5"},
    {'s', 0x93, "Suncoast", "Shop, also in grown towns, ware 6"},
    {'s', 0x94, "Suncoast", "Shop, also in grown towns, ware 7"},
    {'s', 0x82, "Suncoast", "Weapon shop, ware 1"},
    {'s', 0x83, "Suncoast", "Weapon shop, ware 2"},
    {'s', 0x84, "Suncoast", "Grown town, weapon shop, ware 1"},
    {'s', 0x85, "Suncoast", "Grown town, weapon shop, ware 2"},
    {'s', 0x86, "Suncoast", "Grown town, weapon shop, ware 3"},
    {'s', 0x87, "Suncoast", "Grown town, weapon shop, ware 4"},
    {'s', 0x88, "Suncoast", "Grown town, weapon shop, ware 5"},
    {'s', 0xE1, "Suncoast", "Grown town, magic shop, ware 1"},
    {'s', 0xE2, "Suncoast", "Grown town, magic shop, ware 2"},
    {'s', 0xE3, "Suncoast", "Grown town, magic shop, ware 3"},
    {'s', 0xE4, "Suncoast", "Grown town, magic shop, ware 4"},
    {'s', 0xE5, "Suncoast", "Grown town, magic shop, ware 5"},
    {'s', 0xE6, "Suncoast", "Grown town, magic shop, ware 6"},
    {'s', 0xE7, "Suncoast", "Grown town, magic shop, ware 7"},
    {'s', 0xE8, "Suncoast", "Grown town, magic shop, ware 8"},
    {'s', 0xE9, "Suncoast", "Grown town, magic shop, ware 9"},
    {'s', 0xEA, "Suncoast", "Grown town, magic shop, ware 10"},
    {'s', 0xEB, "Suncoast", "Grown town, magic shop, ware 11"},
    {'s', 0xEC, "Suncoast", "Grown town, magic shop, ware 12"},
    {'s', 0xED, "Suncoast", "Grown town, magic shop, ware 13"},
    {'s', 0xEE, "Suncoast", "Grown town, magic shop, ware 14"},
    {'r', 0x4C, "Neotokio", "Apartment with beds, item"},
    {'r', 0x5B, "Neotokio", "Noodle contest, prize"},
    {'c', 0x99, "Neotokio", "Sewers, behind the crawl hole, chest"},
    {'c', 0xC6, "Neotokio", "Sewers, narrow passage, chest"},
    {'r', 0x29, "Neotokio", "Sewers, big room, item"},
    {'c', 0xC7, "Neotokio", "Sewers, big room, upper chest"},
    {'c', 0xC8, "Neotokio", "Sewers, big room, lower chest"},
    {'r', 0x2A, "Neotokio", "Sewers, huge room, item"},
    {'c', 0xD1, "Neotokio", "Sewers, huge room, chest"},
    {'g', 0xD3AB78, "Neotokio", "Sewers, girl with the lion"},
    {'c', 0xC0, "Lab", "Under the machines, chest"},
    {'c', 0xFC, "Lab", "Lower floor, chest"},
    {'r', 0x2B, "Labtower", "Item on the ground"},
    {'c', 0xD0, "Labtower", "Chest"},
    {'r', 0x62, "Grand Mosque", "Back room of a house, item"},
    {'s', 0x89, "Grand Mosque", "Shop, ware 1"},
    {'s', 0x8A, "Grand Mosque", "Shop, ware 2"},
    {'s', 0x8B, "Grand Mosque", "Shop, ware 3"},
    {'s', 0x8C, "Grand Mosque", "Shop, ware 4"},
    {'s', 0x8D, "Grand Mosque", "Shop, ware 5"},
    {'r', 0x55, "Colorado", "Across the bridge, item"},
    {'g', 0xD78B7B, "Airsrock", "Man at the top"},
    {'g', 0xD7CB16, "Astarica", "Goblet"},
    {'r', 0xC, "Astarica", "Dream dungeon, item"},
    {'c', 0xC5, "Astarica", "Dream dungeon, chest"},
    {'c', 0xD, "Wilds: Europe and Africa", "Mushroom Forest, upper chest"},
    {'c', 0xE, "Wilds: Europe and Africa", "Mushroom Forest, lower chest"},
    {'c', 0xF, "Wilds: Europe and Africa", "Mushroom Forest, the mushroom"},
    {'c', 0xE8, "Wilds: Europe and Africa", "Desert north of the Caravan, upper chest"},
    {'c', 0xE9, "Wilds: Europe and Africa", "Desert north of the Caravan, lower chest"},
    {'g', 0xD78045, "Wilds: Europe and Africa", "Desert southeast of Litz, skeleton"},
    {'r', 0x2D, "Wilds: Europe and Africa", "Cave east of Loire Castle, item"},
    {'r', 0x30, "Wilds: Europe and Africa", "Ice cave far north of Norfest, item"},
    {'c', 0xE7, "Wilds: Asia", "Cave north of Louran, chest"},
    {'r', 0x2C, "Wilds: Asia", "Forest northeast of Louran, item"},
    {'c', 0xDE, "Wilds: North America", "Trees southeast of Sanctuar, left chest"},
    {'c', 0xDF, "Wilds: North America", "Trees southeast of Sanctuar, right chest"},
    {'c', 0xF2, "Wilds: North America", "Gumin Forest, creature in the north"},
    {'c', 0xF3, "Wilds: North America", "Gumin Forest, creature in the south"},
    {'c', 0xE0, "Wilds: North America", "Ruins in Alaska, chest"},
    {'c', 0xDC, "Wilds: South America", "Ruins southwest of Liotto, lower chest"},
    {'c', 0xDD, "Wilds: South America", "Ruins southwest of Liotto, upper chest"},
    {'r', 0x2F, "Wilds: South America", "Mage shop south of Lumina, item"},
    {'s', 0x97, "Wilds: South America", "Mage shop south of Lumina, ware 1"},
    {'s', 0x98, "Wilds: South America", "Mage shop south of Lumina, ware 2"},
    {'r', 0x5F, "Wilds: South America", "Maze, prize"},
    {'c', 0xE1, "Wilds: Australia, South Pole", "Mountain west of Airsrock, upper chest"},
    {'c', 0xE2, "Wilds: Australia, South Pole", "Mountain west of Airsrock, lower chest"},
    {'c', 0xD2, "Wilds: Australia, South Pole", "Northern island, right chest"},
    {'c', 0xE3, "Wilds: Australia, South Pole", "Northern island, left chest"},
    {'c', 0xE4, "Wilds: Australia, South Pole", "Southern island, left chest"},
    {'c', 0xE5, "Wilds: Australia, South Pole", "Southern island, right chest"},
    {'c', 0xF1, "Wilds: Australia, South Pole", "Forest southwest of Suncoast, chest"},
    {'r', 0x2E, "Wilds: Australia, South Pole", "Jungle island southeast of Suncoast, item"},
    {'c', 0xEF, "Wilds: Australia, South Pole", "South Pole, right chest"},
    {'c', 0xF0, "Wilds: Australia, South Pole", "South Pole, left chest"},
    {'c', 0xEA, "Wilds: Australia, South Pole", "Mu, upper chest"},
    {'c', 0xEB, "Wilds: Australia, South Pole", "Mu, lower chest"},
    /* at the end: the settings count the areas */
    {'g', 0xD3D8B6, "Airship", "In place of the Time Bombs"},
    {'e', 0x6, "Rich's", "Rich, for Matis's Painting"},
    {'t', 0x6, "Underworld", "Mu's cave"},
    {'t', 0x7, "Underworld", "Polynesia's temple"},
};
#define PLACES (int)(sizeof s_place / sizeof s_place[0])
_Static_assert(sizeof s_place / sizeof s_place[0] <= TERRA_PLACES_MAX, "TERRA_PLACES_MAX is too small");
const TerraPlaceName *const kPlaceName = s_place;
const int kPlaceNames = PLACES;

const TerraPlaceName *TerraPlaceNameOf(char kind, int key)
{
    for (int i = 0; i < PLACES; i++)
        if (s_place[i].kind == kind && s_place[i].key == key)
            return &s_place[i];
    return NULL;
}

/* ---- names of the player ------------------------------------------------- */

static const char *s_built_in[PLACES];      /* of those that have another name now */

static const char *BuiltIn(int i)
{
    return s_built_in[i] ? s_built_in[i] : s_place[i].name;
}

const char *TerraPlaceWare(int i)
{
    const char *ware = s_place[i].kind == 's' ? strstr(BuiltIn(i), ", ware ") : NULL;
    return ware ? ware : "";
}

int TerraPlaceHead(int i)
{
    if (TerraPlaceWare(i)[0])
        while (i > 0 && strcmp(TerraPlaceWare(i), ", ware 1") != 0)
            i--;
    return i;
}

void TerraPlaceTitle(int i, bool built_in, char *out, size_t size)
{
    const char *name = built_in ? BuiltIn(i) : s_place[i].name;
    snprintf(out, size, "%.*s", (int)(strlen(name) - strlen(TerraPlaceWare(i))), name);
}

static void RenameOne(int i, const char *title)
{
    char old[128];
    if (s_built_in[i]) {
        free((char *)s_place[i].name);
        s_place[i].name = s_built_in[i];
        s_built_in[i] = NULL;
    }
    TerraPlaceTitle(i, true, old, sizeof old);
    if (!title[0] || strcmp(title, old) == 0)
        return;
    const size_t size = strlen(title) + strlen(TerraPlaceWare(i)) + 1;
    char *name = malloc(size);
    if (!name)
        return;
    snprintf(name, size, "%s%s", title, TerraPlaceWare(i));
    s_built_in[i] = s_place[i].name;
    s_place[i].name = name;
}

/* Without blanks around it, tabs and line ends, and not in the middle of a letter. */
static void Tidy(char *out, const char *title)
{
    size_t n = 0;
    while (*title == ' ' || *title == '\t')
        title++;
    for (; *title && *title != '\n' && *title != '\r' && n < TERRA_PLACE_TITLE - 1; title++)
        out[n++] = (unsigned char)*title < ' ' ? ' ' : *title;
    if (((unsigned char)*title & 0xC0) == 0x80) {
        while (n && ((unsigned char)out[n - 1] & 0xC0) == 0x80)
            n--;
        n -= n > 0;
    }
    while (n && out[n - 1] == ' ')
        n--;
    out[n] = 0;
}

void TerraPlaceRename(int i, const char *title)
{
    char tidy[TERRA_PLACE_TITLE];
    if (i < 0 || i >= PLACES)
        return;
    Tidy(tidy, title);
    const int head = TerraPlaceHead(i);
    for (i = head; i < PLACES && TerraPlaceHead(i) == head; i++)
        RenameOne(i, tidy);
}

bool TerraPlaceRenamed(int i)
{
    return s_built_in[i] != NULL;
}

void TerraPlaceNamesLoad(const char *path)
{
    char line[512], kind;
    unsigned key;
    FILE *f = fopen(path, "r");
    if (!f)
        return;
    while (fgets(line, sizeof line, f)) {
        char *name = strchr(line, '\t');
        if (line[0] == '#' || !name || sscanf(line, "%c%x", &kind, &key) != 2)
            continue;
        name++;
        name[strcspn(name, "\t\r\n")] = 0;
        const TerraPlaceName *p = TerraPlaceNameOf(kind, (int)key);
        if (p)
            TerraPlaceRename((int)(p - s_place), name);
    }
    fclose(f);
}

bool TerraPlaceNamesSave(const char *path)
{
    FILE *f = TerraFileBegin(path, "w");
    if (!f)
        return false;
    fprintf(f, "# Names of checks that were changed in the game: right click on a check in the\n"
               "# location tracker. Into the source with tools/rando/names.py.\n"
               "# <check><TAB><name><TAB><what it was>\n");
    for (int i = 0; i < PLACES; i++) {
        char now[128], was[128];
        if (!s_built_in[i] || TerraPlaceHead(i) != i)
            continue;
        TerraPlaceTitle(i, false, now, sizeof now);
        TerraPlaceTitle(i, true, was, sizeof was);
        fprintf(f, "%c%X\t%s\t%s - %s\n", s_place[i].kind, (unsigned)s_place[i].key, now, s_place[i].area, was);
    }
    return TerraFileCommit(f, path);
}

/* ---- where a map is ------------------------------------------------------ */

#define EUROPE   "Wilds: Europe and Africa"
#define ASIA     "Wilds: Asia"
#define NORTH    "Wilds: North America"
#define SOUTH    "Wilds: South America"
#define OCEANIA  "Wilds: Australia, South Pole"
#define GREENLAND "Greenland"

/* From this map on; the areas of kPlaceName, and some that have no places. */
static const struct { short map; const char *area; } kArea[] = {
    {0, ""}, {3, "Underworld"}, {4, ""}, {10, "Crysta"}, {34, ""}, {60, "Crysta"}, {65, ""}, {70, "Ra Tree"}, {73, SOUTH},
    {76, "Sanctuar"}, {80, "Windvale"}, {82, "Quintet"}, {83, "Safarium"}, {96, "Louran"}, {113, "Toll"},
    {115, "Molly"}, {117, "Quintet"}, {118, "Chicken"}, {120, "Colorado"}, {121, "Lhasa"},
    {136, "Nomadic people"}, {140, "Quatros"}, {144, "Caravan"}, {148, ""}, {149, GREENLAND},
    {156, "Loire Castle"}, {190, "Loire"}, {256, "Tower 1"}, {262, ""}, {263, "Tower 2"}, {270, "Tower 3"},
    {277, "Tower 4"}, {284, "Tower 5"}, {292, ""}, {293, "Astarica"}, {294, ""}, {295, "Portal"}, {297, ""}, {298, "Underworld"},
    {300, "Ra Tree"}, {325, "Grecliff"}, {350, "Zue"}, {370, "Eklemata"}, {400, "Norfest"}, {420, "Louran"},
    {469, "Sylvain Castle"}, {500, "Norfest"}, {512, ""}, {514, "Norfest"}, {517, "Dryvale"}, {518, "Taklama"},
    {519, "Gobi"}, {520, "Guiana"}, {521, "Airsrock"}, {522, ""}, {530, "Canyon"}, {539, "Great Lakes"},
    {540, "Mermaid Tower"}, {550, "Lab"}, {570, "Great Lakes"}, {590, "Neotokio"}, {600, "Labtower"},
    {630, "Sylvain Castle"}, {634, EUROPE}, {635, "Astarica"}, {640, "Dark Gaia"}, {642, ""},
    {650, "Airship"}, {663, ""}, {700, OCEANIA}, {701, SOUTH}, {702, NORTH}, {704, ""}, {707, OCEANIA},
    {711, ""}, {713, ASIA}, {714, EUROPE}, {715, ""}, {716, EUROPE}, {717, OCEANIA}, {719, GREENLAND},
    {720, ""}, {722, NORTH}, {723, ASIA}, {724, ""}, {725, EUROPE}, {726, OCEANIA}, {727, SOUTH},
    {728, ""}, {730, OCEANIA}, {733, ""}, {736, EUROPE}, {737, ""}, {800, "Loire"}, {808, "Quintet"},
    {815, "Loire"}, {843, "Freedom"}, {908, "Indus River"}, {910, "Litz"}, {938, "Freedom"}, {939, "Liotto"},
    {940, "Litz"}, {942, "Nirlake"}, {956, "Liotto"}, {967, "Quintet"}, {968, "Yunkou"}, {984, "Neotokio"},
    {1003, ""}, {1004, "Suncoast"}, {1033, ""}, {1036, "Grand Mosque"}, {1045, ""}, {1050, "Litz"},
    {1051, "Freedom"}, {1052, "Litz"}, {1054, "Dragoon Castle"}, {1077, "Nirlake"}, {1096, "Farm"},
    {1098, "Rich's"}, {1102, "Tent"}, {1104, ""},
};

const char *TerraPlaceAreaOf(int map)
{
    const char *area = "";
    for (int i = 0; i < (int)(sizeof kArea / sizeof kArea[0]) && kArea[i].map <= map; i++)
        area = kArea[i].area;
    return area;
}

const TerraLevelArea kLevelArea[TERRA_LEVEL_AREAS] = {
    {"Tower 1", 32, 1, 4}, {"Tower 2", 38, 1, 4}, {"Tower 3", 37, 2, 4}, {"Tower 4", 50, 2, 4}, {"Tower 5", 9, 2, 7},
    {"Ra Tree", 69, 8, 12}, {"Grecliff", 83, 10, 13}, {"Zue", 85, 10, 16}, {"Eklemata", 97, 12, 15},
    {"Louran", 161, 16, 18}, {"Norfest", 114, 19, 22}, {"Sylvain Castle", 68, 20, 24}, {"Astarica", 17, 18, 26},
    {"Mermaid Tower", 11, 23, 25}, {"Great Lakes", 79, 23, 26}, {"Neotokio", 38, 23, 28}, {"Lab", 45, 24, 27},
    {"Labtower", 47, 24, 32}, {"Airship", 28, 30, 33}, {"Dark Gaia", 2, 34, 37},
};

int TerraLevelAreaOf(const char *area)
{
    for (int i = 0; i < TERRA_LEVEL_AREAS; i++)
        if (strcmp(kLevelArea[i].area, area) == 0)
            return i;
    return -1;
}

const char *TerraPlaceWilds(int continent, int x, int y)
{
    /* Its own coast, not the islands in front of it. */
    if (continent == 4 && y < 80 && x >= (y < 42 ? 211 : y < 56 ? 207 : 213))
        return GREENLAND;
    static const char *const kWilds[6] = {OCEANIA, ASIA, SOUTH, EUROPE, NORTH, OCEANIA};
    return continent < 0 || continent > 5 ? "" : continent == 1 && x < 68 ? EUROPE : kWilds[continent];
}
