// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): the game's own font
// and menu art and the level's sky, read from the running game for the page.

// ---------------------------------------------------------------------------------------------
// The drawn page (OpenRAC 1.41 and newer): Options > Dead Aim opens one page with tabs (L1 / R1),
// drawn by the mod over the game's own page (on_overlay_phases, OPENRAC_OVERLAY_MENU) with the
// game's own font and menu art, after Up Your Arsenal's and Deadlocked's controls pages: a picture of
// what the tab sets, its settings, what the one under the cursor does, the buttons. The game's page
// under it keeps the cursor and the values (its rows are the tab's); the mod draws over all of it.
// Where it can't be drawn in full, the text pages ("The text pages", above).
// ---------------------------------------------------------------------------------------------

// ---------------------------------------------------------------------------------------------
// The game's own font (OpenRAC 1.41 and newer, which draws pictures of a mod's in its overlay).
// Going Commando keeps its three fonts as effect textures 1 to 3 (256 x 128, 8 bits a texel, one
// palette of 256 colors in the GS's CSM1 order, 0x80 full) in its effect bank in main memory,
// uploaded to the GS when each is first used (GetEffectTextureDescriptor, 0x0027C878: its table of
// 16 bytes a texture, +8 the texels' and +0xA the palette's offset in the bank in 16-byte units,
// +0xC and +0xE the width's and height's log2; the bank's address in a word), and each font's
// glyphs in a table of 4 bytes a character (u, v, top, advance) that FontPrintScaled (0x0027F640)
// draws 16 x 16 texels a glyph from. The mod reads them from the running game, so it ships none of
// the game's pictures, and draws its menu's text with them; anything unexpected and the port's own
// font stays.
// ---------------------------------------------------------------------------------------------
constexpr ByDisc kFxTable = {0x001B9740, 0x001B96C0, 0x001B9740};
constexpr ByDisc kFxBank = {0x001B1604, 0x001B1584, 0x001B1604};
constexpr ByDisc kGlyphTables[3] = {{0x00263B50, 0x00263B10, 0x002638D0}, {0x00263EF0, 0x00263EB0, 0x00263C70},
                                    {0x00264290, 0x00264250, 0x00264010}};
constexpr int kGlyphCount = 232;  // each table's characters (0x3A0 bytes)
// The texels a capital letter covers in its 16-texel cell, top and height: the large font, the
// small, the bold (A and H, in their tables).
constexpr float kCapTop[3] = {2, 3, 1}, kCapHeight[3] = {12, 10, 14};

struct GameFont {
    bool ok = false;
    int image[3] = {0, 0, 0};
    int l3 = 0;  // an L3 icon in the game's own look: its L2 icon (0x16) with the 2 turned into a 3
    std::uint8_t glyph[3][kGlyphCount][4] = {};
    // The button icons as pictures of their own (button_pictures), the sheet's neighbors not in them.
    int icon[10] = {};         // the game's, 0x10 to 0x19
    int disc = 0, plate = 0;   // its face button without a symbol, its shoulder button without a name
    float disc_x = 0, disc_y = 0;  // the disc's middle in its cell (texels)
    int letter[4] = {};        // A, B, X, Y: white, to be tinted
    // Where each ASCII character's ink is in its 16 x 16 texels: left, right, top, bottom (ends past it).
    std::uint8_t ink[3][128][4] = {};
    // The sides of each character's 16 x 16 texels with nothing on them (1 left, 2 right, 4 top, 8 bottom):
    // drawn half a texel in there, so the smoothing has none of the sheet's neighbor in it.
    std::uint8_t bare[3][kGlyphCount] = {};
};
GameFont g_font;

// An icon's picture: its cell and a texel of nothing all round, so its edges blend into nothing.
constexpr int kIconW = 25, kIconH = 16, kIconPad = 1;
// The plate's texels in its cell: from, to, and the width of its side borders.
constexpr int kPlateX0 = 3, kPlateX1 = 25, kPlateSide = 2;

// The game's menu art besides its font, read the same way (OpenRAC 1.41 and newer):
// - Its 2D models: the frames, plates, bars and arrows its pause pages are drawn with
//   (DrawNativeQuads, 0x00300AA8), in a table of the front end's resident data (+0x8710: a count at
//   +0x18, then an id and an address a model; table_find_by_id, 0x00336D50). A model: s16 vertices,
//   quads, bones, textures; +0x10 its vertices, +0x14 its quads, +0x24 packed. A packed vertex is a
//   word: x in bits 0 to 13 (times 4), y in bits 12 to 27 (up), a bone in the top 4 (none: -1); a quad
//   is four vertex indices, drawn as a strip (0, 1, 3, 2), or a texture's switch (bytes 1 to 3 0xFF).
//   Each is drawn in one color, as the game does (the element's color); a page is several of them.
// - Its HUD pictures (GetIconFrame, 0x0028E588): sheets by key in an element table (8 bytes: key,
//   frames, first texture; 0xFFFF ends it), a pair table (s16 palette, s16 image a texture) and the
//   images' and palettes' entries (8 bytes: the data's address, the top bit while not loaded; +6, +7
//   the log2 of the width and height), 8 bits a texel and 256 colors as the fonts'.
// Only models with no bones or textures are taken; anything unexpected and the text pages are shown
// instead.
constexpr ByDisc kResidentBase = {0x001A8CFC, 0x001A8D04, 0x001A8DAC};
constexpr gaddr kModelTable = 0x8710;
constexpr ByDisc kHudTables = {0x001B188C, 0x001B180C, 0x001B188C};  // elements, pairs, images, palettes

