// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): drawing the page:
// the pen, the buttons as the player's device has them, the controller.

// The picture is 512 x 448 units, stretched to the window; the overlay's text keeps its shape, so
// its width tells the stretch: a font cell is 6 by 8 pixels.
// A text (UTF-8) in the game's own codes: ASCII as it is; the PAL font's accented vowels (0x80 on:
// A a E e I i O o U u, each acute, grave, circumflex, diaeresis; drawn as the letter and its accent),
// then Ñ ñ Ç ç ß … ¡ ¿ œ (0xA8 on), as the PAL disc's own text has them. Anything else: "?".
std::string game_codes(const std::string& t) {
    bool plain = true;
    for (const unsigned char ch : t) plain = plain && ch < 0x80;
    if (plain) return t;
    static const char32_t kVowels[40] = {
        U'Á', U'À', U'Â', U'Ä', U'á', U'à', U'â', U'ä', U'É', U'È', U'Ê', U'Ë', U'é', U'è', U'ê', U'ë', U'Í', U'Ì', U'Î', U'Ï',
        U'í', U'ì', U'î', U'ï', U'Ó', U'Ò', U'Ô', U'Ö', U'ó', U'ò', U'ô', U'ö', U'Ú', U'Ù', U'Û', U'Ü', U'ú', U'ù', U'û', U'ü'};
    static const char32_t kOthers[9] = {U'Ñ', U'ñ', U'Ç', U'ç', U'ß', U'…', U'¡', U'¿', U'œ'};
    std::string out;
    for (std::size_t i = 0; i < t.size();) {
        const unsigned char b = static_cast<unsigned char>(t[i]);
        char32_t cp = b;
        int n = 1;
        if (b >= 0xF0) n = 4, cp = b & 0x07;
        else if (b >= 0xE0) n = 3, cp = b & 0x0F;
        else if (b >= 0xC0) n = 2, cp = b & 0x1F;
        for (int k = 1; k < n && i + k < t.size(); ++k) cp = (cp << 6) | (static_cast<unsigned char>(t[i + k]) & 0x3F);
        i += static_cast<std::size_t>(n);
        if (cp < 0x80) {
            out += static_cast<char>(cp);
            continue;
        }
        char code = '?';
        for (int k = 0; k < 40; ++k)
            if (kVowels[k] == cp) code = static_cast<char>(0x80 + k);
        for (int k = 0; k < 9; ++k)
            if (kOthers[k] == cp) code = static_cast<char>(0xA8 + k);
        out += code;
    }
    return out;
}

// The pixels the page is drawn on, across and down (the window's, at the render scale: the overlay
// does not say, so OpenGL's viewport as the page draws); 0 where it can't be read (Vulkan).
std::pair<float, float> drawn_pixels() {
    const openrac_api& api = s.mod->api();
    if (api.api_minor < 4 || api.graphics == nullptr) return {0.0f, 0.0f};
    const openrac_graphics* g = api.graphics();
    if (g == nullptr || g->gl_proc == nullptr) return {0.0f, 0.0f};
#if defined(_WIN32)
    using GetIntegerv = void(__stdcall*)(unsigned, int*);
#else
    using GetIntegerv = void (*)(unsigned, int*);
#endif
    const auto get = reinterpret_cast<GetIntegerv>(g->gl_proc("glGetIntegerv"));
    if (get == nullptr) return {0.0f, 0.0f};
    int v[4] = {};
    get(0x0BA2, v);  // GL_VIEWPORT
    return {static_cast<float>(std::max(0, v[2])), static_cast<float>(std::max(0, v[3]))};
}

// A thin span of the page (`lo` to `hi`, in its units, `px` pixels to one) on whole pixels, one at
// least: a line thinner than a pixel falls between two rows at some window sizes and is gone.
void on_pixels(float& lo, float& hi, float px) {
    if (px <= 0.0f) return;
    const float thick = std::fmax(1.0f, std::round((hi - lo) * px));
    const float from = std::round((lo + hi) / 2 * px - thick / 2);
    lo = from / px, hi = (from + thick) / px;
}

struct Pen {
    const openrac_overlay* o;
    float ax = 1.0f;  // horizontal units for one vertical unit of true length (round things stay round)
    bool dry = false;  // measuring only: nothing drawn
    bool game_font = false;  // the game's own font (g_font), else the port's
    bool art = false;        // the game's menu art too (g_art): the page drawn as the game's
    int face = -1;           // the game's font to use (0 large, 1 small, 2 bold); -1 by the size

