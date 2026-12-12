// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): the drawn page, its
// plan across the picture, the overlay, and the page put in the menu.

#ifdef DEAD_AIM_PERF
// Measuring only, never in a release (-DDEAD_AIM_PERF; dev/bench/pad_perf.sh reads it): what the page asks
// of the overlay each frame and how long it takes to, a line every 120 frames to the file the
// environment's DEAD_AIM_PERF names. `switches`: how often it goes from one picture to another.
namespace perf {
const openrac_overlay* real = nullptr;
long rects = 0, texts = 0, images = 0, quads = 0, blends = 0, switches = 0, frames = 0;
double page_s = 0, tab_s = 0;
int last = -1;
void seen(int image) { switches += image != last, last = image; }
void rect(void* c, float x, float y, float w, float h, uint32_t col) { ++rects, seen(-2), real->rect(c, x, y, w, h, col); }
void text(void* c, float x, float y, float h, uint32_t col, const char* s_) { ++texts, seen(-3), real->text(c, x, y, h, col, s_); }
int set_blend(void* c, uint32_t b) { ++blends; return real->set_blend(c, b); }
void image(void* c, int i, float x, float y, float w, float h, float a, uint32_t col) { ++images, seen(i), real->image(c, i, x, y, w, h, a, col); }
void image_quad(void* c, int i, const float xy[8], const float uv[8], uint32_t col) { ++quads, seen(i), real->image_quad(c, i, xy, uv, col); }
}  // namespace perf
#endif

// ---------------------------------------------------------------------------------------------
// The page's tabs, drawn and put in the menu
// ---------------------------------------------------------------------------------------------

void build_tabs() {
    g_tabs = {{"Buttons", buttons_rows, visual_buttons}, {"Camera", camera_rows, visual_preview}, {"Gameplay", gameplay_rows, visual_preview}};
}