struct GameShape {
    std::vector<std::array<float, 8>> quads;  // corners: top left, top right, bottom left, bottom right; 0 to 1, y down
    float aspect = 0;                          // its width to its height; 0 for none
};
struct GameArt {
    bool ok = false;
    int white = 0, grid = 0;
    int ring = 0, disc = 0, capsule = 0;  // the mod's own marks for its little scene: a ring, a soft disc, a capsule
    int hoop = 0;                         // and a thin ring, for a large circle
    int dot = 0;                          // and a hard-edged disc (the figures' joints)
    int header = 0, header_w = 0, header_h = 0;  // the page's title: our emblem and wordmark (header_art.hpp)
    // Its emblem's crosshair and visor (the V), each a glow and the part itself, on canvases
    // kHeaderGlowPad wider all round than the emblem (at the header's left), to animate over it.
    int glow_cross = 0, glow_visor = 0, part_cross = 0, part_visor = 0, glow_w = 0, glow_h = 0;
    int streak = 0;            // a soft level bar: the header laser's tail, the opening's edges, the glint
    int letters = 0, scan = 0;  // the wordmark's letters, and its scan line, on header-size canvases
    int sky = 0, sky_level = -2;          // the level's own sky (its 360-degree picture in the player's data), and which
    std::uint32_t horizon = 0x2A3E58FFu;  // its color along the horizon (the floor fades into it)
    std::vector<GameShape> shapes;  // by the model's id
    // The HUD markers' reticles: effect textures 31 to 39 (docs/notes/rac2-weapon-reticles.md), for
    // the Crosshair preview; 0 where not read.
    int reticle[9] = {};
};
GameArt g_art;