    explicit Pen(const openrac_overlay* overlay) : o(overlay) {
        if (o->text_width) {
            const float w = o->text_width(o->context, 10.0f, "MMMMMMMMMM");
            if (w > 1.0f) ax = std::clamp(w / 75.0f, 0.3f, 3.0f);
        }
        game_font = g_font.ok && openrac::overlay_has_images(o);
        art = game_font && g_art.ok;
        const auto [w, h] = drawn_pixels();
        px_x = w / 512.0f, px_y = h / 448.0f;
    }
    float px_x = 0, px_y = 0;  // pixels to a unit of the page, across and down; 0 not known
    // The game's font for a text `h` tall (the port font's cell, whose capitals are 7/8 of it): the
    // small one under 9, else the large; its texels' size so that its capitals are as tall.
    int face_for(float h) const { return face >= 0 ? face : h < 9.0f ? 1 : 0; }
    static float texel_for(int face, float h) { return h * 0.875f / kCapHeight[face]; }
    // The game's 2D model `id` in the box (x, y, w, h), in colour `c` (0xRRGGBBAA): at its own
    // proportions along its short side and stretched only through its middle along the long one (the
    // part from `caps` to 1 - `caps`), so its bevels, points and corners keep their shape.
    // With `unit` (its height in true units at its own proportions) it is nine-sliced instead: its
    // outer `caps` keep that size on every side and only its middle stretches, so a frame's edges
    // are as thick on any box.
    void shape(int id, float x, float y, float w, float h, std::uint32_t c, float caps = 0.3f, bool flip_x = false,
               float unit = 0) const {
        const bool lines = id == 228 || id == 190 || id == 157;  // the frames' edges: thin, kept whole on the pixels
        if (dry || !art || id < 0 || id >= static_cast<int>(g_art.shapes.size()) || g_art.shapes[id].aspect <= 0) return;
        const GameShape& sh = g_art.shapes[id];
        const float tw = w / ax;  // the box's true width
        const auto map = [&](float u, float natural, float full) {
            if (natural >= full - 1e-3f) return u * full;
            if (u < caps) return u * natural;
            if (u > 1 - caps) return full - (1 - u) * natural;
            return caps * natural + (u - caps) / (1 - 2 * caps) * (full - 2 * caps * natural);
        };
        const bool across = sh.aspect * h <= tw;
        const float natural = across ? sh.aspect * h : tw / sh.aspect;
        static const float uv[8] = {0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f};
        for (const auto& q : sh.quads) {
            float xy[8];
            for (int k = 0; k < 4; ++k) {
                const float u = flip_x ? 1 - q[2 * k] : q[2 * k], v = q[2 * k + 1];
                if (unit > 0) {
                    xy[2 * k] = x + map(u, sh.aspect * unit, tw) * ax;
                    xy[2 * k + 1] = y + map(v, unit, h);
                } else {
                    xy[2 * k] = x + (across ? map(u, natural, tw) : u * tw) * ax;
                    xy[2 * k + 1] = y + (across ? v * h : map(v, natural, h));
                }
            }
            if (lines) {
                for (int axis = 0; axis < 2; ++axis) {
                    const float px = axis == 0 ? px_x : px_y;
                    float lo = xy[axis], hi = xy[axis];
                    for (int k = 1; k < 4; ++k) lo = std::fmin(lo, xy[2 * k + axis]), hi = std::fmax(hi, xy[2 * k + axis]);
                    if (px <= 0.0f || (hi - lo) * px >= 4.0f) continue;  // (its length, or a bevel)
                    const float mid = (lo + hi) / 2;
                    on_pixels(lo, hi, px);
                    for (int k = 0; k < 4; ++k) xy[2 * k + axis] = xy[2 * k + axis] < mid ? lo : hi;
                }
            }
            o->image_quad(o->context, g_art.white, xy, uv, c);
        }
    }
    // A picture of the mod's centred on (cx, cy), w by h true units (it keeps its shape), turned
    // `angle` radians counter-clockwise, tinted.
    void sprite(int image, float cx, float cy, float w, float h, float angle, std::uint32_t c) const {
        if (dry || image == 0 || !game_font) return;
        o->image(o->context, image, cx, cy, w, h, angle, c);
    }
    // The part (u0, v0)-(u1, v1) of a picture of the mod's over the box, tinted.
    void picture_uv(int image, float x, float y, float w, float h, float u0, float v0, float u1, float v1, std::uint32_t c) const {
        if (dry || image == 0 || !game_font) return;
        const float xy[8] = {x, y, x + w, y, x, y + h, x + w, y + h};
        const float uv[8] = {u0, v0, u1, v0, u0, v1, u1, v1};
        o->image_quad(o->context, image, xy, uv, c);
    }
    // A picture of the mod's over the box, tinted.
    void picture(int image, float x, float y, float w, float h, std::uint32_t c) const {
        picture_part(image, x, y, w, h, 0, 0, 1, 1, c);
    }
    // The part of a picture from (u0, v0) to (u1, v1) of it (0 to 1), into the rectangle.
    void picture_part(int image, float x, float y, float w, float h, float u0, float v0, float u1, float v1, std::uint32_t c) const {
        if (dry || image == 0 || !game_font) return;
        const float xy[8] = {x, y, x + w, y, x, y + h, x + w, y + h};
        const float uv[8] = {u0, v0, u1, v0, u0, v1, u1, v1};
        o->image_quad(o->context, image, xy, uv, c);
    }
    // A picture of an icon's cell (kIconW x kIconH texels, `s` true units a texel), its cell's top left
    // at (x, y); from texel `from` to `to` of it across, `w` wide there (0: as it is).
    void icon_cell(int image, float x, float y, float s, std::uint32_t c, float from = -kIconPad, float to = kIconW + kIconPad, float w = 0) const {
        if (dry) return;
        constexpr float iw = kIconW + 2 * kIconPad, ih = kIconH + 2 * kIconPad;
        const float x0 = x + (w > 0 ? 0 : from * s * ax), x1 = x0 + (w > 0 ? w : (to - from) * s * ax), y0 = y - kIconPad * s, y1 = y0 + ih * s;
        const float xy[8] = {x0, y0, x1, y0, x0, y1, x1, y1};
        const float u0 = (from + kIconPad) / iw, u1 = (to + kIconPad) / iw;
        const float uv[8] = {u0, 0, u1, 0, u0, 1, u1, 1};
        o->image_quad(o->context, image, xy, uv, c);
    }
    // A button's icon from the game's font (the characters 0x10 to 0x19, as its own prompts draw
    // them), `h` tall; how wide it is.
    float game_icon(float x, float y, float h, unsigned char ch) const {
        const float s = h / kIconH;
        icon_cell(g_font.icon[ch - 0x10], x, y, s, 0xF0F0F0FFu);
        return g_font.glyph[0][ch][3] * s * ax;
    }
    // `t` (ASCII) with its ink's middle at (cx, cy), not its letters' spacing.
    void text_inked(float cx, float cy, float h, std::uint32_t c, const std::string& t) const {
        if (t.empty()) return;
        const int f = face_for(h);
        const float s = texel_for(f, h);
        const auto box = [f](char ch) { return g_font.ink[f][static_cast<unsigned char>(ch) & 127]; };
        const float left = box(t.front())[0] * s * ax;
        const float right = width(h, t) - (g_font.glyph[f][static_cast<unsigned char>(t.back())][3] - box(t.back())[1]) * s * ax;
        float top = 99, bottom = -99;
        for (const char ch : t) {
            const float up = static_cast<float>(static_cast<std::int8_t>(g_font.glyph[f][static_cast<unsigned char>(ch)][2]));
            top = std::fmin(top, up + box(ch)[2]), bottom = std::fmax(bottom, up + box(ch)[3]);
        }
        text(cx - (left + right) / 2, cy - (top + bottom) / 2 * s + kCapTop[f] * s, h, c, t);
    }
    // One character's advance in the game's font; a button token (the port draws those, as the
    // player's device has the button) by the port's measure.
    float game_advance(int face, float h, unsigned char c) const {
        if (c >= 0x10 && c <= 0x19) {
            const char one[2] = {static_cast<char>(c), 0};
            return o->text_width ? o->text_width(o->context, h, one) : h;
        }
        if (c >= kGlyphCount) return 0;
        return g_font.glyph[face][c][3] * texel_for(face, h) * ax;
    }
    void game_text(float x, float y, float h, std::uint32_t c, const std::string& utf8) const {
        const int face = face_for(h);
        const float s = texel_for(face, h);
        const float top = y - kCapTop[face] * s;  // the capitals' top where the port's would be
        const std::string t = game_codes(utf8);
        for (const unsigned char ch : t) {
            if (ch >= 0x10 && ch <= 0x19) {
                const char one[2] = {static_cast<char>(ch), 0};
                o->text(o->context, x, y, h, c, one);
            } else if (ch > 0x20 && ch < kGlyphCount && g_font.glyph[face][ch][3] != 0) {
                const std::uint8_t* g = g_font.glyph[face][ch];
                const float gy = top + static_cast<float>(static_cast<std::int8_t>(g[2])) * s;
                const float w = 16 * s * ax, hh = 16 * s;
                const float xy[8] = {x, gy, x + w, gy, x, gy + hh, x + w, gy + hh};
                const float u0 = g[0] / 256.0f, v0 = g[1] / 128.0f, u1 = (g[0] + 16) / 256.0f, v1 = (g[1] + 16) / 128.0f;
                const float uv[8] = {u0, v0, u1, v0, u0, v1, u1, v1};
                o->image_quad(o->context, g_font.image[face], xy, uv, c);
                if (ch >= 0x80 && ch < 0xA8) {
                    // An accented vowel: its accent too, the glyph 0x40 on, as the game's printer
                    // draws it (FontPrintScaled): across by that glyph's advance, down by its top.
                    const std::uint8_t* a = g_font.glyph[face][ch + 0x40];
                    const float ax_ = x + a[3] * s * ax, ay = top + static_cast<float>(static_cast<std::int8_t>(a[2])) * s;
                    const float axy[8] = {ax_, ay, ax_ + w, ay, ax_, ay + hh, ax_ + w, ay + hh};
                    const float au0 = a[0] / 256.0f, av0 = a[1] / 128.0f, au1 = (a[0] + 16) / 256.0f, av1 = (a[1] + 16) / 128.0f;
                    const float auv[8] = {au0, av0, au1, av0, au0, av1, au1, av1};
                    o->image_quad(o->context, g_font.image[face], axy, auv, c);
                }
            }
            x += game_advance(face, h, ch);
        }
    }
    void rect(float x, float y, float w, float h, std::uint32_t c) const {
        if (w > 0 && h > 0 && !dry) o->rect(o->context, x, y, w, h, c);
    }
    // A thin straight line (the smaller of w and h its thickness), whole on the pixels.
    void hair(float x, float y, float w, float h, std::uint32_t c) const {
        float x1 = x + w, y1 = y + h;
        if (w / ax < h) on_pixels(x, x1, px_x);
        else on_pixels(y, y1, px_y);
        rect(x, y, x1 - x, y1 - y, c);
    }
    void edge(float x, float y, float w, float h, float t, std::uint32_t c) const {
        rect(x, y, w, t, c);
        rect(x, y + h - t, w, t, c);
        rect(x, y + t, t * ax, h - 2 * t, c);
        rect(x + w - t * ax, y + t, t * ax, h - 2 * t, c);
    }
    // Text in the game's font (the page is drawn only with it), in the mixed case its menus use.
    float width(float h, const std::string& utf8) const {
        float w = 0;
        for (const unsigned char ch : game_codes(utf8)) w += game_advance(face_for(h), h, ch);
        return w;
    }
    void text(float x, float y, float h, std::uint32_t c, const std::string& t) const {
        if (!dry && game_font) game_text(x, y, h, c, t);
    }
    void text_centred(float cx, float y, float h, std::uint32_t c, const std::string& t) const { text(cx - width(h, t) / 2, y, h, c, t); }
    // A filled ellipse: radii in true units (rx is scaled by ax), drawn in rows.
    void ellipse(float cx, float cy, float rx, float ry, std::uint32_t c) const {
        constexpr float step = 0.5f;
        for (float y = -ry; y < ry; y += step) {
            const float yc = y + step / 2;
            const float k = 1.0f - (yc * yc) / (ry * ry);
            if (k <= 0) continue;
            const float hw = rx * std::sqrt(k) * ax;
            rect(cx - hw, cy + y, 2 * hw, step, c);
        }
    }
    // A plate with its corners cut (Going Commando's buttons): `cut` true units. Rows only where
    // the corners are; the middle in one.
    void plate(float x, float y, float w, float h, float cut, std::uint32_t c) const {
        constexpr float step = 0.5f;
        const float band = std::fmin(cut, h / 2);
        for (float d = 0; d < band; d += step) {
            const float in = (cut - d) * ax;
            rect(x + in, y + d, w - 2 * in, step, c);
            rect(x + in, y + h - d - step, w - 2 * in, step, c);
        }
        rect(x, y + band, w, h - 2 * band, c);
    }
    // A line `t` thick (true units): one rectangle when it runs straight across or down, else small
    // squares along it.
    void line(float x0, float y0, float x1, float y1, float t, std::uint32_t c) const {
        if (std::fabs(y1 - y0) < 1e-3f) {
            rect(std::fmin(x0, x1) - t * ax / 2, y0 - t / 2, std::fabs(x1 - x0) + t * ax, t, c);
            return;
        }
        if (std::fabs(x1 - x0) < 1e-3f) {
            rect(x0 - t * ax / 2, std::fmin(y0, y1) - t / 2, t * ax, std::fabs(y1 - y0) + t, c);
            return;
        }
        const float dx = (x1 - x0) / ax, dy = y1 - y0;
        const float len = std::sqrt(dx * dx + dy * dy);
        const int n = std::max(1, static_cast<int>(len / (t * 0.5f)));
        for (int i = 0; i <= n; ++i) {
            const float f = static_cast<float>(i) / n;
            rect(x0 + (x1 - x0) * f - t * ax / 2, y0 + (y1 - y0) * f - t / 2, t * ax, t, c);
        }
    }
};