// The page drawn with the game's own menu art (mod interface 1.41 and newer, g_art): along the top
// its title in the corner and the tabs in the middle; under them a plan of two columns across the
// whole picture: on the left the tab's picture (the controller, or a live preview); on the right the
// options as cards (name and value) and what the value under the cursor does, with a slider's track
// for a slider; the buttons at the foot. Every panel is the game's models 229 (its fill) and 228 (its
// edge) nine-sliced, so edges are as thick on every panel.
void art_page(const Pen& p) {
    Pen measure = p;
    measure.dry = true;
    const float ax = p.ax;
    // Under the page, opaque over the whole picture: the port's own page (its frames, rows and hints)
    // and the world are drawn under the mod's, and must not show anywhere around or between the panels.
    p.rect(0, 0, 512, 448, 0x020A14FFu);

    const std::vector<Row> rows = g_tabs[g_tab].rows();
    const int nrows = static_cast<int>(rows.size());
    const int cursor = std::clamp(g_cursor, 0, std::max(0, nrows - 1));
    const float top = 36, bottom = 404, gutter = 6;
    // A button's row (by its setting): its button, drawn as the pad's icon for its label; else 0.
    const auto button_of = [](const Row& row) -> std::uint32_t {
        static constexpr std::uint32_t kBits[strafe::kShoulderCount] = {OPENRAC_PAD_L1, OPENRAC_PAD_L2, OPENRAC_PAD_R1, OPENRAC_PAD_R2};
        for (int i = 0; i < strafe::kShoulderCount; ++i) {
            if (row.key == strafe::kShoulderInfo[i].key) return kBits[i];
        }
        return row.key == "l3" ? OPENRAC_PAD_L3 : 0;
    };
    std::vector<std::vector<std::string>> row_values(rows.size());  // each row's choices, named once a frame
    for (int i = 0; i < nrows; ++i) row_values[i] = rows[i].choices ? rows[i].choices() : std::vector<std::string>{};
    // How wide the options' column has to be for its names and values at `ts` tall (for every value
    // they can take, so changing one moves nothing).
    const auto column_need = [&](float ts) {
        float need = 0;
        for (int i = 0; i < nrows; ++i) {
            float widest = 0;
            for (const std::string& v : row_values[i]) widest = std::fmax(widest, art_width(p, 0, ts, v));
            need = std::fmax(need, (button_of(rows[i]) != 0 ? 22 * ax : art_width(p, 0, ts, rows[i].label)) + widest);
        }
        return need + 70 * ax;
    };
    // The plan: the picture's box (v) on the left, the options' column (c) on the right, across the
    // whole picture whatever its shape (OpenRAC draws none narrower than 4:3). The column is 300 true
    // units wide while the box keeps 280 beside it; on a narrower picture the box gives way first,
    // down to that, then the column, down to what its options take.
    constexpr float kColumn = 300, kPictureMin = 280;
    const float room = 488 - gutter * ax;  // the box and the column together, across
    float cw = kColumn * ax;
    if (room - cw < kPictureMin * ax) cw = std::fmin(cw, std::fmax(column_need(11), room - kPictureMin * ax));
    const float cx = 500 - cw;
    const float vx = 12, vw = cx - gutter * ax - 12, vh = bottom - top;
    // The cards as tall as the list's share of the column takes, every row as tall as on the page's
    // longest tab (counted as the page opens: a tab's rows are as many however they are set), so what
    // the option does keeps room for its words and a slider's track.
    static int most_rows = 0;
    static double counted_at = -1;
    if (counted_at != g_page_opened) {
        counted_at = g_page_opened, most_rows = 0;
        for (int t = 0; t < tab_count(); ++t) {
            if (g_tabs[t].rows) most_rows = std::max(most_rows, static_cast<int>(g_tabs[t].rows().size()));
        }
    }
    const int most = std::max(most_rows, nrows);
    const float step = std::fmin(34.0f, ((bottom - top) * 0.7f - 16) / std::max(1, most));
    const float card_h = step - 5, list_y = top;
    // The header row, 6 to 32: our emblem and wordmark in its left corner (the title in the game's bold
    // font without it); the tabs in the page's middle, L1 and R1 at their ends.
    const std::string title = kPageName;
    float title_end = 12;
    if (g_art.header != 0) {
        const float hh = 22, k = hh / g_art.header_h;
        header_draw(p, 12, 8, k, ax, static_cast<float>(art_clock() - g_page_opened));
        title_end = 12 + (kHeaderScanR + 6.0f) * k * ax + art_width(p, 0, 7.0f, "v" DEAD_AIM_VERSION);
    } else {
        const float title_w = art_width(p, 2, 14, title) + 56 * ax;
        art_plate(p, 12, 8, title_w, 22, false);
        art_text(p, 2, 12 + 28 * ax, 13, 14, kArtText, title);
        title_end = 12 + title_w;
    }
    {
        const int tabs = tab_count();
        const float l1w = button_icon(measure, 0, 0, 12, OPENRAC_PAD_L1), r1w = button_icon(measure, 0, 0, 12, OPENRAC_PAD_R1);
        float name_w = 0;
        for (int t = 0; t < tabs; ++t) name_w = std::fmax(name_w, art_width(p, 0, 11, tr(g_tabs[t].name)));
        // Each tab as wide as the widest name asks, to 100 units; all in the page's middle where the
        // title leaves the room, else in the middle of what it leaves.
        const float gap = 4 * ax, ends = l1w + r1w + 12 * ax, room = 500 - (title_end + 10 * ax);
        const float tw = std::clamp((room - ends - gap * (tabs - 1)) / tabs, name_w + 14 * ax, std::fmax(name_w + 30 * ax, 100 * ax));
        const float all = ends + tabs * tw + gap * (tabs - 1);
        const float tx = std::fmax(256 - all / 2, std::fmin(title_end + 10 * ax, 500 - all)), ty = 8;
        button_icon(p, tx, ty + 5, 12, OPENRAC_PAD_L1);
        button_icon(p, tx + all - r1w, ty + 5, 12, OPENRAC_PAD_R1);
        for (int t = 0; t < tabs; ++t) {
            const float x = tx + l1w + 6 * ax + t * (tw + gap);
            const bool on = t == g_tab;
            art_plate(p, x, ty, tw, 22, on);
            const std::string name = tr(g_tabs[t].name);
            art_text(p, 0, x + tw / 2 - art_width(p, 0, 11, name) / 2, ty + 6, 11, on ? kArtText : kArtTextDim, name);
        }
    }
    // The picture.
    art_panel(p, vx, top, vw, vh, 0x2558A0D8u, 90);
#ifdef DEAD_AIM_PERF
    const auto tab_t0 = std::chrono::steady_clock::now();
#endif
    if (g_tabs[g_tab].draw != nullptr) g_tabs[g_tab].draw(p, vx, top, vw, vh, rows, cursor);
#ifdef DEAD_AIM_PERF
    perf::tab_s += std::chrono::duration<double>(std::chrono::steady_clock::now() - tab_t0).count();
#endif

    // The options: their panel as tall on every tab as the longest tab's rows take, so the panel under
    // it (what the value does) keeps one place and one size from tab to tab.
    const float list_h = 16 + most * step;
    art_panel(p, cx, list_y, cw, list_h);
    float ts = 11.0f;  // as large as the longest name and value take
    while (ts > 8.0f && column_need(ts) > cw) ts -= 0.5f;
    for (int i = 0; i < nrows; ++i) {
        const Row& row = rows[i];
        const bool on = i == cursor;
        const float x0 = cx + 10 * ax, w = cw - 20 * ax, y0 = list_y + 8 + i * step;
        art_panel(p, x0, y0, w, card_h, on ? kArtLit : kArtDeep, std::fmin(26.0f, card_h), on ? kArtSelect : kArtEdge, false);
        const float line_y = y0 + card_h / 2 - ts * 0.45f;
        if (const std::uint32_t bit = button_of(row)) {
            button_icon(p, x0 + 10 * ax, line_y - 1.5f, 12, bit, on);
        } else {
            art_text(p, 0, x0 + 10 * ax, line_y, ts, row.off ? kArtTextOff : on ? kArtText : kArtTextDim, row.label);
        }
        const std::vector<std::string>& values = row_values[i];
        if (values.empty()) continue;
        const int v = std::clamp(row.current(), 0, static_cast<int>(values.size()) - 1);
        const float right = x0 + w - (on ? 18 : 10) * ax, vw_ = art_width(p, 0, ts, values[v]);
        art_text(p, 0, right - vw_, line_y, ts, row.off ? kArtTextOff : on ? kArtOrange : kArtText, values[v]);
        if (on && values.size() > 1) {
            p.shape(75, right - vw_ - 9 * ax, line_y + ts * 0.43f - 4, 4.5f * ax, 8, kArtOrange);
            p.shape(74, right + 4 * ax, line_y + ts * 0.43f - 4, 4.5f * ax, 8, kArtOrange);
        }
    }
    // What the value under the cursor does.
    const float ix = cx, iy = list_y + list_h + gutter;
    const float iw = cw, ih = bottom - iy;
    art_panel(p, ix, iy, iw, ih);
    if (cursor < nrows) {
        const Row& row = rows[cursor];
        const std::vector<std::string>& values = row_values[cursor];
        const float x0 = ix + 14 * ax, text_w = iw - 28 * ax;
        float yy = iy + 12;
        if (!values.empty()) {
            art_text(p, 0, x0, yy, 12, kArtOrange, values[std::clamp(row.current(), 0, static_cast<int>(values.size()) - 1)]);
            yy += 21;
        }
        const bool track = row.slider && values.size() > 1;
        // Its words as large as fit above the slider (a longer language's in smaller letters).
        const float room = iy + ih - (track ? 40 : 8) - yy;
        float th = 10.5f;
        std::vector<std::string> lines = art_wrap(p, 0, th, row.help, text_w);
        while (th > 8.0f && (lines.size() - 1) * th * (15.0f / 10.5f) + th * (12.0f / 10.5f) > room) {
            th -= 0.5f;
            lines = art_wrap(p, 0, th, row.help, text_w);
        }
        for (const std::string& line : lines) {
            if (yy + th * (12.0f / 10.5f) > iy + ih - (track ? 40 : 8)) break;
            art_text(p, 0, x0, yy, th, kArtText, line);
            yy += th * (15.0f / 10.5f);
        }
        if (track) {
            // The slider: its track, the place set lit, the named settings marked and labeled.
            const int n = static_cast<int>(values.size()), v = std::clamp(row.current(), 0, n - 1);
            const float tx0 = x0 + 6 * ax, tw = text_w - 12 * ax, ty = iy + ih - 34;
            const auto at_ = [&](int i) { return tx0 + tw * i / static_cast<float>(n - 1); };
            p.shape(156, tx0, ty, tw, 5, kArtDeep, 0.1f);
            p.shape(156, tx0, ty, std::fmax(1.0f, at_(v) - tx0), 5, kArtOrange, 0.1f);
            p.shape(157, tx0, ty, tw, 5, kArtEdge, 0.1f);
            // Their names as large as all of them take side by side (a longer language's in smaller letters).
            float ms = 8.5f;
            const auto names_wide = [&](float size) {
                float wide = 0;
                for (const auto& [i, name] : row.marks) {
                    if (i >= 0 && i < n && !name.empty()) wide += art_width(p, 1, size, tr(name)) + 4 * ax;
                }
                return wide - 4 * ax;
            };
            while (ms > 6.5f && names_wide(ms) > text_w) ms -= 0.25f;
            float free_from = x0;  // where the next name may start (each kept clear of the one before)
            for (const auto& [i, name] : row.marks) {
                if (i < 0 || i >= n) continue;
                p.hair(at_(i) - 0.5f * ax, ty - 3, 1.0f * ax, 11, i == v ? kArtOrange : kArtBright);
                if (name.empty()) continue;  // (a tick alone)
                const std::string mark = tr(name);
                const float mw = art_width(p, 1, ms, mark);
                const float mx = std::clamp(at_(i) - mw / 2, free_from, std::fmax(free_from, x0 + text_w - mw));
                art_text(p, 1, mx, ty + 11, ms, i == v ? kArtOrange : kArtTextDim, mark);
                free_from = mx + mw + 4 * ax;
            }
            p.sprite(g_art.dot, at_(v), ty + 2.5f, 9, 9, 0, kArtSelect);
        }
    }
    // The buttons.
    art_panel(p, 12, bottom + gutter, 488, 442 - bottom - gutter, kArtDeep, 50);
    using Prompts = std::vector<std::pair<std::vector<std::uint32_t>, std::string>>;
    const Prompts items = g_confirm ? Prompts{{{OPENRAC_PAD_CROSS}, tr("Restore")}, {{OPENRAC_PAD_CIRCLE}, tr("Cancel")}}
                                    : Prompts{{{OPENRAC_PAD_CROSS}, tr("Change")}, {{OPENRAC_PAD_L1, OPENRAC_PAD_R1}, tr("Tabs")},
                                              {{OPENRAC_PAD_SQUARE}, tr("Defaults")}, {{OPENRAC_PAD_TRIANGLE}, tr("Back")}};
    float total = 0;
    for (const auto& it : items) {
        for (std::uint32_t b : it.first) total += button_icon(measure, 0, 0, 12, b) + 2 * ax;
        total += art_width(p, 0, 10, it.second) + 26 * ax;
    }
    float fx = 256 - (total - 26 * ax) / 2;
    for (const auto& it : items) {
        for (std::uint32_t b : it.first) fx += button_icon(p, fx, bottom + gutter + 10, 12, b) + 2 * ax;
        art_text(p, 0, fx + 3 * ax, bottom + gutter + 11, 10, kArtText, it.second);
        fx += art_width(p, 0, 10, it.second) + 26 * ax;
    }
    // Restore Defaults asked: its panel over the page, the page dimmed under it.
    if (g_confirm) {
        p.rect(0, 0, 512, bottom, 0x020A14B4u);
        const float w = 300 * ax, h = 84, x = 256 - w / 2, y = 168;
        art_panel(p, x, y, w, h);
        const std::string title = tr("Restore Defaults"), body = tr("Every Dead Aim setting goes back to its default.");
        art_text(p, 0, 256 - art_width(p, 0, 13, title) / 2, y + 14, 13, kArtOrange, title);
        float yy = y + 38;
        for (const std::string& line : art_wrap(p, 0, 10.5f, body, w - 32 * ax)) {
            art_text(p, 0, 256 - art_width(p, 0, 10.5f, line) / 2, yy, 10.5f, kArtText, line);
            yy += 15;
        }
    }
}