// The button icons from the game's font sheet (its large face, 256 x 128): each alone, then the bare
// disc and plate a lettered controller's are made of, and the letters.
void button_pictures(const openrac::Mod& mod, GameFont& font, const std::vector<std::uint8_t>& sheet) {
    using Cell = std::array<std::array<float, 4>, kIconW * kIconH>;
    Cell cells[10];
    for (int i = 0; i < 10; ++i) {
        const int u = font.glyph[0][0x10 + i][0], v = font.glyph[0][0x10 + i][1];
        // What of the cell is the icon's: a face button's disc, a shoulder's plate, a stick.
        const bool face = i < 4, plate = i >= 4 && i < 8;
        const int x0 = face ? 1 : plate ? kPlateX0 : 0, x1 = face ? 19 : plate ? kPlateX1 : 16;
        const int y0 = plate ? 2 : 0, y1 = plate ? 15 : 16;
        for (int y = 0; y < kIconH; ++y)
            for (int x = 0; x < kIconW; ++x) {
                const bool in = x >= x0 && x < x1 && y >= y0 && y < y1 && u + x < 256 && v + y < 128;
                for (int k = 0; k < 4; ++k) {
                    const int at = 4 * ((v + y) * 256 + u + std::min(x, 255 - u)) + k;
                    cells[i][y * kIconW + x][k] = in ? sheet[at] : 0.0f;
                }
            }
    }
    const auto picture = [&mod](const Cell& cell) {
        constexpr int w = kIconW + 2 * kIconPad, h = kIconH + 2 * kIconPad;
        std::vector<std::uint8_t> px(w * h * 4);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                const int cx = std::clamp(x - kIconPad, 0, kIconW - 1), cy = std::clamp(y - kIconPad, 0, kIconH - 1);
                const bool in = cx == x - kIconPad && cy == y - kIconPad;
                for (int k = 0; k < 4; ++k) px[4 * (y * w + x) + k] = k == 3 && !in ? 0 : static_cast<std::uint8_t>(cell[cy * kIconW + cx][k]);
            }
        return mod.overlay_image_create(w, h, px.data(), true);
    };
    for (int i = 0; i < 10; ++i) font.icon[i] = picture(cells[i]);
    // The disc: where the four symbols are, the grayest and darkest of the four; the few texels
    // in all of them (their lower corners) by the disc's own shading, below.
    Cell disc = cells[0];
    const auto symbol = [](const std::array<float, 4>& c) {
        return 4 * (std::max({c[0], c[1], c[2]}) - std::min({c[0], c[1], c[2]})) + c[0] + c[1] + c[2];
    };
    float sum = 0, sx = 0, sy = 0;
    for (int y = 0; y < kIconH; ++y)
        for (int x = 0; x < kIconW; ++x) {
            auto& out = disc[y * kIconW + x];
            if (std::hypot(x - 9.5f, y - 8.0f) < 7.0f) {
                for (int i = 1; i < 4; ++i) {
                    const auto& c = cells[i][y * kIconW + x];
                    if (symbol(c) < symbol(out)) out = c;
                }
            }
            sum += out[3], sx += out[3] * (x + 0.5f), sy += out[3] * (y + 0.5f);
        }
    if (sum > 0) font.disc_x = sx / sum, font.disc_y = sy / sum;
    // Its shading over the symbols' place: a + b x + c y + d r^2, fitted to its brightness (least
    // squares), the texels far off it left out and fitted again; those are then the shading's.
    {
        const auto inside = [](int x, int y) { return std::hypot(x - 9.5f, y - 8.0f) < 7.0f; };
        const auto terms = [](int x, int y) {
            const float u = (x - 9.5f) / 7, v = (y - 8.0f) / 7;
            return std::array<float, 4>{1, u, v, u * u + v * v};
        };
        const auto light = [&disc](int x, int y) {
            const auto& c = disc[y * kIconW + x];
            return (c[0] + c[1] + c[2]) / 3;
        };
        std::array<float, 4> fit{};
        const auto shade = [&](int x, int y) {
            const auto t = terms(x, y);
            return fit[0] * t[0] + fit[1] * t[1] + fit[2] * t[2] + fit[3] * t[3];
        };
        for (int round = 0; round < 5; ++round) {
            const float far = round == 1 ? 40.0f : round == 2 ? 25.0f : 14.0f;
            float m[4][5] = {};
            for (int y = 0; y < kIconH; ++y)
                for (int x = 2; x < 18; ++x) {
                    if (!inside(x, y) || (round > 0 && std::fabs(light(x, y) - shade(x, y)) > far)) continue;
                    const auto t = terms(x, y);
                    for (int a = 0; a < 4; ++a) {
                        for (int b = 0; b < 4; ++b) m[a][b] += t[a] * t[b];
                        m[a][4] += t[a] * light(x, y);
                    }
                }
            bool good = true;
            for (int a = 0; a < 4 && good; ++a) {
                if (std::fabs(m[a][a]) < 1e-4f) good = false;
                for (int b = 0; b < 4 && good; ++b) {
                    if (b == a) continue;
                    const float k = m[b][a] / m[a][a];
                    for (int c = a; c < 5; ++c) m[b][c] -= k * m[a][c];
                }
            }
            if (!good) break;
            for (int a = 0; a < 4; ++a) fit[a] = m[a][4] / m[a][a];
        }
        for (int y = 0; y < kIconH; ++y)
            for (int x = 2; x < 18; ++x) {
                if (!inside(x, y) || std::fabs(light(x, y) - shade(x, y)) <= 14.0f) continue;
                auto& c = disc[y * kIconW + x];
                c[0] = c[1] = c[2] = std::clamp(shade(x, y), 0.0f, 255.0f);
            }
    }
    font.disc = picture(disc);
    // The plate: L1's, its name's texels shaded on from the columns beside it.
    Cell plate = cells[4];
    constexpr int from = kPlateX0 + 1, to = kPlateX1 - 3;
    for (int y = 4; y < 13; ++y)
        for (int x = from; x <= to; ++x)
            for (int k = 0; k < 4; ++k) {
                const float t = static_cast<float>(x - from) / (to - from);
                plate[y * kIconW + x][k] = cells[4][y * kIconW + from][k] * (1 - t) + cells[4][y * kIconW + to][k] * t;
            }
    font.plate = picture(plate);
    // The letters, drawn by their strokes: middle at 0, from -1 (top) to 1.
    struct Stroke {
        float x0, y0, x1, y1;
    };
    const auto near_line = [](float x, float y, const Stroke& l) {
        const float dx = l.x1 - l.x0, dy = l.y1 - l.y0;
        const float t = std::clamp(((x - l.x0) * dx + (y - l.y0) * dy) / (dx * dx + dy * dy), 0.0f, 1.0f);
        return std::hypot(x - l.x0 - t * dx, y - l.y0 - t * dy);
    };
    // Half a B's bowl: a level line out, a half circle, the line back (about y = c, r high).
    const auto near_bowl = [&near_line](float x, float y, float left, float turn, float c, float r) {
        const float lines = std::fmin(near_line(x, y, {left, c - r, turn, c - r}), near_line(x, y, {left, c + r, turn, c + r}));
        return x > turn ? std::fmin(lines, std::fabs(std::hypot(x - turn, y - c) - r)) : lines;
    };
    constexpr int size = 96;
    constexpr float thick = 0.2f, reach = 1.25f;  // a stroke's half width; the picture's half side
    for (int i = 0; i < 4; ++i) {
        std::vector<std::uint8_t> px(size * size * 4, 255);
        for (int py = 0; py < size; ++py)
            for (int pxx = 0; pxx < size; ++pxx) {
                const float x = ((pxx + 0.5f) / size * 2 - 1) * reach, y = ((py + 0.5f) / size * 2 - 1) * reach;
                constexpr float e = 1.0f - thick;  // (the strokes' middles: the ink ends at 1)
                float d = 9;
                if (i == 0) {
                    d = std::min({near_line(x, y, {0, -e, -0.68f, e}), near_line(x, y, {0, -e, 0.68f, e}), near_line(x, y, {-0.42f, 0.32f, 0.42f, 0.32f})});
                } else if (i == 1) {
                    d = std::min({near_line(x, y, {-0.52f, -e, -0.52f, e}), near_bowl(x, y, -0.52f, 0.1f, -0.425f, 0.405f), near_bowl(x, y, -0.52f, 0.14f, 0.405f, 0.425f)});
                } else if (i == 2) {
                    d = std::min(near_line(x, y, {-0.62f, -e, 0.62f, e}), near_line(x, y, {0.62f, -e, -0.62f, e}));
                } else {
                    d = std::min({near_line(x, y, {-0.64f, -e, 0, 0.05f}), near_line(x, y, {0.64f, -e, 0, 0.05f}), near_line(x, y, {0, 0.05f, 0, e})});
                }
                px[4 * (py * size + pxx) + 3] = static_cast<std::uint8_t>(std::clamp((thick - d) * size / (2 * reach) + 0.5f, 0.0f, 1.0f) * 255);
            }
        font.letter[i] = mod.overlay_image_create(size, size, px.data(), true);
    }
}