// The button icons' white and lit orange (0xRRGGBBAA).
constexpr std::uint32_t kWhite = 0xFFFFFFFFu, kOrange = 0xFFB040FFu;

// ---- Buttons as the player's device has them (button_label, 1.31) ----
// A PlayStation pad's buttons are drawn as the game draws them in its Help > Controls page and its
// prompts (a dark tab with its name for a shoulder, a dark disc with its coloured symbol for a face
// button); a lettered pad's as a disc with its letter; the keyboard's as a keycap with the key.
// OpenRAC's name for a bind ("ShiftLeft", "KeyR", "MouseForward") as a keycap shows it.
std::string key_name(std::string bind) {
    const auto comma = bind.find(',');
    if (comma != std::string::npos) bind = bind.substr(0, comma);
    static const struct { const char* from; const char* to; } names[] = {
        {"ShiftLeft", "SHIFT"}, {"ShiftRight", "SHIFT"}, {"ControlLeft", "CTRL"}, {"ControlRight", "CTRL"}, {"AltLeft", "ALT"},
        {"AltRight", "ALT"}, {"Space", "SPACE"}, {"Enter", "ENTER"}, {"Backspace", "BACK SPACE"}, {"Escape", "ESC"}, {"Tab", "TAB"},
        {"MouseLeft", "LMB"}, {"MouseRight", "RMB"}, {"MouseMiddle", "MMB"}, {"MouseForward", "MOUSE 5"}, {"MouseBack", "MOUSE 4"}};
    for (const auto& n : names) {
        if (bind == n.from) return n.to;
    }
    if (bind.rfind("Key", 0) == 0) bind = bind.substr(3);
    else if (bind.rfind("Digit", 0) == 0) bind = bind.substr(5);
    return bind;
}

int device_label(std::uint32_t bit, std::string& label) {
    const openrac_api& api = s.mod->api();
    char buf[48] = {};
    int kind = OPENRAC_BUTTONS_PLAYSTATION;
    if (api.api_minor >= 31 && api.size >= offsetof(openrac_api, button_label) + sizeof(void*) && api.button_label) {
        kind = api.button_label(s.mod->handle(), bit, buf, sizeof buf);
    }
    label.clear();
    for (const char* c = buf; *c; ++c) {
        if (*c != '[' && *c != ']') label += *c;
    }
#ifdef DEAD_AIM_ICON_TEST
    {   // (a test build: what the port names each button, once each)
        static std::map<std::uint32_t, std::string> told;
        if (told[bit] != label) s.mod->info("LABEL " + std::to_string(bit) + " kind " + std::to_string(kind) + " [" + label + "]"), told[bit] = label;
    }
#endif
    // OpenRAC's prompts name only some buttons by their keys: L2 and R2 come back as the pad's while
    // the others are keys. Their keys then from OpenRAC's own binds (Strafe, R2); a build with no
    // built-in has none (older OpenRAC).
    if ((bit == OPENRAC_PAD_L2 || bit == OPENRAC_PAD_R2) && kind == OPENRAC_BUTTONS_PLAYSTATION && openrac_input()) {
        char probe[48] = {};
        if (api.api_minor >= 31 && api.button_label
            && api.button_label(s.mod->handle(), OPENRAC_PAD_CROSS, probe, sizeof probe) == OPENRAC_BUTTONS_KEYS) {
            label = key_name(bit == OPENRAC_PAD_L2 ? g_kbm.strafe_bind : g_kbm.r2_bind);
            return OPENRAC_BUTTONS_KEYS;
        }
    }
    // L3 has no key in OpenRAC's keyboard controls (it has no action of its own there), and the port
    // names it by the movement keys ("WASD"): the controller's own L3 shown instead.
    if (bit == OPENRAC_PAD_L3 && kind == OPENRAC_BUTTONS_KEYS) {
        label = "L3";
        return OPENRAC_BUTTONS_PLAYSTATION;
    }
    return kind;
}

// Whether the player plays on the keyboard (OpenRAC names the buttons by their keys).
bool on_keys() {
    std::string label;
    return device_label(OPENRAC_PAD_CROSS, label) == OPENRAC_BUTTONS_KEYS;
}

// The four letters' colors, A, B, X, Y: an Xbox controller's, and Nintendo's (the Super Famicom's and
// Europe's Super Nintendo's: a Switch's own letters have none).
const std::uint32_t* letter_colours(bool nintendo) {
    static const std::uint32_t xbox[4] = {0x6FD63CFFu, 0xFF4A3CFFu, 0x4C9CFFFFu, 0xFFC828FFu};
    static const std::uint32_t super[4] = {0xFF4A3CFFu, 0xFFC828FFu, 0x4C9CFFFFu, 0x6FD63CFFu};
    return nintendo ? super : xbox;
}
// A Nintendo controller, by the port's name for its left shoulder: L, where an Xbox one's is LB.
bool nintendo_pad() {
    std::string l1;
    return device_label(OPENRAC_PAD_L1, l1) == OPENRAC_BUTTONS_LETTERS && l1 == "L";
}

constexpr std::uint32_t kIconEdge = 0xC8D6E4FFu, kIconFill = 0x2A323CFFu;