// The page is drawn where it can be in full: the game's font and menu art read as expected (and the
// overlay taken). Anywhere else, the text pages.
bool page_drawn() {
#ifdef DEAD_AIM_TEST_CLOCK
    if (std::getenv("DEAD_AIM_TEST_TEXT") != nullptr) return false;  // (test builds: the text pages, for pictures of them)
#endif
    return g_fancy && g_font.ok && g_art.ok;
}

void menu_overlay(void*, const openrac_overlay* o) {
    if (!g_drawn || g_shown != -1 || o == nullptr || o->rect == nullptr || o->text == nullptr) return;
    if (o->size < offsetof(openrac_overlay, phase) + sizeof(uint32_t) || o->phase != OPENRAC_OVERLAY_MENU) return;
    if (g_tab >= tab_count()) g_tab = 0;
    if (g_tab < 0 || g_tab >= tab_count()) return;
#ifdef DEAD_AIM_TEST_CLOCK
    ++g_test_frames;
#endif
    const LangScope lang(game_lang(*s.mod));  // the page in the game's own language
#ifdef DEAD_AIM_PERF
    perf::real = o;
    openrac_overlay counted = *o;
    counted.rect = perf::rect, counted.text = perf::text, counted.set_blend = perf::set_blend, counted.image = perf::image, counted.image_quad = perf::image_quad;
    perf::last = -1;
    const auto t0 = std::chrono::steady_clock::now();
    const Pen pc(&counted);
    if (pc.art) art_page(pc);
    perf::page_s += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    if (++perf::frames % 120 == 0) {
        if (const char* path = std::getenv("DEAD_AIM_PERF")) {
            if (std::FILE* f = std::fopen(path, "a")) {
                const double n = 120.0;
                std::fprintf(f, "tab %d row %d: page %.3f ms (tab picture %.3f ms), rects %.0f texts %.0f images %.0f quads %.0f blends %.0f switches %.0f, models %.1f in %.3f ms (outlines %.3f ms)\n",
                             g_tab, g_cursor, perf::page_s / n * 1e3, perf::tab_s / n * 1e3, perf::rects / n, perf::texts / n, perf::images / n, perf::quads / n, perf::blends / n,
                             perf::switches / n, perf::meshes / n, perf::mesh_s / n * 1e3, perf::outline_s / n * 1e3);
                std::fclose(f);
            }
        }
        perf::rects = perf::texts = perf::images = perf::quads = perf::blends = perf::switches = perf::meshes = 0, perf::page_s = perf::tab_s = perf::mesh_s = perf::outline_s = 0;
    }
    return;
#endif
    const Pen p(o);
    if (!p.art) return;
    pack_text_size(p.px_y * Pen::texel_for(0, 12.3f));  // (its rows' text)
    art_page(p);
}