// An 8-bit picture and its palette (the GS's CSM1 order, 0x80 full) as an overlay picture.
// An effect texture entry's layout (game_font_tick): its log2 sizes as bytes (v2.00's) or s16s.
bool g_fx_bytes = false;
int fx_size_log2(const openrac::Memory& memory, gaddr entry, bool height) {
    if (g_fx_bytes) return memory.read<std::uint8_t>(entry + (height ? 0xD : 0xC));
    return memory.read<std::uint16_t>(entry + (height ? 0xE : 0xC));
}

int picture_8bit(const openrac::Mod& mod, const openrac::Memory& memory, gaddr texels, gaddr palette, int w, int h) {
    std::uint8_t color[256][4];
    for (int i = 0; i < 256; ++i) {
        const int j = (i & 0xE7) | ((i & 0x08) << 1) | ((i & 0x10) >> 1);
        for (int k = 0; k < 4; ++k)
            color[i][k] = static_cast<std::uint8_t>(std::min(255, memory.read<std::uint8_t>(palette + static_cast<gaddr>(4 * j + k)) * 2));
    }
    std::vector<std::uint8_t> rgba(static_cast<std::size_t>(w) * h * 4);
    for (int t = 0; t < w * h; ++t) std::memcpy(&rgba[4 * static_cast<std::size_t>(t)], color[memory.read<std::uint8_t>(texels + static_cast<gaddr>(t))], 4);
    return mod.overlay_image_create(w, h, rgba.data(), true);
}

// HUD sheet `key`'s frame as an overlay picture; 0 when it is not loaded.
int hud_picture(const openrac::Mod& mod, const openrac::Memory& memory, std::uint16_t key, int frame) {
    const gaddr tables = boot_global(mod, kHudTables);
    const gaddr elements = memory.read<std::uint32_t>(tables), pairs = memory.read<std::uint32_t>(tables + 4);
    const gaddr images = memory.read<std::uint32_t>(tables + 8), palettes = memory.read<std::uint32_t>(tables + 12);
    if (!in_ram(elements) || !in_ram(pairs) || !in_ram(images) || !in_ram(palettes)) return 0;
    for (int row = 0; row < 1024; ++row) {
        const gaddr e = elements + static_cast<gaddr>(8 * row);
        const std::uint16_t k = memory.read<std::uint16_t>(e);
        if (k == 0xFFFF) return 0;
        if (k != key) continue;
        if (frame >= memory.read<std::uint16_t>(e + 2)) return 0;
        const gaddr t = static_cast<gaddr>(memory.read<std::uint16_t>(e + 4) + frame);
        const int pal = memory.read<std::int16_t>(pairs + 4 * t), img = memory.read<std::int16_t>(pairs + 4 * t + 2);
        if (pal < 0 || img < 0) return 0;
        const std::uint32_t pdata = memory.read<std::uint32_t>(palettes + static_cast<gaddr>(8 * pal));
        const gaddr ie = images + static_cast<gaddr>(8 * img);
        const std::uint32_t idata = memory.read<std::uint32_t>(ie);
        const int wl = memory.read<std::uint8_t>(ie + 6), hl = memory.read<std::uint8_t>(ie + 7);
        if (((pdata | idata) & 0x80000000u) || !in_ram(pdata) || !in_ram(idata) || wl < 2 || wl > 9 || hl < 2 || hl > 9) return 0;
        return picture_8bit(mod, memory, idata, pdata, 1 << wl, 1 << hl);
    }
    return 0;
}