// Draws button `bit` at (x, y), `h` tall; returns how wide it is.
float button_icon(const Pen& p, float x, float y, float h, std::uint32_t bit, bool lit = false) {
    std::string label;
    const int kind = device_label(bit, label);
    if (p.game_font && kind == OPENRAC_BUTTONS_PLAYSTATION) {
        // The game's own icons, from its font, as its prompts draw them.
        const unsigned char ch = bit == OPENRAC_PAD_CROSS ? 0x10 : bit == OPENRAC_PAD_CIRCLE ? 0x11 : bit == OPENRAC_PAD_TRIANGLE ? 0x12
                                 : bit == OPENRAC_PAD_SQUARE ? 0x13 : bit == OPENRAC_PAD_L1 ? 0x14 : bit == OPENRAC_PAD_R1 ? 0x15
                                 : bit == OPENRAC_PAD_L2 ? 0x16 : bit == OPENRAC_PAD_R2 ? 0x17 : bit == OPENRAC_PAD_R3 ? 0x19 : 0;
        if (bit == OPENRAC_PAD_L3 && g_font.l3 != 0) {
            // As the game's own shoulder icons are drawn (game_icon): 24 x 16 texels, h tall.
            const float s = h * 1.2f / 16.0f, w = 24 * s * p.ax;
            p.picture(g_font.l3, x, y - h * 0.1f, w, h * 1.2f, 0xF0F0F0FFu);
            return 25 * s * p.ax;
        }
        if (ch) return p.game_icon(x, y - h * 0.1f, h * 1.2f, ch);
    }
    const std::uint32_t edge = lit ? kOrange : kIconEdge;
    if (kind == OPENRAC_BUTTONS_KEYS || kind == OPENRAC_BUTTONS_LETTERS) {
        if (label.empty()) label = "?";
        const float th = h * 0.62f, tw = p.width(th, label);
        // A lettered controller's (Xbox, Nintendo, the Steam Deck): the game's own face button and
        // shoulder plate, at its size, with the controller's letter or name on it.
        if (kind == OPENRAC_BUTTONS_LETTERS) {
            const float k = h * 1.2f / kIconH, top = y - h * 0.1f;  // (as game_icon is drawn)
            const bool face = bit == OPENRAC_PAD_TRIANGLE || bit == OPENRAC_PAD_CIRCLE || bit == OPENRAC_PAD_CROSS || bit == OPENRAC_PAD_SQUARE;
            const auto at = label.size() == 1 ? std::string("ABXY").find(label[0]) : std::string::npos;
            if (face && at != std::string::npos) {
                p.icon_cell(g_font.disc, x, top, k, 0xF0F0F0FFu);
                constexpr float tall = 9.0f;  // texels, as the game's symbols
                p.sprite(g_font.letter[at], x + g_font.disc_x * k * p.ax, top + g_font.disc_y * k, tall * 1.25f * k, tall * 1.25f * k, 0,
                         letter_colours(nintendo_pad())[at]);
                return g_font.glyph[0][0x10][3] * k * p.ax;
            }
            // A plate as wide as the game's, wider for a longer name; its borders keep their width.
            const float bh = h * 0.66f, side = kPlateSide * k * p.ax;
            const float w = std::fmax((kPlateX1 - kPlateX0) * k * p.ax, p.width(bh, label) + 5 * k * p.ax), x0 = x + kPlateX0 * k * p.ax;
            constexpr float l = kPlateX0 + kPlateSide, e = kPlateX1 - kPlateSide;
            p.icon_cell(g_font.plate, x0 - k * p.ax, top, k, 0xF0F0F0FFu, kPlateX0 - 1, l, side + k * p.ax);
            p.icon_cell(g_font.plate, x0 + side, top, k, 0xF0F0F0FFu, l, e, w - 2 * side);
            p.icon_cell(g_font.plate, x0 + w - side, top, k, 0xF0F0F0FFu, e, kPlateX1 + 1, side + k * p.ax);
            const float cx = x0 + w / 2, cy = top + 8.4f * k;  // (the plate's middle: rows 2 to 14)
            for (const float ox : {-0.15f, 0.15f}) p.text_inked(cx + ox * p.ax, cy, bh, kWhite, label);  // (bold)
            return w + kPlateX0 * k * p.ax;
        }
        // A keycap: light, its key in dark.
        const float w = tw + 6 * p.ax;
        p.plate(x, y, w, h, 2.0f, lit ? kOrange : 0x8A96A2FFu);
        p.plate(x + 0.8f * p.ax, y + 0.8f, w - 1.6f * p.ax, h - 2.2f, 1.6f, 0xDCE4ECFFu);
        p.text(x + 3 * p.ax, y + (h - th) / 2 - 0.4f, th, 0x1A2028FFu, label);
        return w;
    }
    const bool shoulder = bit == OPENRAC_PAD_L1 || bit == OPENRAC_PAD_L2 || bit == OPENRAC_PAD_R1 || bit == OPENRAC_PAD_R2;
    if (shoulder) {
        const char* name = bit == OPENRAC_PAD_L1 ? "L1" : bit == OPENRAC_PAD_L2 ? "L2" : bit == OPENRAC_PAD_R1 ? "R1" : "R2";
        const float w = h * 1.7f * p.ax, th = h * 0.62f;
        p.plate(x, y, w, h, 2.5f, edge);
        p.plate(x + 0.9f * p.ax, y + 0.9f, w - 1.8f * p.ax, h - 1.8f, 2.0f, kIconFill);
        p.text_centred(x + w / 2, y + (h - th) / 2, th, kWhite, name);
        return w;
    }
    const bool face = bit == OPENRAC_PAD_TRIANGLE || bit == OPENRAC_PAD_CIRCLE || bit == OPENRAC_PAD_CROSS || bit == OPENRAC_PAD_SQUARE;
    if (face) {
        const float r = h / 2, cx = x + r * p.ax, cy = y + r, k = r * 0.5f;
        p.ellipse(cx, cy, r, r, edge);
        p.ellipse(cx, cy, r - 0.9f, r - 0.9f, kIconFill);
        if (bit == OPENRAC_PAD_TRIANGLE) {
            const std::uint32_t c = 0x48D08CFFu;
            p.line(cx, cy - k, cx + k * 0.95f * p.ax, cy + k * 0.7f, 0.9f, c);
            p.line(cx, cy - k, cx - k * 0.95f * p.ax, cy + k * 0.7f, 0.9f, c);
            p.line(cx - k * 0.95f * p.ax, cy + k * 0.7f, cx + k * 0.95f * p.ax, cy + k * 0.7f, 0.9f, c);
        } else if (bit == OPENRAC_PAD_CIRCLE) {
            p.ellipse(cx, cy, k, k, 0xE84A5AFFu);
            p.ellipse(cx, cy, k - 0.9f, k - 0.9f, kIconFill);
        } else if (bit == OPENRAC_PAD_CROSS) {
            const std::uint32_t c = 0x7C9CF0FFu;
            p.line(cx - k * p.ax, cy - k, cx + k * p.ax, cy + k, 0.9f, c);
            p.line(cx - k * p.ax, cy + k, cx + k * p.ax, cy - k, 0.9f, c);
        } else {
            p.edge(cx - k * p.ax, cy - k, 2 * k * p.ax, 2 * k, 0.8f, 0xE07CC0FFu);
        }
        return 2 * r * p.ax;
    }
    // Start, Select and the rest: the device's name for it.
    if (label.empty() || static_cast<unsigned char>(label[0]) < 0x20) label = bit == OPENRAC_PAD_START ? "START" : "SELECT";
    const float th = h * 0.55f, w = p.width(th, label) + 6 * p.ax;
    p.plate(x, y, w, h, 3.0f, edge);
    p.plate(x + 0.9f * p.ax, y + 0.9f, w - 1.8f * p.ax, h - 1.8f, 2.5f, kIconFill);
    p.text(x + 3 * p.ax, y + (h - th) / 2, th, kWhite, label);
    return w;
}

// The game's own menu colours, as its pause pages' elements carry them (0xRRGGBBAA; the GS's 0x80
// alpha full): the panels' deep fill, the edges, the bright accents, the cursor's near white, the
// orange of its help texts' words (text colour 12), its texts.
constexpr std::uint32_t kArtDeep = 0x001724C0u, kArtEdge = 0x70C0F0AAu, kArtBright = 0x8DDEFFFFu,
                        kArtSelect = 0xEDFEFFE0u, kArtOrange = 0xC08040FFu, kArtText = 0xF0F0F0FFu, kArtTextDim = 0xB4C2CEFFu,
                        kArtLit = 0x1E5C7CE0u;
constexpr std::uint32_t kArtTextOff = 0x5C6874A0u;  // a setting that does nothing as things are set: dim, as the game's locked entries