void add_page(openrac::Mod& mod) {
    if (!mod.has_pause_items()) {
        mod.warn("this OpenRAC has no pause menu items: set Dead Aim's settings in the launcher");
        return;
    }
    try {
        build_tabs();
        // Triangle comes to the page (OPENRAC_UI_BACK) rather than closing it: the page's own Restore
        // Defaults confirm takes it as Cancel; otherwise the page goes back as the game's do (on_main).
        g_main = mod.ui_page([](const openrac::UiPage& page, const openrac::UiEvent& event) { on_main(page, event); }, OPENRAC_UI_OWN_BACK);
        text_add_pages(mod);
        try {
            mod.ui_pause_item(kPageName, g_main);
        } catch (const openrac::Error& e) {
            // The pause menu's Options page has two rows for the mods (OPENRAC_UI_PAUSE_ITEMS_MAX), and
            // OpenRAC's built-in keyboard and mouse always takes one: with another mod's page there first
            // (Steam Deck Pack's, Multiplayer's), the page goes on the title's main menu, under Options.
            mod.ui_main_item(OPENRAC_UI_OPTIONS, kPageName, g_main);
            mod.info(std::string("the pause menu's rows for mods are taken (") + e.what() + "): Dead Aim's page is on the title menu, under Options");
        }
        s.has_page = true;
        show_page();
    } catch (const openrac::Error& e) {
        mod.warn(std::string("no menu page (") + e.what() + "): set Dead Aim's settings in the launcher");
    }
}