// The game's 2D models (as above): how many were taken.
int read_shapes(const openrac::Mod& mod, const openrac::Memory& memory, std::vector<GameShape>& out) {
    const gaddr base = memory.read<std::uint32_t>(boot_global(mod, kResidentBase));
    if (!in_ram(base)) return 0;
    const gaddr table = base + kModelTable;
    const int count = memory.read<std::int32_t>(table + 0x18);
    if (count < 50 || count > 1000) return 0;
    out.assign(256, GameShape{});
    int taken = 0;
    for (int i = 0; i < count; ++i) {
        const std::uint32_t id = memory.read<std::uint32_t>(table + static_cast<gaddr>(0x1C + 8 * i));
        const gaddr m = memory.read<std::uint32_t>(table + static_cast<gaddr>(0x20 + 8 * i));
        if (id >= out.size() || !in_ram(m)) continue;
        const int verts = memory.read<std::int16_t>(m), quads = memory.read<std::int16_t>(m + 2);
        const gaddr vtx = memory.read<std::uint32_t>(m + 0x10), qd = memory.read<std::uint32_t>(m + 0x14);
        if (verts < 3 || verts > 512 || quads < 1 || quads > 512 || memory.read<std::int16_t>(m + 4) != 0
            || memory.read<std::int16_t>(m + 6) != 0 || memory.read<std::int32_t>(m + 0x24) == 0 || !in_ram(vtx) || !in_ram(qd))
            continue;
        std::vector<float> px(static_cast<std::size_t>(verts)), py(static_cast<std::size_t>(verts));
        float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
        for (int v = 0; v < verts; ++v) {
            const std::uint32_t w = memory.read<std::uint32_t>(vtx + static_cast<gaddr>(4 * v));
            px[v] = static_cast<float>(static_cast<std::int32_t>(w << 18) >> 18) * 4.0f;
            py[v] = -static_cast<float>(static_cast<std::int32_t>(w << 4) >> 16);
            x0 = std::fmin(x0, px[v]), x1 = std::fmax(x1, px[v]), y0 = std::fmin(y0, py[v]), y1 = std::fmax(y1, py[v]);
        }
        if (x1 - x0 < 1 || y1 - y0 < 1) continue;
        GameShape shape;
        shape.aspect = (x1 - x0) / (y1 - y0);
        gaddr at = qd;
        for (int q = 0, guard = 0; q < quads && guard < 2048; ++guard, at += 4) {
            std::uint8_t b[4];
            for (int k = 0; k < 4; ++k) b[k] = memory.read<std::uint8_t>(at + static_cast<gaddr>(k));
            if (b[1] == 0xFF && b[2] == 0xFF && b[3] == 0xFF) continue;  // a texture's switch
            ++q;
            const int corner[4] = {b[0], b[1], b[3], b[2]};  // the strip's order, as image_quad takes its corners
            std::array<float, 8> c{};
            bool good = true;
            for (int k = 0; k < 4; ++k) {
                if (corner[k] >= verts) {
                    good = false;
                    break;
                }
                c[2 * k] = (px[corner[k]] - x0) / (x1 - x0);
                c[2 * k + 1] = (py[corner[k]] - y0) / (y1 - y0);
            }
            if (good) shape.quads.push_back(c);
        }
        if (shape.quads.empty()) continue;
        out[id] = std::move(shape);
        ++taken;
    }
    return taken;
}