// The DualSense art (tools/make_art.py: our own drawing, as runs of cells), its middle at
// (cx, cy), `k` true units a design unit; `lit` the parts lit (a bit a slot). Its parts' centres come
// back for the leader lines.
struct ArtAnchors {
    float x[art::kSlotCount] = {}, y[art::kSlotCount] = {};
};
ArtAnchors draw_dualsense(const Pen& p, float cx, float cy, float k, std::uint32_t lit) {
    const float cell = art::kCell * k;
    const float ox = cx - art::kPadW * cell * p.ax / 2, oy = cy - art::kPadH * cell / 2;
    std::uint32_t colour[art::kSlotCount] = {};
    // Flat dark slate, as the game's Help > Controls draws its controller.
    colour[art::kGlow] = 0x00000000u;
    colour[art::kEdge] = 0x1E242BFFu;
    colour[art::kBodyTop] = 0x48515CFFu;
    colour[art::kBodyMid] = 0x424A54FFu;
    colour[art::kBodyLow] = 0x3B424BFFu;
    colour[art::kRimLight] = 0x5E6874FFu;
    colour[art::kRimDark] = 0x2A3037FFu;
    colour[art::kTouchpad] = 0x4E5762FFu;
    colour[art::kTouchRim] = 0x2A3037FFu;
    colour[art::kLightbar] = 0x8CC4F0FFu;
    colour[art::kPartEdge] = 0x22282FFFu;
    colour[art::kPartLight] = 0x6A7480FFu;
    colour[art::kPartDark] = 0x22282EFFu;
    colour[art::kWell] = 0x2C333AFFu;
    colour[art::kCapRing] = 0x2A3037FFu;
    colour[art::kSymTriangle] = 0x48D08CFFu;
    colour[art::kSymCircle] = 0xE84A5AFFu;
    colour[art::kSymCross] = 0x7C9CF0FFu;
    colour[art::kSymSquare] = 0xE07CC0FFu;
    colour[art::kMark] = 0x9AA6B2FFu;
    for (int sl : {art::kL1, art::kL2, art::kR1, art::kR2, art::kDpad, art::kTriangle, art::kCircle, art::kCross, art::kSquare,
                   art::kLstick, art::kRstick, art::kPs, art::kSmall}) {
        colour[sl] = (lit >> sl) & 1 ? 0xD08A20FFu : 0x353C45FFu;
    }
    for (int y = 0; y < art::kPadH; ++y) {
        for (int i = art::kPadRowStart[y]; i < art::kPadRowStart[y + 1]; ++i) {
            const art::Run& r = art::kPadRuns[i];
            p.rect(ox + r.x * cell * p.ax, oy + y * cell, r.len * cell * p.ax + 0.05f, cell + 0.05f, colour[r.slot]);
        }
    }
    ArtAnchors a;
    const auto at = [&](int sl, float x, float y) {
        a.x[sl] = ox + x * cell * p.ax;
        a.y[sl] = oy + y * cell;
    };
    at(art::kL1, art::kL1X, art::kL1Y);
    at(art::kL2, art::kL2X, art::kL2Y);
    at(art::kR1, art::kR1X, art::kR1Y);
    at(art::kR2, art::kR2X, art::kR2Y);
    at(art::kDpad, art::kDpadX, art::kDpadY);
    at(art::kTriangle, art::kTriangleX, art::kTriangleY);
    at(art::kCircle, art::kCircleX, art::kCircleY);
    at(art::kCross, art::kCrossX, art::kCrossY);
    at(art::kSquare, art::kSquareX, art::kSquareY);
    at(art::kLstick, art::kLstickX, art::kLstickY);
    at(art::kRstick, art::kRstickX, art::kRstickY);
    return a;
}

// ---- The page in the game's own art (OpenRAC 1.41 and newer) ----
// The helpers below draw with the game's 2D models (Pen::shape, nine-sliced for frames so every
// edge is as thick), its font, its HUD's pictures and the mod's own art and screenshots.

constexpr std::uint32_t kArtBase = 0x040E16E8u;  // under every panel: the port's own page is under the mod's
// A panel of the game's: its glass and its double edge (model 228, nine-sliced).
// A panel of the game's: its glass (model 229, the shape inside frame 228) and its double edge (228),
// both nine-sliced alike so the glass stays inside the edge at every corner.
void art_panel(const Pen& p, float x, float y, float w, float h, std::uint32_t fill = kArtDeep, float unit = 70,
               std::uint32_t edge = kArtEdge, bool base = true) {
    if (base) p.shape(229, x, y, w, h, kArtBase, 0.3f, false, unit);
    p.shape(229, x, y, w, h, fill, 0.3f, false, unit);
    p.shape(228, x, y, w, h, edge, 0.3f, false, unit);
}
// One of the game's plates, pointed at both ends: lit is the cursor's.
// (Model 189 is the shape inside the edge 190.)
void art_plate(const Pen& p, float x, float y, float w, float h, bool lit, bool base = true) {
    if (base) p.shape(189, x, y, w, h, kArtBase);
    p.shape(189, x, y, w, h, lit ? kArtLit : kArtDeep);
    p.shape(190, x, y, w, h, lit ? kArtSelect : kArtEdge);
}
// A button token in a text (OPENRAC_UI_CROSS ...): its button.
std::uint32_t token_button(unsigned char ch) {
    static const std::uint32_t bits[10] = {OPENRAC_PAD_CROSS, OPENRAC_PAD_CIRCLE, OPENRAC_PAD_TRIANGLE, OPENRAC_PAD_SQUARE, OPENRAC_PAD_L1,
                                           OPENRAC_PAD_R1, OPENRAC_PAD_L2, OPENRAC_PAD_R2, OPENRAC_PAD_L3, OPENRAC_PAD_R3};
    return ch >= 0x10 && ch <= 0x19 ? bits[ch - 0x10] : 0;
}
// A text in the game's font, its button tokens drawn as the player's device has the buttons (the
// game's icons on a PlayStation pad, the letter or the key otherwise); how wide it is.
float art_text_run(const Pen& p, int face, float x, float y, float h, std::uint32_t c, const std::string& t, bool draw) {
    Pen f = p;
    f.face = face;
    if (!draw) f.dry = true;
    float at = x;
    std::string run;
    const auto flush = [&] {
        if (run.empty()) return;
        f.text(at, y, h, c, run);
        at += f.width(h, run);
        run.clear();
    };
    for (const unsigned char ch : t) {
        const std::uint32_t bit = token_button(ch);
        if (bit == 0) {
            run += static_cast<char>(ch);
            continue;
        }
        flush();
        at += button_icon(f, at, y - h * 0.12f, h * 1.15f, bit);
    }
    flush();
    return at - x;
}
float art_width(const Pen& p, int face, float h, const std::string& t) { return art_text_run(p, face, 0, 0, h, 0, t, false); }
void art_text(const Pen& p, int face, float x, float y, float h, std::uint32_t c, const std::string& t) {
    art_text_run(p, face, x, y, h, c, t, !p.dry);
}
// `t` broken into lines no wider than `w`.
std::vector<std::string> art_wrap(const Pen& p, int face, float h, const std::string& t, float w) {
    std::vector<std::string> lines;
    std::string line, word;
    std::istringstream in(t);
    while (in >> word) {
        const std::string next = line.empty() ? word : line + " " + word;
        if (!line.empty() && art_width(p, face, h, next) > w) {
            lines.push_back(line);
            line = word;
        } else {
            line = next;
        }
    }
    if (!line.empty()) lines.push_back(line);
    return lines;
}
// A label chip: the game's pointed bar, a button's icon, the words; its left and right ends.
std::pair<float, float> art_chip(const Pen& p, bool left_side, float x, float y, std::uint32_t bit, const std::string& text, bool lit) {
    const float h = 13, th = 8.5f;
    Pen measure = p;
    measure.dry = true;
    const float iw = bit ? button_icon(measure, 0, 0, 11, bit) + 3 * p.ax : 0;
    const float w = 8 * p.ax + iw + art_width(p, 0, th, text) + 8 * p.ax;
    const float x0 = left_side ? x - w : x;
    p.shape(189, x0, y - h / 2, w, h, lit ? kArtLit : 0x0A2848E8u);
    p.shape(190, x0, y - h / 2, w, h, lit ? kArtOrange : kArtEdge);
    float cx = x0 + 8 * p.ax;
    if (bit) cx += button_icon(p, cx, y - 5.5f, 11, bit, lit) + 3 * p.ax;
    art_text(p, 0, cx, y - th / 2, th, lit ? kArtOrange : kArtText, text);
    return {x0, x0 + w};
}
// A leader: straight across from the chip, then up or down to the part.
void art_leader(const Pen& p, float x0, float y0, float px, float py) {
    const std::uint32_t c = 0xC8E8FFC8u;
    p.hair(std::fmin(x0, px), y0 - 0.4f, std::fabs(px - x0), 0.8f, c);
    p.hair(px - 0.4f * p.ax, std::fmin(y0, py), 0.8f * p.ax, std::fabs(py - y0), c);
}

