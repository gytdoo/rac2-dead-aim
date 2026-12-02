// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): the drawn page, its
// plan across the picture, the overlay, and the page put in the menu.

// ---------------------------------------------------------------------------------------------
// The page's tabs, drawn and put in the menu
// ---------------------------------------------------------------------------------------------

void build_tabs() {
    g_tabs = {{"Buttons", buttons_rows, visual_buttons}, {"Camera", camera_rows, visual_camera}};
    for (const Tab& tab : own_tabs()) g_tabs.push_back(tab);  // (older OpenRAC)
}

// The page drawn with the game's own menu art (OpenRAC 1.41 and newer, g_art), on a plan of two
// columns across the whole picture: on the left the tab's picture (the controller, or the Camera
// tab's live preview) under the page's title; on the right the tabs, the options as cards (name and
// value) and what the value under the cursor does, with a slider's track for a slider; the buttons at
// the foot. Every panel is the game's models 229 (its fill) and 228 (its edge) nine-sliced, so edges
// are as thick on every panel.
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
    const auto is_shoulder = [](const std::string& l) { return l == "L1" || l == "L2" || l == "R1" || l == "R2" || l == "L3"; };
    const auto values_of = [](const Row& row) { return row.choices ? row.choices() : std::vector<std::string>{}; };
    // How wide the options' column has to be for its names and values at `ts` tall (for every value
    // they can take, so changing one moves nothing), and for the tabs over it.
    const auto column_need = [&](float ts) {
        float need = 0;
        for (const Row& row : rows) {
            float widest = 0;
            for (const std::string& v : values_of(row)) widest = std::fmax(widest, art_width(p, 0, ts, v));
            need = std::fmax(need, (is_shoulder(row.label) ? 22 * ax : art_width(p, 0, ts, row.label)) + widest);
        }
        float tabs = button_icon(measure, 0, 0, 12, OPENRAC_PAD_L1) + button_icon(measure, 0, 0, 12, OPENRAC_PAD_R1) + 12 * ax;
        for (int t = 0; t < tab_count(); ++t) tabs += art_width(p, 0, 11, tr(g_tabs[t].name)) + 24 * ax;
        return std::fmax(need + 70 * ax, tabs);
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
    // The cards as tall as the list's share of the column takes (most a tab has: 8), so what the
    // option does keeps room for its words and a slider's track.
    // Every row as tall as on the page's longest tab (Standard's Camera tab, a row alone, keeps the
    // height it has among the others).
    int most = nrows;
    for (const Tab& t : g_tabs) {
        if (t.rows && (!t.own || !openrac_input())) most = std::max(most, static_cast<int>(t.rows().size()));  // the tabs shown
    }
    const float step = std::fmin(34.0f, ((bottom - top) * 0.7f - 16) / std::max(1, most));
    const float card_h = step - 5, list_y = top;
    // The title, over the picture; the tabs, over the options (L1 and R1 at their ends).
    const std::string title = kPageName;
    // The header row, 6 to 32: our emblem and wordmark over the picture (the title in the game's bold
    // font without it).
    if (g_art.header != 0) {
        const float hh = 26, hw = hh * g_art.header_w / static_cast<float>(g_art.header_h) * ax;
        header_draw(p, vx + vw / 2 - hw / 2, 6, hh / g_art.header_h, ax, art_clock() - g_page_opened);
    } else {
        const float title_w = art_width(p, 2, 14, title) + 56 * ax, title_x = vx + vw / 2 - title_w / 2;
        art_plate(p, title_x, 8, title_w, 22, false);
        art_text(p, 2, vx + vw / 2 - art_width(p, 2, 14, title) / 2, 13, 14, kArtText, title);
    }
    {
        const float tx = cx, ty = 8;
        const int tabs = tab_count();
        const float l1w = button_icon(measure, 0, 0, 12, OPENRAC_PAD_L1), r1w = button_icon(measure, 0, 0, 12, OPENRAC_PAD_R1);
        const float x0 = tx + l1w + 6 * ax, x1 = tx + cw - r1w - 6 * ax, tw = (x1 - x0 - 4 * ax * (tabs - 1)) / tabs;
        button_icon(p, tx, ty + 5, 12, OPENRAC_PAD_L1);
        button_icon(p, tx + cw - r1w, ty + 5, 12, OPENRAC_PAD_R1);
        for (int t = 0; t < tabs; ++t) {
            const float x = x0 + t * (tw + 4 * ax);
            const bool on = t == g_tab;
            art_plate(p, x, ty, tw, 22, on);
            const std::string name = tr(g_tabs[t].name);
            art_text(p, 0, x + tw / 2 - art_width(p, 0, 11, name) / 2, ty + 6, 11, on ? kArtText : kArtTextDim, name);
        }
    }
    // The picture.
    art_panel(p, vx, top, vw, vh, 0x2558A0D8u, 90);
    if (g_tabs[g_tab].draw != nullptr) g_tabs[g_tab].draw(p, vx, top, vw, vh, cursor);

    // The options.
    const float list_h = 16 + nrows * step;
    art_panel(p, cx, list_y, cw, list_h);
    float ts = 11.0f;  // as large as the longest name and value take
    while (ts > 8.0f && column_need(ts) > cw) ts -= 0.5f;
    for (int i = 0; i < nrows; ++i) {
        const Row& row = rows[i];
        const bool on = i == cursor;
        const float x0 = cx + 10 * ax, w = cw - 20 * ax, y0 = list_y + 8 + i * step;
        art_panel(p, x0, y0, w, card_h, on ? kArtLit : kArtDeep, std::fmin(26.0f, card_h), on ? kArtSelect : kArtEdge, false);
        const float line_y = y0 + card_h / 2 - ts * 0.45f;
        if (is_shoulder(row.label)) {
            const std::uint32_t bit = row.label == "L1" ? OPENRAC_PAD_L1 : row.label == "L2" ? OPENRAC_PAD_L2
                                      : row.label == "R1" ? OPENRAC_PAD_R1 : row.label == "R2" ? OPENRAC_PAD_R2 : OPENRAC_PAD_L3;
            button_icon(p, x0 + 10 * ax, line_y - 1.5f, 12, bit, on);
        } else {
            art_text(p, 0, x0 + 10 * ax, line_y, ts, row.off ? kArtTextOff : on ? kArtText : kArtTextDim, row.label);
        }
        const std::vector<std::string> values = values_of(row);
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
        const std::vector<std::string> values = values_of(row);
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
            // The slider: its track, the place set lit, the named settings marked and labelled.
            const int n = static_cast<int>(values.size()), v = std::clamp(row.current(), 0, n - 1);
            const float tx0 = x0 + 6 * ax, tw = text_w - 12 * ax, ty = iy + ih - 34;
            const auto at_ = [&](int i) { return tx0 + tw * i / static_cast<float>(n - 1); };
            p.shape(156, tx0, ty, tw, 5, kArtDeep, 0.1f);
            p.shape(156, tx0, ty, std::fmax(1.0f, at_(v) - tx0), 5, kArtOrange, 0.1f);
            p.shape(157, tx0, ty, tw, 5, kArtEdge, 0.1f);
            std::vector<std::pair<int, std::string>> marks = row.marks;
            if (marks.empty()) {
                for (int i = 0; i < n; ++i) {
                    if (!std::any_of(values[i].begin(), values[i].end(), [](char ch) { return std::isdigit(static_cast<unsigned char>(ch)); }))
                        marks.emplace_back(i, values[i]);
                }
            }
            float free_from = x0;  // where the next name may start (each kept clear of the one before)
            for (const auto& [i, name] : marks) {
                if (i < 0 || i >= n) continue;
                p.rect(at_(i) - 0.5f * ax, ty - 3, 1.0f * ax, 11, i == v ? kArtOrange : kArtBright);
                if (name.empty()) continue;  // (a tick alone)
                const std::string mark = tr(name == "Up Your Arsenal" ? "UYA" : name);
                const float mw = art_width(p, 1, 8.5f, mark);
                const float mx = std::clamp(at_(i) - mw / 2, free_from, std::fmax(free_from, x0 + text_w - mw));
                art_text(p, 1, mx, ty + 11, 8.5f, i == v ? kArtOrange : kArtTextDim, mark);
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

// The page is drawn where it can be in full: OpenRAC 1.41 and newer, the game's font and menu art
// read as expected, and OpenRAC's own mouse and gyro (the mod's own have their tabs on the text
// pages). Anywhere else, the text pages.
bool page_drawn() { return g_fancy && g_font.ok && g_art.ok && openrac_input(); }

void menu_overlay(void*, const openrac_overlay* o) {
    if (!g_drawn || g_asking || g_shown != -1 || o == nullptr || o->rect == nullptr || o->text == nullptr) return;
    if (o->size < offsetof(openrac_overlay, phase) + sizeof(uint32_t) || o->phase != OPENRAC_OVERLAY_MENU) return;
    if (g_tab >= tab_count()) g_tab = 0;
    if (g_tab < 0 || g_tab >= tab_count()) return;
#ifdef DEAD_AIM_TEST_CLOCK
    ++g_test_frames;
#endif
    const LangScope lang(game_lang(*s.mod));  // the page in the game's own language
    const Pen p(o);
    if (p.art) art_page(p);
}

void add_page(openrac::Mod& mod) {
    if (!mod.has_pause_items()) {
        mod.warn("this OpenRAC has no pause menu items: set the controls in the launcher");
        return;
    }
    try {
        build_tabs();
        // Triangle comes to the page (OPENRAC_UI_BACK) rather than closing it: the page's own Restore
        // Defaults confirm takes it as Cancel; otherwise the page goes back as the game's do (on_main).
        g_main = mod.ui_page([](const openrac::UiPage& page, const openrac::UiEvent& event) { on_main(page, event); }, OPENRAC_UI_OWN_BACK);
        text_add_pages(mod);
        mod.ui_pause_item(kPageName, g_main);
        s.has_page = true;
        show_page();
    } catch (const openrac::Error& e) {
        mod.warn(std::string("no pause menu page (") + e.what() + "): set the controls in the launcher");
    }
}