// Reads the fonts from the game once, in a level (its effect bank loaded): each texture checked to
// be the 256 x 128 the fonts are, their glyphs' letters to have widths.
// The level's sky as the player's own data has it (<data>/port/<version>/level_NN/sky.png: its
// 360-degree picture, which the port's level extraction makes from their disc), for the Camera tab's
// little scene; read when a level starts, halved to 1024 x 512.
void load_level_sky(const openrac::Mod& mod, int level) {
    if (g_art.sky != 0) mod.overlay_image_destroy(g_art.sky);
    g_art.sky = 0;
    g_art.sky_level = level;
    char tail[64];
    std::snprintf(tail, sizeof tail, "port/%s/level_%02d/sky.png", std::string(mod.version()).c_str(), level);
    // The data folder: the one the mods' folder is in (<data>/plugins), else the folder the game
    // runs in (the port's own runs start there).
    std::string data = mod.plugins_folder();
    const auto cut = data.find_last_of("/\\");
    data = cut == std::string::npos ? std::string() : data.substr(0, cut + 1);
    std::ifstream in(data + tail, std::ios::binary);
    if (!in) in.open(tail, std::ios::binary);
    if (!in) return;
    const std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    int w = 0, h = 0, n = 0;
    unsigned char* rgba = stbi_load_from_memory(bytes.data(), static_cast<int>(bytes.size()), &w, &h, &n, 4);
    if (rgba == nullptr) return;
    const int hw = std::max(1, w / 2), hh = std::max(1, h / 2);
    std::vector<std::uint8_t> half(static_cast<std::size_t>(hw) * hh * 4);
    for (int y = 0; y < hh; ++y)
        for (int x = 0; x < hw; ++x)
            for (int k = 0; k < 4; ++k) {
                const auto at = [&](int xx, int yy) { return rgba[4 * (static_cast<std::size_t>(std::min(yy, h - 1)) * w + std::min(xx, w - 1)) + k]; };
                half[4 * (static_cast<std::size_t>(y) * hw + x) + k] =
                    static_cast<std::uint8_t>((at(2 * x, 2 * y) + at(2 * x + 1, 2 * y) + at(2 * x, 2 * y + 1) + at(2 * x + 1, 2 * y + 1)) / 4);
            }
    stbi_image_free(rgba);
    // Its horizon's color: the band just under the middle, averaged.
    std::uint64_t sum[3] = {0, 0, 0};
    std::uint64_t count = 0;
    for (int y = hh / 2; y < hh / 2 + std::max(1, hh / 32); ++y)
        for (int x = 0; x < hw; ++x, ++count)
            for (int k = 0; k < 3; ++k) sum[k] += half[4 * (static_cast<std::size_t>(y) * hw + x) + k];
    if (count) g_art.horizon = static_cast<std::uint32_t>(sum[0] / count) << 24 | static_cast<std::uint32_t>(sum[1] / count) << 16 |
                               static_cast<std::uint32_t>(sum[2] / count) << 8 | 0xFFu;
    g_art.sky = mod.overlay_image_create(hw, hh, half.data(), true);
}