// The crosshair as the game draws it, `scale` of its size on the screen (a smaller picture of the
// screen shows it smaller). Measured against the game's own in play (the Lancer's ring at 30 percent,
// a 16:9 window): its ring 1.078 times the 40 units a scale, its side ticks reaching 34.8 where the
// top and bottom ones reach 32.
// One of the game's reticles (its effect texture `type`, 31 to 39) at the size the game draws it
// (`scale`: its scale of 40 units, as the marker list has it), in the game's colour; false when the
// game's picture of it was not read.
constexpr std::uint32_t kPreviewGreen = 0x20FF20C0u, kPreviewRed = 0xFF2418C0u;
bool reticle_picture(const Pen& p, float ccx, float ccy, int type, float scale, std::uint32_t colour) {
    if (type < 31 || type > 39 || g_art.reticle[type - 31] == 0) return false;
    const float size = 40.0f * 1.078f * scale;
    // Added to the picture, as a glow: it reads over anything (a red one over a red enemy too).
    const bool add = openrac::overlay_has_set_blend(p.o) && !p.dry;
    if (add) p.o->set_blend(p.o->context, OPENRAC_OVERLAY_BLEND_ADD);
    p.sprite(g_art.reticle[type - 31], ccx, ccy, size, size, 0, colour);
    if (add) p.o->set_blend(p.o->context, OPENRAC_OVERLAY_BLEND_ALPHA);
    return true;
}
void reticle_preview(const Pen& p, float ccx, float ccy, float scale = 1.0f) {
    const float k = 40.0f / 64.0f * 1.078f * reticle_base(38, 1.0f) * s.crosshair_size * scale, kx = k * p.ax;
    if (!crosshair_shown()) return;
    if (reticle_picture(p, ccx, ccy, 38, reticle_base(38, 1.0f) * s.crosshair_size * scale, kPreviewGreen)) return;
    const struct { float r0, r1; std::uint32_t c; } bands[] = {{18.5f, 21.5f, 0x0FFF0FC0u}, {24.75f, 26.25f, 0x0FFF0F70u}};
    for (const auto& band : bands) {
        for (float yy = -band.r1; yy < band.r1; yy += 0.5f) {
            const float yc = yy + 0.25f, o2 = band.r1 * band.r1 - yc * yc;
            if (o2 <= 0) continue;
            const float xo = std::sqrt(o2), i2 = band.r0 * band.r0 - yc * yc;
            if (i2 <= 0) {
                p.rect(ccx - xo * kx, ccy + yy * k, 2 * xo * kx, 0.5f * k, band.c);
            } else {
                const float xi = std::sqrt(i2);
                p.rect(ccx - xo * kx, ccy + yy * k, (xo - xi) * kx, 0.5f * k, band.c);
                p.rect(ccx + xi * kx, ccy + yy * k, (xo - xi) * kx, 0.5f * k, band.c);
            }
        }
    }
    for (int side = -1; side <= 1; side += 2) {
        for (float off : {-3.0f, 1.0f}) {
            const float x0 = side < 0 ? -34.8f : 26.25f, y0 = side < 0 ? -32.0f : 26.25f;
            p.rect(ccx + x0 * kx, ccy + off * k, 8.55f * kx, 2.0f * k, 0x0FFF0FC0u);
            p.rect(ccx + off * kx, ccy + y0 * k, 2.0f * kx, 5.75f * k, 0x0FFF0FC0u);
        }
    }
}

// A blueprint's grid inside a panel: square cells, faint lines.
void art_grid(const Pen& p, float x, float y, float w, float h) {
    const float cell = 14, x0 = x + 6 * p.ax, x1 = x + w - 6 * p.ax, y0 = y + 6, y1 = y + h - 6;
    for (float gx = x0 + cell * p.ax; gx < x1 - 2 * p.ax; gx += cell * p.ax) p.hair(gx, y0, 0.6f * p.ax, y1 - y0, 0x8FC4FF22u);
    for (float gy = y0 + cell; gy < y1 - 2; gy += cell) p.hair(x0, gy, x1 - x0, 0.6f, 0x8FC4FF22u);
}

// Seconds since the page first drew, for its animations.
#ifdef DEAD_AIM_TEST_CLOCK
// Test builds only: the page's clock is its frames drawn, a 60th of a second each, so pictures of
// an animation taken by the tick are the same each run (dev/bench/menu_shots.py).
int g_test_frames = 0;
float art_clock() { return static_cast<float>(g_test_frames) / 60.0f; }
#else
float art_clock() {
    static const auto start = std::chrono::steady_clock::now();
    return std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count();
}
#endif

constexpr float kHeaderEmblemIn = 0.3f;                        // the emblem's coming in, then its crosshair fires
constexpr float kHeaderBoltFrom = 0.32f, kHeaderBoltIn = 0.3f;    // the bolt along the wordmark's line
constexpr float kHeaderOpenFrom = 0.55f, kHeaderOpenIn = 0.4f;    // the letters opening out of it
constexpr float kHeaderGlintFrom = 0.95f, kHeaderGlintIn = 0.5f;  // a glint along it, then again and again
constexpr float kHeaderGlintRest = 7.0f, kHeaderGlintMore = 3.0f;  // 7 to 10 seconds between glints
constexpr float kHeaderBreath = 3.2f;                             // seconds a breath
constexpr std::uint32_t kHeaderCyan = 0x78E1FF;                   // the logo's cyan (its glows')

