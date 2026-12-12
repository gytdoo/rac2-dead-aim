// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): the keyboard and mouse
// as a hologram, for a player on OpenRAC's keyboard controls. The Buttons tab's picture: the keys
// played with (OpenRAC's binds), the rest of the keyboard faded away at its sides, the mouse beside
// them; a label a key, as the controller's are. The Camera and Gameplay tabs': the same small in
// their corner, its keys pressed and its mouse moved as the preview plays.

// ---------------------------------------------------------------------------------------------
// What is played with: OpenRAC's binds, on the keyboard's keys and the mouse's buttons
// ---------------------------------------------------------------------------------------------

// The keys and buttons that do one thing, as a label shows them: the pad's control they press in
// play (OpenRAC's kbm.hpp buttons_for), what that does, and their parts on each model.
struct KeysEntry {
    int control;        // -1: Walk (the moves made slow), none of the pad's
    const char* text;   // nullptr: a shoulder's, its action as Dead Aim has it set
    int shoulder;       // 0 to 3 (L1 L2 R1 R2), or -1
    std::vector<int> keys, buttons;  // the keyboard's parts, the mouse's
    // The names its label shows itself, as the port's icons have them (the keys are named on the
    // keyboard): a key the model has not (an ISO keyboard's own), the wheel's turns.
    std::vector<std::string> key_caps, button_caps;
};

// The rig: the keyboard, the keys shown of it, the mouse beside them.
struct KeysRig {
    std::vector<KeysEntry> entries;
    int moves[4] = {-1, -1, -1, -1};  // the moves' first keys: forward, left, back, right
    std::vector<std::pair<int, std::string>> legends;  // the keys played with, each with its name
    float top_w[padmesh::kPartMax] = {};               // a key's top's width (millimeters)
    const padmesh::Mesh* mouse = &padmesh::mouse::kMesh;
    PadFade fade;
    V3 mouse_at{0, 0, 0};  // the mouse's place, in the keyboard's millimeters
    bool mouse_left = false;
    float x0 = 0, x1 = 0;  // the rig's reach across, keyboard millimeters (the mouse in it)
    // A narrow picture's: the mouse before the keys shown, at their end on its side; the rig's reach
    // across and from the mouse's front to the keyboard's back.
    V3 mouse_front{0, 0, 0};
    float fx0 = 0, fx1 = 0, fy0 = 0, fy1 = 0;
    std::string made_from[kKbmCount];
    bool made = false;
};

int part_named(const padmesh::Mesh& mesh, const std::string& name) {
    if (mesh.names == nullptr) return -1;
    for (int i = padmesh::kControlCount; i < mesh.part_count; ++i) {
        if (name == mesh.names[i]) return i;
    }
    return -1;
}

std::vector<std::string> bind_names(const std::string& binds) {
    std::vector<std::string> out;
    std::string name;
    for (const char c : binds + ",") {
        if (c == ',' || c == ' ') {
            if (!name.empty()) out.push_back(name);
            name.clear();
        } else {
            name += c;
        }
    }
    return out;
}

