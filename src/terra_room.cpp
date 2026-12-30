/* Pictures of whole maps, see terra_room.h. */

#include "terra_room.h"

#include <algorithm>

extern "C" {
#include "common_rtl.h"
#include "terra_select.h"
#include "terra_state.h"
}

namespace {

const uint32_t kScripts = 0x86959C, kParts = 0x86A28C, kShown = 0x99C57A;
const uint32_t kHouses = 0x99D4E7;
const uint32_t kHeads[2] = {0x828000, 0x838000}, kScreens = 0x99C2AE;
enum { TILE = 16, PAGE = 16, TILES = 0x1000, VRAM = 0x10000 };

/* The ROM in one piece, whatever bank the address is in. */
uint32_t Flat(uint32_t at) { return 0xC00000u | (at & 0x3FFFFFu); }
int B(uint32_t at) { return *RomPtr(Flat(at)); }
int W(uint32_t at) { return B(at) | B(at + 1) << 8; }

struct Layer {
    int w = 0, h = 0;               /* pages */
    std::vector<uint8_t> map, tiles = std::vector<uint8_t>(TILES);
};

struct Loaded {
    std::vector<uint8_t> vram = std::vector<uint8_t>(VRAM);
    uint32_t color[256] = {};
    Layer layer[2];
};

/* Packed or as it is. */
std::vector<uint8_t> Data(uint32_t at, size_t size, bool raw)
{
    std::vector<uint8_t> out(size);
    if (raw)
        for (size_t i = 0; i < size; i++)
            out[i] = (uint8_t)B(at + (uint32_t)i);
    else
        out.resize(TerraUnpack(Flat(at), out.data(), size));
    return out;
}

void Put(std::vector<uint8_t> &to, size_t at, const std::vector<uint8_t> &from, size_t first, size_t last)
{
    last = std::min(last, from.size());
    for (size_t i = first; i < last && at < to.size(); i++)
        to[at++] = from[i];
}

uint32_t Color(int word)
{
    const int r = (word & 31) * 255 / 31, g = (word >> 5 & 31) * 255 / 31, b = (word >> 10 & 31) * 255 / 31;
    return 0xFF000000u | (uint32_t)(b << 16 | g << 8 | r);
}

uint32_t Part(uint32_t table, int n)
{
    return (uint32_t)(W(table + 3 * n) | B(table + 3 * n + 2) << 16);
}

/* Runs the script of a map. */
bool Load(int map, Loaded *out)
{
    struct Call { uint32_t back; bool label; };
    std::vector<Call> calls;
    uint32_t a = Part(kScripts, map);
    int last = 0;                   /* the part that runs at the end */
    auto pointer = [&](uint32_t at) {
        const int b0 = B(at), b1 = B(at + 1), b2 = B(at + 2);
        const uint32_t bank = ((uint32_t)(b2 << 1 | b1 >> 7) + (a >> 16)) & 255, lo = (uint32_t)(b0 | (b1 & 0x7F) << 8);
        return bank << 16 | lo | (bank < 0xC0 ? 0x8000u : 0u);
    };
    for (int step = 0; step < 400; step++) {
        const int op = B(a), g0 = B(a + 1), g1 = B(a + 2), g2 = B(a + 3), g3 = B(a + 4);
        if (!op) {
            if (!calls.empty()) {
                a = calls.back().back;
                calls.pop_back();
            } else if (last) {
                a = Part(kParts, last);
                last = 0;
            } else {
                return out->layer[0].w || out->layer[1].w;
            }
        } else if (op & 0x80) {
            const int dst = B(a + 7);
            if (g2 == 0xFF)         /* Mode 7 */
                return false;
            const bool raw = g0 & 0x80;
            const size_t first = (size_t)(g0 & 0x7F) << 9, end = (size_t)(g1 & 0x7F) << 9;
            const bool slice = raw || (dst & 0x80);
            const std::vector<uint8_t> data = Data(pointer(a + 4), raw ? end : 0x8000, raw);
            Put(out->vram, (size_t)(dst & 0x7E) << 9, data, slice ? first : 0, slice ? end : data.size());
            a += 9;
        } else if (op & 0x40) {
            const uint32_t from = pointer(a + 4);
            for (int i = 0; i < g1 - g0 && g2 + i < 256; i++)
                out->color[g2 + i] = Color(W(from + 2 * (uint32_t)(g0 + i)));
            a += 7;
        } else if (op & 0x20) {
            if (!g3)
                return false;
            if (!(g3 & 0x80)) {
                const std::vector<uint8_t> data = Data(pointer(a + 5), TILES, g0 & 0x80);
                for (int k = 0; k < 2; k++)
                    if (g3 >> k & 1)
                        Put(out->layer[k].tiles, (size_t)g2 << 6, data, (size_t)(g0 & 0x7F) << 6, (size_t)g1 << 6);
            }
            a += 8;
        } else if (op & 0x10) {
            const uint32_t from = pointer(a + 2);
            const int w = B(from), h = B(from + 1);
            if (!w || !h || w > 16 || h > 16)
                return false;
            const size_t size = (size_t)w * h * PAGE * PAGE * 2;
            for (int k = 0; k < 2; k++)
                if (g0 >> k & 1) {
                    out->layer[k].w = w;
                    out->layer[k].h = h;
                    out->layer[k].map = Data(from + 2, size, g0 & 0x80);
                    out->layer[k].map.resize(size);
                }
            a += 5;
        } else if (op & 0x08) {
            const int n = g1 | g2 << 8;
            const bool label = !calls.empty() && calls.back().label;
            if (g0 == 0xFD) {       /* on a flag, bit 15: if it is not set */
                a = TerraFlag(n & 0x7FFF) != !!(n & 0x8000) ? Part(kParts, g3 | B(a + 5) << 8) : a + 6;
            } else if (g0 == 0xFA) {
                last = n;
                a += 4;
            } else if (g0 == 0xF9) {
                calls.push_back({a + 4, !!(n & 0x8000)});
                a = Part(kParts, n & 0x7FFF);
            } else if (g0 == 0xF8) {
                if (calls.empty()) {
                    a += 2;
                } else {
                    a = calls.back().back;
                    calls.pop_back();
                }
            } else if (label && g0 != 0 && g0 != 0xFC) {
                a = calls.back().back;
                calls.pop_back();
            } else {
                a = g0 == 0xFF ? Part(kParts, n) : a + 4;
            }
        } else {
            a += op & 0x04 ? (g3 ? 6 : 5) : op & 0x02 ? 6 : 7;
        }
    }
    return false;
}

struct House { int flag, layer, from_x, from_y, w, h, x, y, tile; };     /* tile -1: copied */

std::vector<House> Houses(int map)
{
    std::vector<House> out;
    int flag = 0x27F;
    for (uint32_t a = kHouses; !(W(a) & 0x8000) && flag < 0x800; a += 8) {
        const int head = W(a);
        if (!(head & 0x4000))
            flag++;
        if ((head & 0x1FFF) != map)
            continue;
        if (W(a + 2) == 0xFFFF)
            out.push_back({flag, head >> 13 & 1, 0, 0, 1, 1, B(a + 6), B(a + 7), W(a + 4)});
        else
            out.push_back({flag, head >> 13 & 1, B(a + 2), B(a + 3), B(a + 4), B(a + 5), B(a + 6), B(a + 7), -1});
    }
    return out;
}

void Build(int map, Loaded *room)
{
    for (const House &h : Houses(map)) {
        Layer &l = room->layer[h.layer];
        const int w = l.w * PAGE, height = l.h * PAGE;
        if (!TerraFlag(h.flag) || std::max(h.from_x, h.x) + h.w > w || std::max(h.from_y, h.y) + h.h > height)
            continue;
        for (int y = 0; y < h.h; y++)
            for (int x = 0; x < h.w; x++) {
                const size_t to = (size_t)((h.y + y) * w + h.x + x) * 2, from = (size_t)((h.from_y + y) * w + h.from_x + x) * 2;
                l.map[to] = h.tile < 0 ? l.map[from] : (uint8_t)h.tile;
                l.map[to + 1] = h.tile < 0 ? l.map[from + 1] : (uint8_t)(h.tile >> 8);
            }
    }
}

/* How the game puts the two layers together, by the byte in the head of the map. */
struct Screen {
    int main = 3, sub = 0;          /* BG1 and BG2 of the console: bits 0 and 1 */
    int math = 0;                   /* bit 7: subtract, bit 6: half; 0-5: what takes part */
    bool swap = false;              /* its BG1 is the script's BG2 */
};

Screen ScreenOf(int map)
{
    Screen out;
    for (uint32_t heads : kHeads) {
        const int at = W(heads + 2 * (uint32_t)map);
        if (!at)
            continue;
        const uint32_t head = (heads & 0xFF0000u) | (uint32_t)at;
        if (B(head) == 0xFF)
            break;
        const int entry = W(kScreens + 2 * (uint32_t)(B(head + 1) & 0x3F));
        const uint32_t from = (kScreens & 0xFF0000u) | (uint32_t)entry;
        if (!entry || !(B(from) & 3))   /* both off until a scene wants them */
            break;
        out.main = B(from) & 3;
        out.sub = B(from + 2) & 2 ? B(from + 1) & 3 : 0;
        out.math = B(from + 3);
        out.swap = B(from + 5) & 0x80;
        break;
    }
    return out;
}

/* The half of a layer that is behind (0) or in front (1), in colors with mark. */
void Draw(const Loaded &from, const Layer &layer, int front, uint32_t mark, const TerraRoom &room,
          std::vector<uint32_t> *out)
{
    if (!layer.w)
        return;
    const int across = layer.w * PAGE, down = layer.h * PAGE;
    for (int ty = 0; ty < room.h; ty++)
        for (int tx = 0; tx < room.w; tx++) {
            const size_t at = (size_t)((ty + room.top) % down * across + (tx + room.left) % across) * 2;
            const size_t tile = (size_t)((layer.map[at] | layer.map[at + 1] << 8) & 0x1FF) * 8;
            for (int part = 0; part < 4; part++) {
                const int word = layer.tiles[tile + part * 2] | layer.tiles[tile + part * 2 + 1] << 8;
                if ((word >> 13 & 1) != front)
                    continue;
                const uint8_t *chars = &from.vram[(size_t)(word & 0x3FF) * 32];
                const uint32_t *color = &from.color[(word >> 10 & 7) * 16];
                uint32_t *to = &(*out)[(size_t)(ty * TILE + (part >> 1) * 8) * room.w * TILE + tx * TILE + (part & 1) * 8];
                for (int y = 0; y < 8; y++, to += room.w * TILE) {
                    const uint8_t *row = chars + 2 * (word & 0x8000 ? 7 - y : y);
                    for (int x = 0; x < 8; x++) {
                        const int bit = word & 0x4000 ? x : 7 - x;
                        const int c = (row[0] >> bit & 1) | (row[1] >> bit & 1) << 1 | (row[16] >> bit & 1) << 2 |
                                      (row[17] >> bit & 1) << 3;
                        if (c)
                            to[x] = (color[c] & 0xFFFFFFu) | mark << 24;
                    }
                }
            }
        }
}

} // namespace