void game_font_tick(const openrac::Mod& mod, const openrac::Memory& memory) {
    static bool given_up = false;
    if (g_art.ok) {
        const auto status = mod.play_status();
        if (status.phase == OPENRAC_PLAY_PLAYING && !raw_level(status.level) && status.level != g_art.sky_level) load_level_sky(mod, status.level);
    }
    if (g_font.ok || given_up) return;
    if (!mod.has_overlay_images()) {
        given_up = true;
        mod.info("the game's font: OpenRAC's mod interface 1." + std::to_string(mod.api().api_minor)
                 + " draws no pictures of a mod's (1.41 does): the settings are text pages");
        return;
    }
    const gaddr table = boot_global(mod, kFxTable);
    const gaddr bank = memory.read<std::uint32_t>(boot_global(mod, kFxBank));
    if (bank < 0x100000u || bank > 0x1F00000u) return;  // no level's yet
    std::uint16_t palette_at = 0;
    // An entry's log2 sizes: two s16s on v1.01 (+0xC, +0xE), two bytes on v2.00 (+0xC, +0xD; +0xE its
    // format): whichever reads the large font's 256 x 128 (8, 7) in entry 1.
    g_fx_bytes = memory.read<std::uint16_t>(table + 16 + 0xC) != 8 && memory.read<std::uint8_t>(table + 16 + 0xC) == 8;
    for (int f = 0; f < 3; ++f) {
        const gaddr e = table + static_cast<gaddr>(16 * (f + 1));
        const int wl = fx_size_log2(memory, e, false), hl = fx_size_log2(memory, e, true);
        if (wl != 8 || hl != 7) return;
        const std::uint16_t pal = memory.read<std::uint16_t>(e + 0xA);
        if (f > 0 && pal != palette_at) return;
        palette_at = pal;
    }
    std::uint8_t color[256][4];
    for (int i = 0; i < 256; ++i) {
        const int j = (i & 0xE7) | ((i & 0x08) << 1) | ((i & 0x10) >> 1);  // CSM1
        const gaddr at = bank + palette_at * 16u + static_cast<gaddr>(4 * j);
        for (int k = 0; k < 4; ++k) color[i][k] = static_cast<std::uint8_t>(std::min(255, memory.read<std::uint8_t>(at + k) * 2));
    }
    GameFont font;
    for (int f = 0; f < 3; ++f) {
        const gaddr glyphs = boot_global(mod, kGlyphTables[f]);
        for (int c = 0; c < kGlyphCount; ++c)
            for (int k = 0; k < 4; ++k) font.glyph[f][c][k] = memory.read<std::uint8_t>(glyphs + static_cast<gaddr>(4 * c + k));
        if (font.glyph[f]['A'][3] == 0 || font.glyph[f]['A'][3] > 24 || font.glyph[f][' '][3] == 0) {
            given_up = true;  // not the tables expected: this disc's are elsewhere
            mod.warn("the game's font: its glyph tables are not where expected: the settings are text pages");
            return;
        }
    }
    std::vector<std::uint8_t> rgba(256 * 128 * 4);
    for (int f = 0; f < 3; ++f) {
        const gaddr texels = bank + memory.read<std::uint16_t>(table + static_cast<gaddr>(16 * (f + 1) + 8)) * 16u;
        for (int t = 0; t < 256 * 128; ++t) std::memcpy(&rgba[4 * t], color[memory.read<std::uint8_t>(texels + static_cast<gaddr>(t))], 4);
        font.image[f] = mod.overlay_image_create(256, 128, rgba.data(), true);
        if (font.image[f] == 0) {
            given_up = true;
            return;
        }
        for (int c = 0x21; c < 128; ++c) {
            const int u = font.glyph[f][c][0], v = font.glyph[f][c][1];
            int x0 = 16, x1 = 0, y0 = 16, y1 = 0;
            for (int y = 0; y < 16 && v + y < 128; ++y)
                for (int x = 0; x < std::min<int>(16, font.glyph[f][c][3] + 1) && u + x < 256; ++x)
                    if (rgba[4 * ((v + y) * 256 + u + x) + 3] > 100) x0 = std::min(x0, x), x1 = std::max(x1, x + 1), y0 = std::min(y0, y), y1 = std::max(y1, y + 1);
            const std::uint8_t box[4] = {static_cast<std::uint8_t>(x0), static_cast<std::uint8_t>(x1), static_cast<std::uint8_t>(y0), static_cast<std::uint8_t>(y1)};
            if (x1 > x0) std::memcpy(font.ink[f][c], box, 4);
        }
        for (int c = 0x21; c < kGlyphCount; ++c) {
            const int u = font.glyph[f][c][0], v = font.glyph[f][c][1];
            const auto empty = [&](int x0, int y0, int dx, int dy) {
                for (int i = 0; i < 16; ++i) {
                    const int x = u + x0 + dx * i, y = v + y0 + dy * i;
                    if (x < 256 && y < 128 && rgba[4 * (y * 256 + x) + 3] > 8) return false;
                }
                return true;
            };
            font.bare[f][c] = static_cast<std::uint8_t>((empty(0, 0, 0, 1) ? 1 : 0) | (empty(15, 0, 0, 1) ? 2 : 0) | (empty(0, 0, 1, 0) ? 4 : 0) | (empty(0, 15, 1, 0) ? 8 : 0));
        }
        if (f == 0) {
            button_pictures(mod, font, rgba);
            // The game draws no L3; its L2 icon (24 x 16 texels: a plate, an L, a 2) gives one: the
            // 2's lower half (under its middle bar) mirrored across the digit makes a 3.
            const int u = font.glyph[0][0x16][0], v = font.glyph[0][0x16][1];
            std::vector<std::uint8_t> cell(24 * 16 * 4);
            for (int y = 0; y < 16; ++y)
                for (int x = 0; x < 24; ++x)
                    std::memcpy(&cell[4 * (y * 24 + x)], &rgba[4 * ((v + y) * 256 + u + x)], 4);
            const auto bright = [&](int x, int y) { return cell[4 * (y * 24 + x)] > 220 && cell[4 * (y * 24 + x) + 3] > 200; };
            int x0 = 24, x1 = -1, y0 = 16, y1 = -1;
            for (int y = 3; y < 14; ++y)
                for (int x = 13; x < 22; ++x)  // past the L (its foot reaches column 12), short of the plate's edge
                    if (bright(x, y)) x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y);
            if (x1 > x0 && y1 > y0) {
                std::vector<std::uint8_t> out = cell;
                for (int y = (y0 + y1) / 2 + 1; y <= y1; ++y)
                    for (int x = x0; x <= x1; ++x)
                        std::memcpy(&out[4 * (y * 24 + x)], &cell[4 * (y * 24 + x1 - (x - x0))], 4);
                font.l3 = mod.overlay_image_create(24, 16, out.data(), true);
            }
        }
    }
    g_font = font;
    g_font.ok = true;
    // Its menu art: the 2D models, a white picture for them, the blueprint grid and the dark inset.
    GameArt art;
    const std::uint8_t white[4 * 4 * 4] = {255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
                                           255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
                                           255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
                                           255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255};
    art.white = mod.overlay_image_create(4, 4, white, false);
    // The mod's own marks for the little scene the Camera tab's previews play in.
    const auto make = [&](int w, int h, auto alpha) {
        std::vector<std::uint8_t> px(static_cast<std::size_t>(w) * h * 4);
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                std::uint8_t* q = &px[4 * static_cast<std::size_t>(y * w + x)];
                const float a = alpha((x + 0.5f) / w, (y + 0.5f) / h);
                q[0] = q[1] = q[2] = 255;
                q[3] = static_cast<std::uint8_t>(std::clamp(a, 0.0f, 1.0f) * 255);
            }
        }
        return mod.overlay_image_create(w, h, px.data(), true);
    };
    art.ring = make(64, 64, [](float u, float v) {
        const float d = std::hypot(u - 0.5f, v - 0.5f) * 2;
        return std::clamp((1 - d) * 32, 0.0f, 1.0f) * std::clamp((d - 0.84f) * 32, 0.0f, 1.0f);
    });
    {
        int w = 0, h = 0, n = 0;
        unsigned char* rgba = stbi_load_from_memory(kHeaderPng, static_cast<int>(sizeof kHeaderPng), &w, &h, &n, 4);
        if (rgba != nullptr) {
            art.header = mod.overlay_image_create(w, h, rgba, true);
            art.header_w = w, art.header_h = h;
            stbi_image_free(rgba);
        }
        const auto load = [&mod, &art](const unsigned char* png, int size) {
            int w = 0, h = 0, n = 0;
            unsigned char* px = stbi_load_from_memory(png, size, &w, &h, &n, 4);
            if (px == nullptr) return 0;
            const int image = mod.overlay_image_create(w, h, px, true);
            art.glow_w = w, art.glow_h = h;
            stbi_image_free(px);
            return image;
        };
        art.glow_cross = load(kHeaderGlowCrosshairPng, static_cast<int>(sizeof kHeaderGlowCrosshairPng));
        art.glow_visor = load(kHeaderGlowVisorPng, static_cast<int>(sizeof kHeaderGlowVisorPng));
        art.part_cross = load(kHeaderCrosshairPng, static_cast<int>(sizeof kHeaderCrosshairPng));
        art.part_visor = load(kHeaderVisorPng, static_cast<int>(sizeof kHeaderVisorPng));
        int sw = art.glow_w, sh = art.glow_h;  // (load keeps the glow's size: the header-size ones after)
        art.letters = load(kHeaderLettersPng, static_cast<int>(sizeof kHeaderLettersPng));
        art.scan = load(kHeaderScanPng, static_cast<int>(sizeof kHeaderScanPng));
        art.glow_w = sw, art.glow_h = sh;
    }
    art.streak = make(128, 32, [](float u, float v) {
        const float across = std::exp(-((v - 0.5f) / 0.2f) * ((v - 0.5f) / 0.2f));
        const float ends = std::clamp(std::fmin(u, 1.0f - u) * 4.0f, 0.0f, 1.0f);
        return across * ends;
    });
    art.hoop = make(256, 256, [](float u, float v) {
        const float d = std::hypot(u - 0.5f, v - 0.5f) * 2;
        return std::clamp((1 - d) * 128, 0.0f, 1.0f) * std::clamp((d - 0.985f) * 128, 0.0f, 1.0f);
    });
    art.dot = make(64, 64, [](float u, float v) {
        const float d = std::hypot(u - 0.5f, v - 0.5f) * 2;
        return std::clamp((1 - d) * 24, 0.0f, 1.0f);
    });
    art.disc = make(64, 64, [](float u, float v) {
        const float d = std::hypot(u - 0.5f, v - 0.5f) * 2;
        return std::clamp((1 - d) * 3, 0.0f, 1.0f);
    });
    art.capsule = make(32, 80, [](float u, float v) {
        // A rounded column, brighter at its rim and its top, fading to its foot.
        const float r = 0.5f, cx = std::fabs(u - 0.5f), cy = v < r * 0.4f ? (r * 0.4f - v) / 0.4f : 0;
        const float d = std::hypot(cx, cy * 0.4f) / r;
        const float edge = std::clamp((1 - d) * 16, 0.0f, 1.0f);
        return edge * (0.55f + 0.45f * std::clamp((d - 0.6f) * 2.5f, 0.0f, 1.0f)) * (1.0f - 0.35f * v);
    });
    const int shapes = read_shapes(mod, memory, art.shapes);
    art.grid = hud_picture(mod, memory, 0xEAA8, 0);
    for (int type = 31; type <= 39; ++type) {  // the reticles, from the same bank as the fonts
        const gaddr e = table + static_cast<gaddr>(16 * type);
        const int wl = fx_size_log2(memory, e, false), hl = fx_size_log2(memory, e, true);
        if (wl != 6 || hl != 6) continue;  // each 64 x 64
        art.reticle[type - 31] = picture_8bit(mod, memory, bank + memory.read<std::uint16_t>(e + 8) * 16u,
                                              bank + memory.read<std::uint16_t>(e + 0xA) * 16u, 64, 64);
    }
    // The models the page draws with, present and as expected.
    bool shapes_ok = art.white != 0 && shapes >= 100;
    for (int id : {74, 75, 156, 157, 189, 190, 228, 229})
        shapes_ok = shapes_ok && id < static_cast<int>(art.shapes.size()) && art.shapes[id].aspect > 0;
    art.ok = shapes_ok;
    g_art = std::move(art);
    mod.info(std::string("the game's font: read from the game for the menu; its menu art: ")
             + (g_art.ok ? std::to_string(shapes) + " models" : "not as expected: the settings are text pages"));
}