const KeysRig& keys_rig() {
    static KeysRig rig;
    bool same = rig.made;
    for (int i = 0; i < kKbmCount && same; ++i) same = rig.made_from[i] == kbm_bind(i);
    if (same) return rig;
    rig = KeysRig{};
    rig.made = true;
    for (int i = 0; i < kKbmCount; ++i) rig.made_from[i] = kbm_bind(i);
    const padmesh::Mesh& kb = padmesh::keyboard::kMesh;
    const padmesh::Mesh& mouse = padmesh::mouse::kMesh;
    static const struct { int control; const char* text; int shoulder; int actions[4]; int count; } kEntries[] = {
        {padmesh::kLStick, "Move", -1, {kKbmForward, kKbmLeft, kKbmBack, kKbmRight}, 4},
        {-1, "Walk", -1, {kKbmWalk}, 1},
        {padmesh::kCross, "Jump", -1, {kKbmJump}, 1},
        {padmesh::kCircle, "Fire", -1, {kKbmFire}, 1},
        {padmesh::kSquare, "Wrench", -1, {kKbmWrench}, 1},
        {padmesh::kTriangle, "Quick Select", -1, {kKbmQuickSelect}, 1},
        {padmesh::kL1, nullptr, 0, {kKbmFirstPerson, kKbmAim}, 2},
        {padmesh::kL2, nullptr, 1, {kKbmStrafe}, 1},
        {padmesh::kR1, nullptr, 2, {kKbmCrouch}, 1},
        {padmesh::kR2, nullptr, 3, {kKbmR2}, 1}};
    float lo = 1e9f, hi = -1e9f, move_x = 0;
    int moves = 0;
    for (const auto& e : kEntries) {
        KeysEntry entry{e.control, e.text, e.shoulder, {}, {}, {}, {}};
        for (int a = 0; a < e.count; ++a) {
            std::vector<std::string> names = bind_names(kbm_bind(e.actions[a]));
            // (The moves: each one's first key, as the keys of one hand.)
            if (e.control == padmesh::kLStick && names.size() > 1) names.resize(1);
            for (const std::string& name : names) {
                const bool wheel = name.rfind("Wheel", 0) == 0, on_mouse = wheel || name.rfind("Mouse", 0) == 0;
                const int part = on_mouse ? part_named(mouse, wheel ? std::string("MouseMiddle") : name) : part_named(kb, name);
                std::vector<int>& parts = on_mouse ? entry.buttons : entry.keys;
                std::vector<std::string>& caps = on_mouse ? entry.button_caps : entry.key_caps;
                const std::string cap = key_name(name);
                if (part < 0 || wheel) {
                    if (std::find(caps.begin(), caps.end(), cap) == caps.end()) caps.push_back(cap);
                }
                if (part >= 0 && std::find(parts.begin(), parts.end(), part) == parts.end()) {
                    parts.push_back(part);
                    if (!on_mouse) {
                        bool named = false;
                        for (const auto& l : rig.legends) named = named || l.first == part;
                        if (!named) rig.legends.push_back({part, cap});
                    }
                }
                if (e.control == padmesh::kLStick && !on_mouse && part >= 0) {
                    rig.moves[a] = part;
                    move_x += kb.parts[part].pivot[0], ++moves;
                }
                if (!on_mouse && part >= 0) lo = std::fmin(lo, kb.parts[part].pivot[0]), hi = std::fmax(hi, kb.parts[part].pivot[0]);
            }
        }
        rig.entries.push_back(entry);
    }
    // Each key's top's width, for its name on it.
    {
        static float lo_x[padmesh::kPartMax], hi_x[padmesh::kPartMax];
        for (int i = 0; i < padmesh::kPartMax; ++i) lo_x[i] = 1e9f, hi_x[i] = -1e9f;
        for (int i = 0; i < kb.line_count; ++i) {  // (each key's top's edge is its one line)
            const padmesh::Line& ln = kb.lines[i];
            if (ln.part == padmesh::kBody) continue;
            for (int j = ln.first; j < ln.first + ln.count; ++j) {
                lo_x[ln.part] = std::fmin(lo_x[ln.part], kb.line_pts[j][0] * kb.unit), hi_x[ln.part] = std::fmax(hi_x[ln.part], kb.line_pts[j][0] * kb.unit);
            }
        }
        for (int i = 0; i < padmesh::kPartMax; ++i) rig.top_w[i] = hi_x[i] > lo_x[i] ? hi_x[i] - lo_x[i] : 0.0f;
    }
    // The keys shown: from the leftmost played with to the rightmost, a little more each side.
    constexpr float kU = 19.05f, kEdge = 22.5f * kU / 2 + 9.0f;  // (a key's pitch; the case's edge)
    if (lo > hi) lo = -8 * kU, hi = -4 * kU;
    rig.fade = PadFade{lo - 0.6f * kU, hi + 0.6f * kU, 1.3f * kU};
    lo = std::fmax(rig.fade.x0 - 0.4f * rig.fade.soft, -kEdge), hi = std::fmin(rig.fade.x1 + 0.4f * rig.fade.soft, kEdge);
    // The mouse on the side away from the moves (the hand that moves keeps to its half of the
    // letters: the left's, A to G, or the right's), clear of the keys shown.
    rig.mouse_left = moves > 0 && move_x / moves > -3.75f * kU;
    rig.mouse = rig.mouse_left ? &padmesh::mouse_left::kMesh : &padmesh::mouse::kMesh;
    constexpr float kMouseHalf = 31.0f, kGap = 18.0f;
    const float mx = rig.mouse_left ? lo - kGap - kMouseHalf : hi + kGap + kMouseHalf;
    rig.mouse_at = {mx, -12.0f, 0.0f};
    rig.x0 = std::fmin(lo, mx - kMouseHalf), rig.x1 = std::fmax(hi, mx + kMouseHalf);
    constexpr float kBack = 3.25f * kU + 9.0f, kMouseLong = 59.5f;  // (the case's back edge from its middle; half the mouse's length)
    rig.mouse_front = {rig.mouse_left ? lo + kMouseHalf + 6 : hi - kMouseHalf - 6, -kBack - 10 - kMouseLong, 0.0f};
    rig.fx0 = lo, rig.fx1 = hi, rig.fy0 = rig.mouse_front.y - kMouseLong, rig.fy1 = kBack;
    return rig;
}