std::vector<TerraRoomPlot> TerraRoomPlots(int map)
{
    std::vector<TerraRoomPlot> out;
    for (const House &h : Houses(map))
        if (h.tile < 0 && !TerraFlag(h.flag))
            out.push_back({h.flag, h.x, h.y, h.w, h.h});
    return out;
}

/* For terra_cliff.c. */
extern "C" bool TerraRoomChar(int map, int n, uint8_t *out)
{
    static Loaded from;
    static int loaded = -1;
    if (loaded != map) {
        from = Loaded();
        loaded = Load(map, &from) ? map : -1;
    }
    const size_t at = (size_t)n * 32;
    if (loaded != map || at + 32 > from.vram.size())
        return false;
    std::copy_n(from.vram.begin() + (std::ptrdiff_t)at, 32, out);
    return true;
}

bool TerraRoomDraw(int map, bool all, TerraRoom *out)
{
    Loaded from;
    if (!Load(map, &from))
        return false;
    Build(map, &from);
    const Layer &main = from.layer[from.layer[0].w ? 0 : 1];
    out->w = main.w * PAGE;
    out->h = main.h * PAGE;
    const int x = B(kShown + 2 * (uint32_t)map), y = B(kShown + 2 * (uint32_t)map + 1);
    out->left = out->top = 0;
    if (!all && x != 0xFF && (x & 15) * PAGE < out->w && (y & 15) * PAGE < out->h) {
        out->left = (x & 15) * PAGE;
        out->top = (y & 15) * PAGE;
        out->w = std::min(std::max(x >> 4, 1) * PAGE, out->w - out->left);
        out->h = std::min(std::max(y >> 4, 1) * PAGE, out->h - out->top);
    }
    const Screen screen = ScreenOf(map);
    const size_t size = (size_t)out->w * out->h * TILE * TILE;
    enum { BACKDROP = 5 };
    std::vector<uint32_t> below(size, 0);
    out->px.assign(size, (uint32_t)BACKDROP << 24);
    for (int front = 0; front < 2; front++)
        for (int k = 1; k >= 0; k--) {
            const Layer &layer = from.layer[screen.swap ? 1 - k : k];
            if (screen.main >> k & 1)
                Draw(from, layer, front, (uint32_t)k, *out, &out->px);
            if (screen.sub >> k & 1)
                Draw(from, layer, front, 0xFF, *out, &below);
        }
    out->bare = out->px;
    /* Light is added as in the game. Shadow is left out: this is a map. */
    for (size_t i = 0; i < size; i++) {
        uint32_t &c = out->px[i];
        if (below[i] && !(screen.math & 0x80) && screen.math >> (c >> 24) & 1) {
            uint32_t sum = 0;
            for (int shift = 0; shift < 24; shift += 8) {
                const uint32_t v = (c >> shift & 255) + (below[i] >> shift & 255);
                sum |= std::min(screen.math & 0x40 ? v / 2 : v, 255u) << shift;
            }
            c = sum;
        }
        c |= 0xFF000000u;
    }
    return true;
}