// The header, `t` seconds after the page opened, its top left at (x, y), `k` screen units a pixel of
// it (times `ax` across). It comes in once, the logo's own scan line its laser: the emblem settles in
// and its crosshair fires; a bolt races along the wordmark's line, drawing it; the letters open out of
// the line between two bright edges, and runs on over the version (a small footnote past the line's
// end); a glint runs along it all, and again every 7 to 10 seconds (each wait
// its own, from a fixed sequence, so it is no metronome). Then the emblem breathes: its crosshair's
// and visor's (the V's) light easing from full down to half and back, together (never looking off).
// Each glow is drawn under its part, so the light shows round the lines instead of filling them.
void header_draw(const Pen& p, float x, float y, float k, float ax, float t) {
    const float W = static_cast<float>(g_art.header_w), H = static_cast<float>(g_art.header_h);
    const float ew = static_cast<float>(kHeaderEmblemW);
    const auto ease = [](float u) {
        u = std::clamp(u, 0.0f, 1.0f);
        return u * u * (3.0f - 2.0f * u);
    };
    const auto out = [](float u) {  // fast, then settling
        u = std::clamp(u, 0.0f, 1.0f);
        return 1.0f - (1.0f - u) * (1.0f - u) * (1.0f - u);
    };
    const auto bell = [](float u) { return u <= 0.0f || u >= 1.0f ? 0.0f : std::sin(kPi * u); };
    const auto tint = [](std::uint32_t rgb, float a) { return (rgb << 8) | static_cast<std::uint32_t>(std::clamp(a, 0.0f, 1.0f) * 255.0f); };
    const auto X = [&](float px) { return x + px * k * ax; };
    const auto Y = [&](float py) { return y + py * k; };
    // The emblem in.
    const float in = ease(t / kHeaderEmblemIn), grow = 1.0f + 0.15f * (1.0f - in);
    const float cx = X(ew * 0.5f), cy = Y(H * 0.5f), w = ew * k * ax * grow, h = H * k * grow;
    p.picture_part(g_art.header, cx - w / 2, cy - h / 2, w, h, 0, 0, ew / W, 1, tint(0xFFFFFF, in));
    if (g_art.letters == 0 || g_art.scan == 0) {  // (no split: the wordmark as it is)
        if (t >= kHeaderEmblemIn) p.picture_part(g_art.header, X(ew), y, (W - ew) * k * ax, H * k, ew / W, 0, 1, 1, tint(0xFFFFFF, 1));
    } else {
        const float sy = static_cast<float>(kHeaderScanY), sl = static_cast<float>(kHeaderScanL), sr = static_cast<float>(kHeaderScanR);
        // The letters, opening up and down out of the line.
        const float open = ease((t - kHeaderOpenFrom) / kHeaderOpenIn);
        if (open > 0.0f) {
            const float top = sy - sy * open, bottom = sy + (H - sy) * open;
            p.picture_part(g_art.letters, x, Y(top), W * k * ax, (bottom - top) * k, 0, top / H, 1, bottom / H, tint(0xFFFFFF, 1));
            if (open < 1.0f) {  // its two edges, bright, fading as they part
                const float a = 1.0f - open, eh = 6.0f * k;
                p.picture(g_art.streak, X(sl), Y(top) - eh / 2, (sr - sl) * k * ax, eh, tint(kHeaderCyan, a));
                p.picture(g_art.streak, X(sl), Y(bottom) - eh / 2, (sr - sl) * k * ax, eh, tint(kHeaderCyan, a));
            }
        }
        // The version: a footnote just past the line's end, on it as the letters are, small and dim.
        const std::string version = "v" DEAD_AIM_VERSION;
        const float vh = 7.0f, vx0 = sr + 6.0f;  // its height on the page; its left, in the header's pixels
        const float px_w = k * ax;               // a header pixel's width on the page
        const float vend = vx0 + art_width(p, 0, vh, version) / px_w;
        // The line, drawn by the bolt, which runs on over the version.
        const float run = out((t - kHeaderBoltFrom) / kHeaderBoltIn);
        const float head = sl + (vend - sl) * run;
        if (run > 0.0f) {
            const float drawn = std::fmin(head, sr);
            p.picture_part(g_art.scan, x, y, drawn * k * ax, H * k, 0, 0, drawn / W, 1, tint(0xFFFFFF, 1));
            if (run < 1.0f) {  // the bolt: a streak behind its white-hot head
                const float tail = std::fmin(head - sl, 90.0f);
                p.picture(g_art.streak, X(head - tail), Y(sy) - 7.0f * k, tail * k * ax, 14.0f * k, tint(kHeaderCyan, 0.9f));
                p.picture(g_art.disc, X(head) - 9.0f * k * ax, Y(sy) - 9.0f * k, 18.0f * k * ax, 18.0f * k, tint(kHeaderCyan, 1.0f));
                p.picture(g_art.dot, X(head) - 3.0f * k * ax, Y(sy) - 3.0f * k, 6.0f * k * ax, 6.0f * k, tint(0xFFFFFF, 1.0f));
            }
        }
        // A glint along it: after the bolt, then each 7 to 10 seconds.
        float glint = kHeaderGlintFrom;
        for (std::uint32_t n = 0; n < 100000u; ++n) {
            std::uint32_t r = (n + 1u) * 2654435761u;
            r ^= r >> 13;
            r *= 0x5bd1e995u;
            r ^= r >> 15;
            const float next = glint + kHeaderGlintIn + kHeaderGlintRest + kHeaderGlintMore * static_cast<float>(r % 1000u) / 1000.0f;
            if (t < next) break;
            glint = next;
        }
        const float g = (t - glint) / kHeaderGlintIn;
        const bool glinting = g > 0.0f && g < 1.0f;
        const float gx = sl + (vend - sl) * ease(g);  // (over the version too)
        // The version's characters: each in as the bolt reaches it (a flash as it passes), lit as the
        // glint flows over it.
        if (run > 0.0f) {
            float cx = vx0;
            for (std::size_t i = 0; i < version.size(); ++i) {
                const std::string ch = version.substr(i, 1);
                const float cw = art_width(p, 0, vh, ch) / px_w, mid = cx + cw / 2;
                const float in = run >= 1.0f ? 1.0f : std::clamp((head - cx) / 6.0f, 0.0f, 1.0f);
                const float flash = run >= 1.0f ? 0.0f : std::exp(-((head - mid) / 10.0f) * ((head - mid) / 10.0f));
                const float lit = glinting ? bell(g) * std::exp(-((gx - mid) / 14.0f) * ((gx - mid) / 14.0f)) : 0.0f;
                const float top = Y(sy) - vh * 0.5f;
                if (in > 0.0f) art_text(p, 0, X(cx), top, vh, tint(0x9CC8E6, 0.75f * in), ch);
                if (flash + lit > 0.02f) art_text(p, 0, X(cx), top, vh, tint(0xFFFFFF, std::fmin(1.0f, flash + lit)), ch);
                cx += cw;
            }
        }
        if (glinting) {
            const float gl = 40.0f;
            p.picture(g_art.streak, X(gx - gl / 2), Y(sy) - 4.0f * k, gl * k * ax, 8.0f * k, tint(0xFFFFFF, bell(g)));
        }
    }
    if (t < kHeaderEmblemIn || g_art.glow_cross == 0) return;
    // The crosshair fires (its glow over full a moment), then the breath: full, down to half and back.
    const float since = t - kHeaderEmblemIn;
    const float fire = std::exp(-since / 0.12f);
    const float breath = 0.75f + 0.25f * std::cos(2.0f * kPi * since / kHeaderBreath);  // 0.5 to 1.0
    const float lit = 0.9f + 0.1f * (breath - 0.5f) / 0.5f;                               // the lines 0.9 to 1.0
    const auto lines = [](float v) {
        const auto c = static_cast<std::uint32_t>(std::clamp(v, 0.0f, 1.0f) * 255.0f);
        return (c << 24) | (c << 16) | (c << 8) | 0xFFu;
    };
    const float gx = x - kHeaderGlowPad * k * ax, gy = y - kHeaderGlowPad * k;
    const float gw = g_art.glow_w * k * ax, gh = g_art.glow_h * k;
    p.picture(g_art.glow_visor, gx, gy, gw, gh, tint(0xFFFFFF, breath));
    p.picture(g_art.part_visor, gx, gy, gw, gh, lines(lit));
    p.picture(g_art.glow_cross, gx, gy, gw, gh, tint(0xFFFFFF, breath));
    if (fire > 0.02f) p.picture(g_art.glow_cross, gx, gy, gw, gh, tint(0xFFFFFF, fire));  // the shot
    p.picture(g_art.part_cross, gx, gy, gw, gh, lines(lit));
}