// The parts' lights and presses as the pad's controls are lit and held (and the moves as the left
// stick is pushed). `lit` and `held`: by the pad's control.
void keys_aim(const KeysRig& rig, const float* lit, const bool* held, float stick_x, float stick_y, bool stick_on, float* key_lit,
              float* key_down, float* button_lit, float* button_down) {
    for (int i = 0; i < padmesh::kPartMax; ++i) key_lit[i] = key_down[i] = button_lit[i] = button_down[i] = 0;
    for (const KeysEntry& e : rig.entries) {
        if (e.control < 0) continue;
        const float l = lit[e.control];
        const bool d = held[e.control];
        for (const int k : e.keys) key_lit[k] = std::fmax(key_lit[k], l), key_down[k] = std::fmax(key_down[k], d ? 1.0f : 0.0f);
        for (const int b : e.buttons) button_lit[b] = std::fmax(button_lit[b], l), button_down[b] = std::fmax(button_down[b], d ? 1.0f : 0.0f);
    }
    if (!stick_on) return;
    const bool way[4] = {stick_y > 0.35f, stick_x < -0.35f, stick_y < -0.35f, stick_x > 0.35f};  // forward, left, back, right
    for (int i = 0; i < 4; ++i) {
        if (rig.moves[i] >= 0 && way[i]) key_down[rig.moves[i]] = 1;
    }
}

// A label with its keys on keycaps (as a key's button icon is drawn) before its text; its ends.
std::pair<float, float> keys_chip(const Pen& p, bool left_side, float x, float y, const std::vector<std::string>& caps, const std::string& text, bool lit) {
    const float h = 13, th = 8.5f, cap_h = 11;
    Pen measure = p;
    measure.dry = true;
    float iw = 0;
    for (const std::string& c : caps) iw += keycap_icon(measure, 0, 0, cap_h, c) + 2 * p.ax;
    if (!caps.empty()) iw += 1 * p.ax;
    const float w = 8 * p.ax + iw + art_width(p, 0, th, text) + 8 * p.ax;
    const float x0 = left_side ? x - w : x;
    p.shape(189, x0, y - h / 2, w, h, lit ? kArtLit : 0x0A2848E8u);
    p.shape(190, x0, y - h / 2, w, h, lit ? kArtOrange : kArtEdge);
    float cx = x0 + 6 * p.ax;
    for (const std::string& c : caps) cx += keycap_icon(p, cx, y - cap_h / 2, cap_h, c, lit) + 2 * p.ax;
    if (!caps.empty()) cx += 1 * p.ax;
    else cx += 2 * p.ax;
    art_text(p, 0, cx, y - th / 2, th, lit ? kArtOrange : kArtText, text);
    return {x0, x0 + w};
}

// The keys played with named on their tops (as a keyboard's own legends), `k` true units a
// millimeter, `show` of their light.
void keys_legends(const BoxPen& box, const KeysRig& rig, const PadShot& shot, float k, float show) {
    if (show < 0.02f) return;
    const Pen& p = box.p;
    const std::uint32_t alpha = static_cast<std::uint32_t>(235 * show);
    for (const auto& [part, name] : rig.legends) {
        // (The arrows' a triangle their way, as their own keys show it: the font's ^ is the pad's
        // Triangle.)
        const int way = name == "UP" ? 0 : name == "RIGHT" ? 1 : name == "DOWN" ? 2 : name == "LEFT" ? 3 : -1;
        if (way >= 0) {
            const float r = std::fmin(3.0f, 4.0f * k * 0.5f), cx = shot.x[part], cy = shot.y[part] - 0.5f * k;
            if (r < 1.0f) continue;
            static const float kTip[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
            const float tx = kTip[way][0], ty = kTip[way][1];  // (the tip's way; the base across it)
            const BoxPoint q[3] = {{cx + tx * r * p.ax, cy + ty * r, 0.5f, 0.5f},
                                   {cx + (-tx * 0.6f - ty * 0.9f) * r * p.ax, cy + (-ty * 0.6f + tx * 0.9f) * r, 0.5f, 0.5f},
                                   {cx + (-tx * 0.6f + ty * 0.9f) * r * p.ax, cy + (-ty * 0.6f - tx * 0.9f) * r, 0.5f, 0.5f}};
            box.fill(q, 3, 0xF4FFFF00u | alpha);
            continue;
        }
        const float room = rig.top_w[part] * k * 0.86f;
        float th = std::fmin(7.5f, 12.0f * k * 0.5f);
        const float tw = p.width(th, name) / p.ax;
        if (tw > room && tw > 0) th *= room / tw;
        if (th < 2.5f) continue;
        p.text_inked(shot.x[part], shot.y[part] - 0.5f * k, th, 0xF4FFFF00u | alpha, name);
    }
}

// The desk as seen: from the player's place, above and before it.
constexpr float kDeskPitch = -42.0f;

// ---------------------------------------------------------------------------------------------
// The Buttons tab's picture
// ---------------------------------------------------------------------------------------------

struct KeysNow {
    PadPose keys, buttons;
    float lit[padmesh::kControlCount] = {};
    double last = 0, lit_at = 0, opened = -1, act_at = 0;
    int row = -1, value = -1;
} g_keys_now;

void visual_keys(const Pen& p, float x, float y, float w, float h, const std::vector<Row>& rows, int cursor) {
    const KeysRig& rig = keys_rig();
    const padmesh::Mesh& kb = padmesh::keyboard::kMesh;
    const padmesh::Mesh& mouse = *rig.mouse;
    const std::string key = rows.empty() ? std::string() : rows[std::clamp(cursor, 0, static_cast<int>(rows.size()) - 1)].key;
    const auto smooth = [](float u) { u = std::clamp(u, 0.0f, 1.0f); return u * u * (3 - 2 * u); };
    const float bx = x + 4 * p.ax, by = y + 9, bw = w - 8 * p.ax, bh = h - 18;
    const BoxPen box{p, bx, by, bx + bw, by + bh};
    // The plan, as the controller's: the rig, its labels down one side, the corner scene in the
    // bottom corner across from them (under the keyboard's far end: the mouse is before its near one).
    const float wt = std::fmin(bw / p.ax, 600.0f);
    const float px0 = bx + bw / 2 - wt / 2 * p.ax, px1 = px0 + wt * p.ax;

    // The labels: one for each thing done (L3 has no key: OpenRAC's keyboard controls give it none),
    // led to every key and button that does it (Fire's: the mouse's left, R2's R and Mouse 5), down
    // the mouse's side. The rig in the room beside them, as large as it fits: the keys shown, the
    // mouse before them at their end on its side.
    struct Label {
        std::string text;
        std::vector<std::string> caps;
        std::vector<std::pair<const KeysEntry*, bool>> from;  // its entries, each by its keys or its buttons (none: Look Around)
    };
    std::vector<Label> labels;
    const auto add = [&labels](const KeysEntry* e, bool on_mouse, const std::string& text, const std::vector<std::string>& caps) {
        Label* l = nullptr;
        for (Label& o : labels) l = o.text == text ? &o : l;
        if (l == nullptr) labels.push_back({text, {}, {}}), l = &labels.back();
        for (const std::string& c : caps) {
            if (std::find(l->caps.begin(), l->caps.end(), c) == l->caps.end()) l->caps.push_back(c);
        }
        if (e != nullptr) l->from.push_back({e, on_mouse});
    };
    for (const KeysEntry& e : rig.entries) {
        const std::string text = e.text != nullptr ? tr(e.text)
                                 : (others_shoulders() & (1u << e.shoulder)) != 0 ? tr("Other Mod")
                                                                                : tr(title_case(strafe::action_name(s.config.actions[e.shoulder])));
        if (!e.keys.empty() || !e.key_caps.empty()) add(&e, false, text, e.key_caps);
        if (!e.buttons.empty() || !e.button_caps.empty()) add(&e, true, text, e.button_caps);
    }
    add(nullptr, true, tr("Look Around"), {});
    float col_w = 0;  // (true units)
    {
        Pen measure = p;
        measure.dry = true;
        for (const Label& l : labels) {
            const auto ends = keys_chip(measure, false, 0, 0, l.caps, l.text, false);
            col_w = std::fmax(col_w, (ends.second - ends.first) / p.ax);
        }
    }
    const float room = wt - col_w - 16 - 14, reach = rig.fx1 - rig.fx0;
    const float depth = (rig.fy1 - rig.fy0) * 0.74f + 24;  // (seen from the desk's pitch, with the keys' and the mouse's height)
    const float k = std::fmax(0.2f, std::fmin(room / reach, bh * 0.88f / depth));
    const V3 mouse_at = rig.mouse_front;
    const float mx = px0 + (8 + (rig.mouse_left ? col_w + 14 : 0) + room / 2) * p.ax, rest_y = by + bh * 0.48f;
    const V3 target = {(rig.fx0 + rig.fx1) / 2, (rig.fy0 + rig.fy1) / 2, 6.0f};

    KeysNow& now = g_keys_now;
    const double clock = art_clock();
    PadAsk ask = buttons_ask(key);
    if (key == "l3") ask = PadAsk{};  // (no key presses L3)
    const int shoulder = shoulder_of(key);
    const bool gadgets = key == "auto_gadgets";
    const strafe::Action action = shoulder >= 0 ? s.config.actions[shoulder] : key == "l3" ? s.config.l3 : strafe::Action::None;
    const Act act = gadgets ? Act::Gadgets : act_of(action);
    const int value = gadgets ? static_cast<int>(g_auto.tier) : static_cast<int>(action);
    if (now.opened != g_page_opened || clock - now.last > 0.5) {
        now = KeysNow{};
        now.opened = g_page_opened, now.lit_at = clock;
    }
    if (now.row != cursor || now.value != value) now.row = cursor, now.value = value, now.act_at = clock;
    Pen dry = p;
    dry.dry = true;
    const float act_t = static_cast<float>(clock - now.act_at);
    const ActNow doing = act_scene(dry, 0, 0, 1, 1, act, act_t);
    const float passed = static_cast<float>(std::clamp(clock - now.last, 0.0, 0.1));
    now.last = clock;
    {
        const float quick = 1 - std::exp(-passed * 14), snap = 1 - std::exp(-passed * 30);
        bool held[padmesh::kControlCount] = {};
        for (int c = 0; c < padmesh::kControlCount; ++c) {
            now.lit[c] += (ask.lit[c] - now.lit[c]) * quick;
            held[c] = doing.held && (doing.only >= 0 ? c == doing.only : ask.lit[c] > 0.5f);
        }
        static float key_lit[padmesh::kPartMax], key_down[padmesh::kPartMax], button_lit[padmesh::kPartMax], button_down[padmesh::kPartMax];
        keys_aim(rig, ask.lit, held, doing.stick_x, doing.stick_y, ask.lit[padmesh::kLStick] > 0.5f, key_lit, key_down, button_lit, button_down);
        for (int i = 0; i < padmesh::kPartMax; ++i) {
            now.keys.lit[i] += (key_lit[i] - now.keys.lit[i]) * quick;
            now.keys.press[i] += (key_down[i] - now.keys.press[i]) * snap;
            now.buttons.lit[i] += (button_lit[i] - now.buttons.lit[i]) * quick;
            now.buttons.press[i] += (button_down[i] - now.buttons.press[i]) * snap;
        }
    }
    // It floats: a slow turn on the desk and a little rise and fall.
    PadView view{0, kDeskPitch * kDeg, 0, 1.0f, target};
    view.spin = 2.0f * kDeg * static_cast<float>(std::sin(clock * 0.61));
    view.pitch += 1.5f * kDeg * static_cast<float>(std::sin(clock * 0.47 + 1.0));
    PadView mouse_view = view;
    mouse_view.target = vec::sub(view.target, mouse_at);
    const float age = static_cast<float>(clock - now.lit_at);
    const float my = rest_y + 1.5f * static_cast<float>(std::sin(clock * 0.9));
    // The corner scene under the keyboard (smaller, to its least, where the keyboard comes low).
    PadView still{0, kDeskPitch * kDeg, 0, 1.0f, target};
    PadView mouse_still = still;
    mouse_still.target = mouse_view.target;
    const PadShot rest = PadDraw::draw(box, kb, still, PadPose{}, mx, rest_y, k, age, PadDraw::Measure, &rig.fade);
    const float inset_most = std::clamp(wt * 0.3f, 104.0f, 140.0f);
    const float inset_w = std::clamp((by + bh - 5 - rest.bottom - 8) / 0.8f, 0.75f * inset_most, inset_most), inset_h = inset_w * 0.8f;
    const float ix = rig.mouse_left ? px1 - (inset_w + 5) * p.ax : px0 + 5 * p.ax, iy = by + bh - inset_h - 5;
    pad_backdrop(box, mx, rest_y, 0.6f * reach * k, smooth(age / 0.4f));
    const PadShot shot = PadDraw::draw(box, kb, view, now.keys, mx, my, k, age, PadDraw::Whole, &rig.fade);
    const PadShot mouse_shot = PadDraw::draw(box, mouse, mouse_view, now.buttons, mx, my, k, age);
    keys_legends(box, rig, shot, k, smooth((age - 0.45f) / 0.3f));

    // The labels: one for each thing done with keys, one for each done with the mouse's buttons, a
    // leader from it to each of its keys (the moves' to the middle of theirs).
    const float show = smooth((age - 0.55f) / 0.3f);
    if (show > 0.02f) {
        const PadShot mouse_rest = PadDraw::draw(box, mouse, mouse_still, PadPose{}, mx, rest_y, k, age, PadDraw::Measure);
        struct Leader {
            float x, y;
            bool lit;
        };
        struct Placed {
            const Label* label;
            bool lit;
            std::vector<Leader> to;  // where its leaders go (as drawn)
            float at;                // its parts' height, the view settled
        };
        std::vector<Placed> placed;
        static const std::vector<int> kBodyOnly = {padmesh::kBody};
        for (const Label& l : labels) {
            Placed q{&l, false, {}, 0};
            float at = 0;
            int n_at = 0;
            // (A key's leader to its top's front edge, under its name; the moves' to the middle of theirs.)
            const auto lead = [&](const std::vector<int>& parts, bool on_mouse, bool middle, bool lit) {
                const PadShot& s1 = on_mouse ? mouse_shot : shot;
                const PadShot& s0 = on_mouse ? mouse_rest : rest;
                const float front = on_mouse ? 0.0f : 4.2f * k;
                float sx = 0, sy = 0;
                for (const int part : parts) {
                    at += s0.y[part], ++n_at, sx += s1.x[part], sy += s1.y[part];
                    if (!middle) q.to.push_back({s1.x[part], s1.y[part] + front, lit});
                }
                if (middle && !parts.empty()) {
                    const float n = static_cast<float>(parts.size());
                    q.to.push_back({sx / n, sy / n + front, lit});
                }
            };
            if (l.from.empty()) lead(kBodyOnly, true, false, false);
            for (const auto& [e, on_mouse] : l.from) {
                const bool lit = e->control >= 0 && now.lit[e->control] > 0.5f;
                q.lit = q.lit || lit;
                lead(on_mouse ? e->buttons : e->keys, on_mouse, e->control == padmesh::kLStick, lit);
            }
            q.at = n_at > 0 ? at / static_cast<float>(n_at) : by + bh;  // (keys the keyboard has not: last)
            placed.push_back(q);
        }
        // The labels in the order of their parts down the page, each level with them where it can be,
        // pushed down by the one above, then all up to clear the box's bottom.
        const float row = 15.5f, top_y = by + 14;
        const auto place = [&](std::vector<Placed>& side, bool on_left, float low_y) {
            std::stable_sort(side.begin(), side.end(), [](const Placed& a, const Placed& b) { return a.at < b.at; });
            const int n = static_cast<int>(side.size());
            std::vector<float> cy(n);
            for (int i = 0; i < n; ++i) cy[i] = std::fmax(side[i].at, i == 0 ? top_y : cy[i - 1] + row);
            const float over = n > 0 ? std::fmax(0.0f, cy[n - 1] - low_y) : 0.0f;
            for (int i = 0; i < n; ++i) cy[i] = std::fmax(top_y + i * row, cy[i] - over);
            // (The leaders lit over those not; the labels over both.)
            const float cx = on_left ? px0 + 8 * p.ax : px1 - 8 * p.ax;
            for (const bool lit : {false, true}) {
                for (int i = 0; i < n; ++i) {
                    const auto ends = keys_chip(dry, !on_left, cx, cy[i], side[i].label->caps, side[i].label->text, false);
                    for (const Leader& t : side[i].to) {
                        if (t.lit == lit) pad_leader(box, on_left ? ends.second : ends.first, cy[i], t.x, t.y, t.lit, true);
                    }
                }
            }
            for (int i = 0; i < n; ++i) keys_chip(p, !on_left, cx, cy[i], side[i].label->caps, side[i].label->text, side[i].lit);
        };
        place(placed, rig.mouse_left, by + bh - 12);
    }
    // The corner scene, in a frame of its own.
    {
        g_hologram_age = std::fmin(age - 0.3f, static_cast<float>(clock - now.act_at) + 1.0f);
        const float w_ = inset_w * p.ax;
        p.shape(229, ix, iy, w_, inset_h, 0x020A14FFu, 0.3f, false, 44);
        if (age > 0.3f) act_scene(p, ix + 2.2f * p.ax, iy + 4.5f, w_ - 4.4f * p.ax, inset_h - 9, act, act_t);
        p.shape(228, ix, iy, w_, inset_h, kArtEdge, 0.3f, false, 44);
    }
    p.shape(228, x, y, w, h, kArtEdge, 0.3f, false, 90);
}

// ---------------------------------------------------------------------------------------------
// The Camera and Gameplay tabs' corner: the keys and mouse small, worked as the preview plays
// ---------------------------------------------------------------------------------------------

struct MiniKeys {
    PadPose keys, buttons;
    float mouse_x = 0, mouse_y = 0;
    double last = -1;
} g_mini_keys;

void mini_keys(const Pen& p, float x, float y, float w, float h, const PadInput& in) {
    const KeysRig& rig = keys_rig();
    MiniKeys& m = g_mini_keys;
    const double clock = art_clock();
    if (clock - m.last > 0.5) m = MiniKeys{};
    const float dt = static_cast<float>(std::clamp(clock - m.last, 0.0, 0.1));
    m.last = clock;
    const float quick = 1 - std::exp(-dt * 14), snap = 1 - std::exp(-dt * 30);
    float lit[padmesh::kControlCount] = {};
    for (int c = 0; c < padmesh::kControlCount; ++c) lit[c] = in.down[c] ? 1.0f : 0.0f;
    const bool moving = std::hypot(in.left_x, in.left_y) > 0.15f;
    static float key_lit[padmesh::kPartMax], key_down[padmesh::kPartMax], button_lit[padmesh::kPartMax], button_down[padmesh::kPartMax];
    keys_aim(rig, lit, in.down, in.left_x, in.left_y, moving, key_lit, key_down, button_lit, button_down);
    for (int i = 0; i < padmesh::kPartMax; ++i) {
        if (moving) {
            for (const int mv : rig.moves) {
                if (mv == i) key_lit[i] = key_down[i];
            }
        }
        m.keys.lit[i] += (key_lit[i] - m.keys.lit[i]) * quick;
        m.keys.press[i] += (key_down[i] - m.keys.press[i]) * snap;
        m.buttons.lit[i] += (button_lit[i] - m.buttons.lit[i]) * quick;
        m.buttons.press[i] += (button_down[i] - m.buttons.press[i]) * snap;
    }
    // The mouse slides as the camera is turned (its whole self lit while it does).
    const bool looking = std::hypot(in.right_x, in.right_y) > 0.15f;
    m.buttons.lit[padmesh::kBody] += ((looking ? 1.0f : 0.0f) - m.buttons.lit[padmesh::kBody]) * quick;
    m.mouse_x += (in.right_x * 9.0f - m.mouse_x) * snap;
    m.mouse_y += (in.right_y * 9.0f - m.mouse_y) * snap;
    // As wide as near half the box takes (true units), its shade under it.
    const float reach = rig.x1 - rig.x0;
    // (The rig's near end, the mouse, looms larger than its reach says: a tenth more room.)
    const float wide = std::clamp(std::fmin(w / p.ax, h * 1.6f) * 0.42f, 110.0f, 160.0f), k = wide / (reach * 1.1f);
    const float tall = 118.0f * k;
    const float mx = x + w - (wide / 2 + 6) * p.ax, my = y + h - (tall / 2 + 8) + 1.0f * static_cast<float>(std::sin(clock * 0.9));
    const BoxPen box{p, x, y, x + w, y + h};
    const float on = std::clamp((g_hologram_age - 0.1f) / 0.4f, 0.0f, 1.0f);
    if (on > 0 && !p.dry) {
        const float sw = wide * 0.6f * p.ax, sh = tall * 0.75f;
        const BoxPoint q[4] = {{mx - sw, my - sh, 0, 0}, {mx + sw, my - sh, 1, 0}, {mx + sw, my + sh, 1, 1}, {mx - sw, my + sh, 0, 1}};
        box.shape(g_art.disc, q, 4, PadDraw::rgba(0x000408, 0.55f * on));
    }
    PadView view{0, (kDeskPitch - 6) * kDeg, 0, 1.0f, {(rig.x0 + rig.x1) / 2, -6.0f, 6.0f}};
    view.spin = 2.0f * kDeg * static_cast<float>(std::sin(clock * 0.61));
    view.pitch += 1.5f * kDeg * static_cast<float>(std::sin(clock * 0.47 + 1.0));
    PadView mouse_view = view;
    mouse_view.target = vec::sub(view.target, vec::add(rig.mouse_at, V3{m.mouse_x, m.mouse_y, 0}));
    PadDraw::draw(box, padmesh::keyboard::kMesh, view, m.keys, mx, my, k, g_hologram_age, PadDraw::Small, &rig.fade);
    PadDraw::draw(box, *rig.mouse, mouse_view, m.buttons, mx, my, k, g_hologram_age, PadDraw::Small);
}