// The Buttons tab's picture: the controller large on the blueprint, a chip a button.
void visual_buttons(const Pen& p, float x, float y, float w, float h, int cursor) {
    art_grid(p, x, y, w, h);
    const int slot_of_row[4] = {art::kL1, art::kL2, art::kR1, art::kR2};
    const std::uint32_t bit_of_row[4] = {OPENRAC_PAD_L1, OPENRAC_PAD_L2, OPENRAC_PAD_R1, OPENRAC_PAD_R2};
    const int shoulder = cursor - 2;
    std::uint32_t lit = shoulder >= 0 && shoulder < 4 ? 1u << slot_of_row[shoulder] : 0u;
    if (cursor == 6) lit |= 1u << art::kLstick;  // L3: the left stick pressed in
    if (cursor == 1) {
        for (int i = 0; i < 4; ++i) {
            if (s.config.actions[i] == strafe::Action::Crouch) lit |= 1u << slot_of_row[i];
        }
        // Standard: the crouch alone; Deadlocked's: and the wrench (Square, tossed on the run); Joe
        // Wrench's: and Jump too (Cross, the toss in the air). A shoulder that wrenches or jumps lights
        // with its face button.
        const bool wrench = s.crouch != CrouchMode::Standard, jump = s.crouch == CrouchMode::JoeWrench;
        if (wrench) lit |= 1u << art::kSquare;
        if (jump) lit |= 1u << art::kCross;
        for (int i = 0; i < 4; ++i) {
            const strafe::Action a = s.config.actions[i];
            if ((wrench && (a == strafe::Action::Wrench || a == strafe::Action::Throw)) || (jump && a == strafe::Action::Jump))
                lit |= 1u << slot_of_row[i];
        }
        const strafe::Action l3 = s.config.l3;
        if (l3 == strafe::Action::Crouch || (wrench && (l3 == strafe::Action::Wrench || l3 == strafe::Action::Throw))
            || (jump && l3 == strafe::Action::Jump))
            lit |= 1u << art::kLstick;
    }
    // As large as the box takes: the shoulders' chips over it (reaching in from each shoulder), the
    // sticks' under its middle, and the face buttons' chips to its right (as wide as the widest), or,
    // in a narrow box (a 3:2 or 4:3 picture), under it all as a legend, each with its button.
    Pen measure = p;
    measure.dry = true;
    const float wt = w / p.ax;  // the box's true width
    const auto chip_w = [&](std::uint32_t bit, const std::string& t) { return art_chip(measure, false, 0, 0, bit, t, false).second; };
    const struct { int slot; std::uint32_t bit; float dy; const char* text; } face[] = {
        {art::kTriangle, OPENRAC_PAD_TRIANGLE, -30, "Quick Select"}, {art::kCircle, OPENRAC_PAD_CIRCLE, -10, "Fire"},
        {art::kCross, OPENRAC_PAD_CROSS, 10, "Jump"}, {art::kSquare, OPENRAC_PAD_SQUARE, 30, "Wrench"}};
    float chips_w = 0, col_w = 0;  // the chips to the right (true units); the legend's column
    for (const auto& f : face) {
        chips_w = std::fmax(chips_w, chip_w(0, tr(f.text)) / p.ax);
        col_w = std::fmax(col_w, chip_w(f.bit, tr(f.text)));
    }
    // The layout is the same whatever is chosen or set (the page holds still as the cursor moves
    // and values change): each shoulder's room is its widest action's, and L3's chip always has room.
    std::string shoulder_text[4];
    float shoulder_w[4];
    for (int i = 0; i < 4; ++i) {
        shoulder_text[i] = (others_shoulders() & (1u << i)) != 0 ? tr("Other Mod") : tr(title_case(strafe::action_name(s.config.actions[i])));
        shoulder_w[i] = 0;
        for (int a = 0; a < strafe::kActionCount; ++a) {
            if (static_cast<strafe::Action>(a) == strafe::Action::None) continue;
            shoulder_w[i] = std::fmax(shoulder_w[i], chip_w(bit_of_row[i], tr(title_case(strafe::action_name(static_cast<strafe::Action>(a))))));
        }
    }
    const bool l3_chip = s.config.l3 != strafe::Action::None || cursor == 6;
    const float col_gap = 6 * p.ax;
    const int legend_cols = 2 * col_w + col_gap <= w - 16 * p.ax ? 2 : 1;
    const float legend_gap = 34.0f, legend_h = (4 / legend_cols) * 17.0f;
    // Each shoulder's leader, across from the controller's middle at size k (the triggers' a little
    // outside the bumpers').
    const float pad_x[4] = {art::kL1X, art::kL2X, art::kR1X, art::kR2X};
    const auto leader_x = [&](int i, float k) {
        const bool left = i < 2, trigger = i == 1 || i == 3;
        return (pad_x[i] - art::kPadW / 2.0f) * art::kCell * k * p.ax + (trigger ? -1.0f : 1.0f) * (left ? 1.0f : -1.0f) * 5 * p.ax;
    };
    // L1 and R1 share a row over it, L2 and R2 one higher, while their chips (reaching in from each
    // side) clear each other; else each its own row, L1, R1, L2, R2 upward.
    const auto collide = [&](float k) {
        for (int pair = 0; pair < 2; ++pair) {
            const int l = pair, r = pair + 2;
            const float l_end = leader_x(l, k) + 10 * p.ax + shoulder_w[l], r_end = leader_x(r, k) - 10 * p.ax - shoulder_w[r];
            if (l_end + 4 * p.ax > r_end) return true;
        }
        return false;
    };
    // The group's height over and under the controller's middle, for size k.
    const auto over = [&](float k, bool rows4) { return (rows4 ? 66.0f : 36.0f) + 80 * k; };
    const auto under = [&](float k, bool legend) {
        return 0.62f * 80 * k + (legend ? legend_gap + legend_h - 10 : 22.5f);
    };
    const auto size_for = [&](bool legend, bool rows4) {
        const float across = legend ? (wt - 34) / 230 : (wt - 34 - chips_w - 8) / 230;
        const float fixed = over(0, rows4) + under(0, legend);
        return std::clamp(std::fmin(across, (h - 12 - fixed) / (80 + 0.62f * 80)), 0.6f, 1.6f);
    };
    const bool legend = size_for(false, false) < 1.0f;
    bool rows4 = false;
    float k = size_for(legend, false);
    if (collide(k)) rows4 = true, k = size_for(legend, true);
    const float half_w = art::kPadW * art::kCell * k / 2 * p.ax, half_h = art::kPadH * art::kCell * k / 2;
    // The group in the box's middle: across (the controller alone, or with the chips to its right),
    // and down, by what it holds over and under the controller.
    const float group_w = legend ? 2 * half_w / p.ax : 2 * half_w / p.ax + 4 + chips_w;
    const float cx = x + std::fmax(17.0f, (wt - group_w) / 2) * p.ax + half_w;
    const float cy = y + (h - over(k, rows4) - under(k, legend)) / 2 + over(k, rows4);
    const ArtAnchors a = draw_dualsense(p, cx, cy, k, lit);
    // The shoulders: a chip a button over the controller, reaching in from it; the leaders down to each.
    const float top_y = cy - half_h;
    for (int i = 0; i < 4; ++i) {
        const bool left = i < 2, trigger = i == 1 || i == 3, on = (lit >> slot_of_row[i]) & 1;
        const float lx = cx + leader_x(i, k), ly = top_y - (rows4 ? 12.0f + 16 * (left ? (trigger ? 2 : 0) : (trigger ? 3 : 1))
                                                                     : (trigger ? 30.0f : 12.0f));
        const auto ends = art_chip(p, !left, left ? lx + 10 * p.ax : lx - 10 * p.ax, ly, bit_of_row[i], shoulder_text[i], on);
        art_leader(p, left ? ends.first : ends.second, ly, lx, a.y[slot_of_row[i]]);
    }
    // The face buttons: chips to the right with leaders, or the legend.
    const float stick_y = cy + half_h * 0.62f;  // in the curve between the grips
    if (!legend) {
        const float face_y = (a.y[art::kTriangle] + a.y[art::kCross]) / 2, fx = cx + half_w + 4 * p.ax;
        for (const auto& f : face) {
            const auto ends = art_chip(p, false, fx, face_y + f.dy, 0, tr(f.text), (lit >> f.slot) & 1);
            art_leader(p, ends.first, face_y + f.dy, a.x[f.slot], a.y[f.slot]);
        }
    } else {
        const float lw = legend_cols * col_w + (legend_cols - 1) * col_gap;
        const float x0 = std::fmax(x + 8 * p.ax, cx - lw / 2), ly0 = stick_y + legend_gap;
        for (int i = 0; i < 4; ++i) {
            const int col = i % legend_cols, row = i / legend_cols;
            art_chip(p, false, x0 + col * (col_w + col_gap), ly0 + row * 17.0f, face[i].bit, tr(face[i].text), (lit >> face[i].slot) & 1);
        }
    }
    // The sticks, below.
    const struct { int slot; const char* text; bool left; } sticks[] = {{art::kLstick, "Walk, Run", true}, {art::kRstick, "Look Around", false}};
    for (const auto& st : sticks) {
        art_chip(p, st.left, a.x[st.slot] + (st.left ? 8 : -8) * p.ax, stick_y, 0, tr(st.text), (lit >> st.slot) & 1);
        art_leader(p, a.x[st.slot], stick_y - 6.5f, a.x[st.slot], a.y[st.slot]);
    }
    // L3's action, under the left stick's, when it has one (or its row is chosen).
    if (l3_chip)
        art_chip(p, true, a.x[art::kLstick] + 8 * p.ax, stick_y + 16, OPENRAC_PAD_L3, tr(title_case(strafe::action_name(s.config.l3))),
                 (lit >> art::kLstick) & 1);
}
