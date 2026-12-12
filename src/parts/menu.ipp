// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): the menu: its tabs
// and rows, the text pages, and the page's events.

// ---------------------------------------------------------------------------------------------
// The page
// ---------------------------------------------------------------------------------------------

// What the pad said lately; Unknown when it said nothing for a moment (the port may keep the pad
// from mods while its page shows).
strafe::Intent recent_intent() {
    using namespace std::chrono;
    return steady_clock::now() - s.intent_at < milliseconds(100) ? s.intent : strafe::Intent::Unknown;
}

// ---------------------------------------------------------------------------------------------
// The menu: Options > Dead Aim opens one page of tabs that the mod draws over the game's own
// (the drawn page, mod interface 1.41 and newer), or elsewhere a hub of text pages (their part, "The text
// pages"), both made from the same tabs and rows (docs/notes/rac2-menu-ui.md).
// Labels and choices keep to what the game's font draws (no % * = [ ] _ { } ~, no & or #) and to
// 46 bytes; the pad's buttons go in them as OpenRAC's button tokens (OPENRAC_UI_L1 ...), which the
// game's font draws as the pad's icons and the overlay as the player's device has the button.
// ---------------------------------------------------------------------------------------------

// A setting's choice as the menu shows it: the manifest's name, each word capitalized but a small
// one after the first ("Hold to Aim").
std::string title_case(std::string t) {
    bool start = true;
    for (std::size_t i = 0; i < t.size(); ++i) {
        const bool small = i > 0 && t.compare(i, 3, "to ") == 0;
        if (start && !small) t[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(t[i])));
        start = t[i] == ' ';
    }
    return t;
}

template <std::size_t N>
std::vector<std::string> menu_names(const char* const (&names)[N]) {
    std::vector<std::string> v;
    for (const char* name : names) v.push_back(tr(title_case(name)));
    return v;
}

// The actions as the menu names them (the manifest's names, strafe::kActions).
std::vector<std::string> menu_actions() {
    std::vector<std::string> names;
    for (int i = 0; i < strafe::kActionCount; ++i) names.push_back(tr(title_case(strafe::action_name(static_cast<strafe::Action>(i)))));
    return names;
}

// A row of a tab: its label, the line the drawn page shows for it, its values, the one it shows and
// what choosing another does.
struct Row {
    std::string label;
    std::string key;  // its setting's manifest key (what picks its preview, whatever its label)
    std::string help;
    std::function<std::vector<std::string>()> choices;
    std::function<int()> current;
    std::function<void(int)> set;
    bool slider = false;  // shown as a bar on the drawn page (its choices run low to high)
    // A slider's named places under it (the choice's index, its name; "" a tick alone). None: each
    // choice with no digit in it is one, by its own name.
    std::vector<std::pair<int, std::string>> marks;
    // Shown dim, the cursor passing over it, unchangeable: a setting that does nothing as things are
    // set (the Modern camera's, with Standard). Kept on the page so the page keeps its shape.
    bool off = false;
};

// A tab: its name, its rows (made again each time it shows, so they tell the settings as they are)
// and its picture on the drawn page, given the rows and the one under the cursor.
struct Pen;
struct Tab {
    const char* name;
    std::function<std::vector<Row>()> rows;
    void (*draw)(const Pen& p, float x, float y, float w, float h, const std::vector<Row>& rows, int cursor);
};

std::vector<Tab> g_tabs;
openrac::UiPage g_main;
constexpr std::uint32_t kAskRestore = 1;

int tab_count() { return static_cast<int>(g_tabs.size()); }

Row action_row(const std::string& label, const std::string& help, strafe::Action* action, const char* key, bool can_be_nothing = false) {
    Row r;
    r.label = label;
    r.key = key;
    r.help = help;
    // A shoulder always does something: Nothing, the last action, is L3's only.
    r.choices = [can_be_nothing, action] {
        std::vector<std::string> v = menu_actions();
        if (!can_be_nothing && *action != strafe::Action::None) v.pop_back();
        return v;
    };
    r.current = [action] { return static_cast<int>(*action); };
    r.set = [action, key](int i) {
        *action = static_cast<strafe::Action>(i);
        save_setting(key, std::string(strafe::action_value(*action)));
    };
    return r;
}

// The camera style changed: the boom and the assist start afresh. (Ratchet is shown whole again by
// frame, wherever the boom is not the view.)
void set_modern(bool modern) {
    s.modern = modern;
    s.boom_owned = false;
    s.assist = 0.0f;
}

// The Style setting: Hybrid starts on the game's camera, the boom taken when he first strafes or aims
// (hybrid_pad).
void set_style(Style style) {
    s.style = style;
    const bool modern = style == Style::Modern;
    if (modern != s.modern) set_modern(modern);
}

// Every setting back to the manifest's default, told to the launcher, then read back.
void restore_defaults() {
    const strafe::Config defaults;
    save_setting("lock_mode", std::string("weapon"));
    for (int i = 0; i < strafe::kShoulderCount; ++i) {
        save_setting(strafe::kShoulderInfo[i].key, std::string(strafe::action_value(defaults.actions[i])));
    }
    {
        save_setting("l3", std::string(strafe::action_value(defaults.l3)));
    }
    save_setting("crouch", std::string("deadlocked"));
    save_setting("strafe_jump", std::string("deadlocked"));
    save_setting("auto_gadgets", std::string("all"));
    save_setting("camera_style", std::string("hybrid"));
    save_setting("camera_distance", std::string("deadlocked"));
    save_setting("aim_control", std::string("free"));
    save_setting("crosshair_size", 0.3);
    save_setting("crosshair_first_person", true);
    save_setting("camera_speed", std::string("normal"));
    save_setting("vertical_sensitivity", std::string("deadlocked"));
    save_setting("vertical_sensitivity_custom", 0.7);
    save_setting("aim_assist", std::string("deadlocked"));
    save_setting("auto_target", std::string("standard"));
    save_setting("camera_invert", std::string("both"));
    set_camera_invert(3);  // (the game's own rows, as the page shows them)
    read_config(*s.mod);
}

// A row another mod has taken: dim and unchangeable, its value that mod's name, its help what the
// button or setting does there now.
void taken_by(Row& row, const char* mod_name, std::string what) {
    row.off = true;
    row.choices = [mod_name] { return std::vector<std::string>{tr(mod_name)}; };
    row.current = [] { return 0; };
    row.set = [](int) {};
    row.help = std::move(what);
}

// The Buttons tab: what each shoulder and L3 does, and Gadgets.
std::vector<Row> buttons_rows() {
    std::vector<Row> rows;
    const char* icons[strafe::kShoulderCount] = {"L1", "L2", "R1", "R2"};
    // The buttons that do an action: its own face button, then each shoulder (and L3) set to it, as
    // the menu's icons ("\x18" is L3 in the page's text).
    const auto buttons_for = [](strafe::Action a, const char* face) {
        static const char* const shoulder_icons[strafe::kShoulderCount] = {OPENRAC_UI_L1, OPENRAC_UI_L2, OPENRAC_UI_R1, OPENRAC_UI_R2};
        std::string out = face;
        for (int i = 0; i < strafe::kShoulderCount; ++i) {
            if (s.config.actions[i] == a) out += std::string("/") + shoulder_icons[i];
        }
        if (s.config.l3 == a) out += "/\x18";
        return out;
    };
    const auto does = [&buttons_for](strafe::Action a) -> std::string {
        switch (a) {
            case strafe::Action::HoldStrafe: return tr("Swaps strafing on or off while the button is held down.");
            case strafe::Action::ToggleStrafe: return tr("Press to swap strafing on or off; press again to swap back.");
            case strafe::Action::Jump: return tr("Ratchet jumps, double jumps, sideflips and more.");
            case strafe::Action::Fire: return tr("Equips the last weapon used, or fires the one in hand.");
            case strafe::Action::Crouch:
                return trf("Ratchet crouches. Crouch and {0} throws the wrench; Crouch and {1} jumps high or long.",
                           {buttons_for(strafe::Action::Wrench, OPENRAC_UI_SQUARE), buttons_for(strafe::Action::Jump, OPENRAC_UI_CROSS)});
            case strafe::Action::Aim: return tr("Stay in aim view by keeping the button held down. Letting go exits.");
            case strafe::Action::ToggleAim: return tr("Press to enter aim view; press again to exit.");
            case strafe::Action::Wrench: return tr("Attack, or turn bolt cranks.");
            case strafe::Action::Throw: return tr("Crouch and Wrench in one button: throws the wrench.");
            case strafe::Action::QuickSelect: return tr("Opens the Quick Select, as " OPENRAC_UI_TRIANGLE " does.");
            default: return tr("Does nothing.");
        }
    };
    const std::uint8_t passed = others_shoulders();
    for (int i = 0; i < strafe::kShoulderCount; ++i) {
        Row row = action_row(icons[i], does(s.config.actions[i]), &s.config.actions[i], strafe::kShoulderInfo[i].key);
        if ((passed & (1u << i)) != 0) {
            taken_by(row, "Contextual Wrench mod",
                     tr(i == strafe::kShoulderL2 ? "Strafes, and with " OPENRAC_UI_R2 " locks on and fires. Dead Aim leaves this button to it."
                                                 : "Fires, and with " OPENRAC_UI_SQUARE " throws the wrench. Dead Aim leaves this button to it."));
        }
        rows.push_back(row);
    }
    // L3, the left stick pressed in: free in the game, so Nothing is one of its choices.
    std::string l3_help = s.config.l3 == strafe::Action::None ? tr("Pressing the left stick in does nothing, as the game shipped.")
                                                               : does(s.config.l3);
    rows.push_back(action_row("L3", l3_help, &s.config.l3, "l3", true));
    Row gadgets;
    gadgets.label = tr("Gadgets");
    gadgets.key = "auto_gadgets";
    gadgets.help = tr(g_auto.tier == AutoTier::Off         ? "Equip gadgets yourself, just like in 2003."
                      : g_auto.tier == AutoTier::Swingshot ? "Only the Swingshot equips and unequips itself when needed."
                      : g_auto.tier == AutoTier::NoSwing   ? "All gadgets but the Swingshot equip and unequip themselves when needed."
                      : g_auto.tier == AutoTier::DPad
                          ? "The d-pad equips gadgets instead of walking: Up the Dynamo, Right the Tractor Beam, Down the Swingshot, Left the Thermanator. Press it again for your weapon."
                          : "All gadgets equip and unequip themselves when needed.");
    gadgets.choices = [] { return menu_names(kAutoNames); };
    gadgets.current = [] { return static_cast<int>(g_auto.tier); };
    if (others().auto_gadgets) {
        taken_by(gadgets, "Auto Gadgets mod", tr(OPENRAC_UI_CIRCLE " at a gadget's target equips it. Dead Aim's own stays off."));
    } else gadgets.set = [](int i) {
        g_auto.tier = static_cast<AutoTier>(i);
        save_setting("auto_gadgets", std::string(kAutoValues[i]));
    };
    rows.push_back(gadgets);
    return rows;
}

// The Vertical Sensitivity slider's steps: tenths from 30 to 200 percent, with Deadlocked's share in
// place of 70 and Up Your Arsenal's in place of 130.
std::vector<float> vertical_steps() {
    std::vector<float> v;
    for (int t = kVerticalCustomLowest; t <= kVerticalCustomHighest; ++t)
        v.push_back(t == 7 ? kVerticalShare[0] : t == 13 ? kVerticalShare[1] : t / 10.0f);
    return v;
}
// The game's camera rows as Invert Settings' choice: Vertical when Up/Down is Inverted, Horizontal when
// Left/Right is, Both, or Off.
int camera_invert_now() {
    const openrac::Mod& mod = *s.mod;
    const auto memory = mod.memory();
    const bool up_down = memory.read<std::uint8_t>(boot_global(mod, kCameraUpDown)) == 0;
    const bool left_right = memory.read<std::uint8_t>(boot_global(mod, kCameraLeftRight)) == 0;
    return (up_down ? 1 : 0) | (left_right ? 2 : 0);
}
void set_camera_invert(int i) {
    const openrac::Mod& mod = *s.mod;
    const auto memory = mod.memory();
    memory.write<std::uint8_t>(boot_global(mod, kCameraUpDown), (i & 1) ? 0 : 1);
    memory.write<std::uint8_t>(boot_global(mod, kCameraLeftRight), (i & 2) ? 0 : 1);
}

// The Camera tab: the camera's style and place, the crosshair, and how the right stick turns it. The
// Standard camera (the game's own) dims the Modern camera's rows but for the game's own camera options
// (Turn Speed, as its rotation speed, and Invert Settings).
std::vector<Row> camera_rows() {
    const bool modern = modern_style();
    std::vector<Row> rows;
    Row style;
    style.label = tr("Style");
    style.key = "camera_style";
    style.help = tr(s.style == Style::Modern     ? "The Dead Aim camera and aim, based on Deadlocked and Up Your Arsenal."
                    : s.style == Style::Hybrid ? "The Dead Aim camera while strafing or aiming, the Going Commando camera otherwise."
                                               : "The unmodified Going Commando camera and aim. Dimmed settings are Modern's.");
    style.choices = [] { return menu_names(kStyleNames); };
    style.current = [] { return static_cast<int>(s.style); };
    style.set = [](int i) {
        set_style(static_cast<Style>(i));
        save_setting("camera_style", std::string(kStyleValues[i]));
    };
    rows.push_back(style);
    Row distance;
    distance.label = tr("Position");
    distance.key = "camera_distance";
    distance.help = tr(s.distance_style == 0 ? "Pulled back and level, like Deadlocked and Up Your Arsenal."
                                             : "Closer in and tilted down to see further ahead, like Going Commando.");
    distance.choices = [] { return menu_names(kDistanceNames); };
    distance.current = [] { return s.distance_style; };
    distance.set = [](int i) {
        s.distance_style = i;
        save_setting("camera_distance", std::string(kDistanceValues[i]));
    };
    distance.off = !modern;
    rows.push_back(distance);
    // The crosshair: Off (none at all), Off in Third Person (the game's own first-person reticle
    // kept, as it shipped), then its size in tenths, 10 to 150 percent.
    Row crosshair;
    crosshair.label = tr("Crosshair");
    crosshair.key = "crosshair_size";
    crosshair.slider = true;
    crosshair.off = !modern;
    crosshair.help = tr("Change the size of the crosshair, turn it off in only third person, or off globally.");
    crosshair.marks = {{0, "Off"}, {1, ""}};  // (a tick for Off in Third Person: the value over it names it)
    crosshair.choices = [] {
        std::vector<std::string> v{tr("Off"), tr("Off in Third Person")};
        for (int p = 10; p <= 150; p += 10) v.push_back(trf("{0} Percent", {std::to_string(p)}));
        return v;
    };
    crosshair.current = [] {
        if (!crosshair_shown()) return s.crosshair_first_person ? 1 : 0;
        return std::clamp(1 + static_cast<int>(std::lround(s.crosshair_size * 10.0f)), 2, 16);
    };
    crosshair.set = [](int i) {
        const double size = i < 2 ? 0.0 : kTenths[std::min(i - 1, 15)];
        s.crosshair_size = static_cast<float>(size);
        s.crosshair_first_person = i != 0;
        save_setting("crosshair_size", size);
        save_setting("crosshair_first_person", s.crosshair_first_person);
    };
    rows.push_back(crosshair);
    Row speed;
    speed.label = tr("Turn Speed");
    speed.key = "camera_speed";
    // Standard: the game's own Camera page's rotation speed, read and set as it is there.
    speed.help = tr(modern ? "Speed the camera turns at with the analog stick." : "The camera rotation speed from the game's own Camera options.");
    speed.slider = modern;
    if (modern) {
        for (int i = 0; i < kTurnSteps_count; ++i) {
            if (kTurnSteps[i].preset != nullptr) speed.marks.emplace_back(i, kTurnSteps[i].preset);
        }
    }
    speed.choices = [] {
        if (!modern_style()) return menu_names(kGameSpeedNames);
        std::vector<std::string> v;
        for (const TurnStep& t : kTurnSteps)  // Deadlocked's own speeds by their names
            v.push_back(t.preset != nullptr ? tr(t.preset) : trf("{0} Percent", {std::to_string(std::lround(t.scale * 100.0f))}));
        return v;
    };
    speed.current = [] {
        if (modern_style()) return s.camera_speed;
        return std::clamp(s.mod->memory().read<std::int32_t>(boot_global(*s.mod, kCameraRotationSpeed)), 0, 2);
    };
    speed.set = [](int i) {
        if (!modern_style()) {
            s.mod->memory().write<std::int32_t>(boot_global(*s.mod, kCameraRotationSpeed), std::clamp(i, 0, 2));
            return;
        }
        s.camera_speed = std::clamp(i, 0, kTurnSteps_count - 1);
        save_setting("camera_speed", std::string(kTurnSteps[s.camera_speed].value));
    };
    rows.push_back(speed);
    // Vertical Sensitivity: one slider of the vertical speed as a share of the horizontal, Deadlocked's
    // (two-thirds) and Up Your Arsenal's (four-thirds) on it by name; any other is the Custom setting.
    Row vertical;
    vertical.label = tr("Vertical Sensitivity");
    vertical.key = "vertical_sensitivity";
    vertical.slider = true;
    vertical.off = !modern;
    // Deadlocked's and Up Your Arsenal's shares marked under it.
    {
        const std::vector<float> steps = vertical_steps();
        for (int i = 0; i < static_cast<int>(steps.size()); ++i) {
            if (steps[i] == kVerticalShare[0]) vertical.marks.emplace_back(i, "Deadlocked");
            if (steps[i] == kVerticalShare[1]) vertical.marks.emplace_back(i, "UYA");
        }
    }
    vertical.choices = [] {
        std::vector<std::string> v;
        for (const float share : vertical_steps()) {  // the two games' own shares by name
            v.push_back(share == kVerticalShare[0] ? tr("Deadlocked") : share == kVerticalShare[1] ? tr("Up Your Arsenal")
                                                   : trf("{0} Percent", {std::to_string(static_cast<int>(std::lround(share * 100)))}));
        }
        return v;
    };
    vertical.current = [] {
        const std::vector<float> steps = vertical_steps();
        const float share = s.vertical == 2 ? s.vertical_custom : kVerticalShare[s.vertical == 1 ? 1 : 0];
        int best = 0;
        for (int i = 1; i < static_cast<int>(steps.size()); ++i)
            if (std::fabs(steps[i] - share) < std::fabs(steps[best] - share)) best = i;
        return best;
    };
    vertical.set = [](int i) {
        const std::vector<float> steps = vertical_steps();
        const float share = steps[std::clamp(i, 0, static_cast<int>(steps.size()) - 1)];
        if (share == kVerticalShare[0] || share == kVerticalShare[1]) {
            s.vertical = share == kVerticalShare[0] ? 0 : 1;
            save_setting("vertical_sensitivity", std::string(kVerticalValues[s.vertical]));
        } else {
            s.vertical = 2;
            s.vertical_custom = share;
            save_setting("vertical_sensitivity", std::string("custom"));
            save_setting("vertical_sensitivity_custom", tenths(share));
        }
    };
    vertical.help = tr("The ratio the stick turns on its axes.");
    rows.push_back(vertical);
    // Invert Settings: the game's own camera rows, read and set as they are now.
    Row invert;
    invert.label = tr("Invert Settings");
    invert.key = "camera_invert";
    invert.choices = [] { return menu_names(kInvertNames); };
    invert.current = [] { return camera_invert_now(); };
    invert.set = [](int i) {
        set_camera_invert(i);
        s.camera_invert = i;
        save_setting("camera_invert", std::string(kInvertValues[i]));
    };
    {
        const int now = camera_invert_now();
        invert.help = tr(now == 0   ? "Up on the stick looks down. Left on the stick looks right."
                         : now == 1 ? "Up on the stick looks up. Left on the stick looks right."
                         : now == 2 ? "Up on the stick looks down. Left on the stick looks left."
                                    : "Up on the stick looks up. Left on the stick looks left.");
    }
    rows.push_back(invert);
    return rows;
}

// The Gameplay tab: how Ratchet moves and fights. Lock Strafe, Wrench/Crouch and Strafe Jump whatever
// the camera; the rest, the Modern camera's aim, dimmed with the Standard camera.
std::vector<Row> gameplay_rows() {
    const bool modern = modern_style();
    std::vector<Row> rows;
    Row lock;
    lock.label = tr("Lock Strafe");
    lock.key = "lock_mode";
    lock.help = tr(s.lock == Lock::Off      ? "Ratchet turns freely, facing where he runs."
                   : s.lock == Lock::Weapon ? "Only locks the camera to Ratchet's back when a weapon is equipped, not counting the wrench."
                                            : "Locks Ratchet's back to the camera at all times, even when the wrench is equipped.");
    lock.choices = [] { return menu_names(kLockNames); };
    lock.current = [] { return static_cast<int>(s.lock); };
    lock.set = [](int i) {
        s.lock = static_cast<Lock>(i);
        save_setting("lock_mode", std::string(kLockValues[i]));
    };
    rows.push_back(lock);
    Row crouch;
    crouch.label = tr("Wrench/Crouch");
    crouch.key = "crouch";
    crouch.help = tr(s.crouch == CrouchMode::Standard    ? "Ratchet stops in place to crouch, and the wrench does not follow your crosshair."
                     : s.crouch == CrouchMode::Deadlocked ? "Crouch and wrench throw no longer stop Ratchet mid stride. Wrench throws go where you aim in lock strafe."
                                                          : "Same as Deadlocked, with wrench throws in the air too.");
    crouch.choices = [] { return menu_names(kCrouchNames); };
    crouch.current = [] { return static_cast<int>(s.crouch); };
    crouch.set = [](int i) {
        s.crouch = static_cast<CrouchMode>(i);
        save_setting("crouch", std::string(kCrouchValues[i]));
    };
    rows.push_back(crouch);
    Row jump;
    jump.label = tr("Strafe Jump");
    jump.key = "strafe_jump";
    jump.help = tr(s.strafe_jump == StrafeJumpMode::Standard
                       ? "Jumping while strafing sideways or backward flips Ratchet, as the game shipped. A flip has no double jump."
                       : "Jumping while strafing is always a jump, with the double jump after it.");
    jump.choices = [] { return menu_names(kStrafeJumpNames); };
    jump.current = [] { return static_cast<int>(s.strafe_jump); };
    jump.set = [](int i) {
        s.strafe_jump = static_cast<StrafeJumpMode>(i);
        save_setting("strafe_jump", std::string(kStrafeJumpValues[i]));
    };
    rows.push_back(jump);
    Row aim;
    aim.label = tr("Aim Movement");
    aim.key = "aim_control";
    aim.help = tr(s.aim_move ? "Aim becomes first person mode." : "Going Commando's original behavior. Stand in place while aiming.");
    aim.choices = [] { return menu_names(kAimNames); };
    aim.current = [] { return s.aim_move ? 0 : 1; };
    aim.set = [](int i) {
        s.aim_move = i == 0;
        save_setting("aim_control", std::string(kAimValues[i]));
    };
    aim.off = !modern;
    rows.push_back(aim);
    Row assist;
    assist.label = tr("Aim Assist");
    assist.key = "aim_assist";
    assist.slider = true;
    assist.off = !modern;
    assist.help = tr(s.assist_style == 0 ? "The stick is never slowed or pulled." : "When aiming near an enemy, the stick slows and follows.");
    assist.marks = {{0, "Off"}, {kAssistUya, "UYA"}, {kAssistDeadlocked, "Deadlocked"}};
    assist.choices = [] {
        std::vector<std::string> v;
        for (const AssistStep& a : kAssistSteps) {  // the two games' own by name
            v.push_back(a.strength <= 0.0f ? tr("Off") : a.strength == 0.75f ? tr("Up Your Arsenal") : a.strength == 1.0f ? tr("Deadlocked")
                                                    : trf("{0} Percent", {std::to_string(std::lround(a.strength * 100.0f))}));
        }
        return v;
    };
    assist.current = [] { return std::clamp(s.assist_style, 0, kAssistSteps_count - 1); };
    assist.set = [](int i) {
        s.assist_style = std::clamp(i, 0, kAssistSteps_count - 1);
        save_setting("aim_assist", std::string(kAssistSteps[s.assist_style].value));
    };
    rows.push_back(assist);
    // Auto Target (auto_target.ipp), left to right: the weapons that choose a target never do, do as
    // the game shipped, or do in first person too.
    Row target;
    target.label = tr("Auto Target");
    target.key = "auto_target";
    target.help = tr(s.auto_target == kTargetOff ? "Weapons never lock on. Every shot goes where the crosshair is."
                     : s.auto_target == kTargetOn ? "Weapons lock on to a target near the crosshair, in first person too."
                                                  : "Weapons lock on to a target near the crosshair, as the game shipped.");
    target.choices = [] { return menu_names(kTargetNames); };
    target.current = [] { return std::clamp(s.auto_target, kTargetOff, kTargetOn); };
    target.set = [](int i) {
        s.auto_target = std::clamp(i, kTargetOff, kTargetOn);
        save_setting("auto_target", std::string(kTargetValues[s.auto_target]));
    };
    target.off = !modern || !g_target_hook;  // (an OpenRAC without the hook about his update: the game's, as it is)
    rows.push_back(target);
    return rows;
}

// The tab's rows as the game's page items: the drawn page's input only. The drawn page draws the rows
// itself, over the game's, so the game's are blank (a row of them peeked out between its panels).
void fill_items(openrac::UiContent& content, const std::vector<Row>& rows) {
    for (const Row& row : rows) {
        openrac::UiItem item = openrac::UiItem::choice_of(" ", std::vector<std::string>(row.choices().size(), " "),
                                                          static_cast<std::uint32_t>(row.current()));
        if (row.off) item.flags = OPENRAC_UI_DISABLED;  // the cursor passes over it
        content.items.push_back(std::move(item));
    }
}

// The text pages' part, further down.
void text_show_hub();
void text_show_tabs();
void text_on_hub(const openrac::UiEvent& event);
void text_add_pages(openrac::Mod& mod);

void show_main() {
    if (!s.has_page) return;
    if (!g_drawn) {
        text_show_hub();
        return;
    }
    openrac::UiContent content;
    content.title = kPageName;
    fill_items(content, g_tabs[g_tab].rows());
    g_main.set(content);
}

// Every page shows the settings as they are (after the launcher changed them, say).
void show_page() {
    show_main();
    text_show_tabs();
}

// A change to a row's value (the drawn page's and the text pages' alike): the step the pad asked for.
void change_row(const Row& row, const openrac::UiEvent& event) {
    if (row.off) return;
    const int count = static_cast<int>(row.choices().size());
    const strafe::Intent intent = recent_intent();
    const int current = row.current();
    // A slider on the drawn page stops at its ends (it went round: one step right of Aim Assist's
    // highest was Off). Cross still steps it round, and a text page's row is a list of choices, which
    // goes round as the game's own do.
    if (g_drawn && row.slider
        && ((intent == strafe::Intent::Next && current >= count - 1) || (intent == strafe::Intent::Previous && current <= 0))) {
        return;
    }
    if (const auto next = strafe::step_choice(intent, current, count, event.value())) row.set(*next);
}

void on_fancy(const openrac::UiEvent& event) {
    const int n = tab_count();
    if (event.is(OPENRAC_UI_SHOW)) {
        g_shown = -1;
        g_page_opened = art_clock();  // the header comes in again (header_draw)
        g_tab_step = 0;
        g_square = false;
        g_confirm = false;
        g_confirm_answer = -1;
        g_confirm_guard = 0;
        show_main();
    } else if (event.is(OPENRAC_UI_HIDE)) {
        if (g_shown == -1) g_shown = -2;
    } else if (event.is(OPENRAC_UI_FRAME)) {
        g_cursor = event.cursor();
        if (g_tab_step != 0) {
            g_tab = (g_tab + g_tab_step + n) % n;
            g_cursor = 0;
            show_main();
            g_main.set_cursor(0);  // a new tab opens at its first row (the game's page keeps its own)
            g_main.sound(OPENRAC_UI_SOUND_PAGE);
        }
        g_tab_step = 0;
        // Square: Restore Defaults, asked in the page's own panel (menu_page.ipp), not the game's.
        if (g_square && !g_confirm) {
            g_confirm = true;
            g_confirm_answer = -1;
            g_main.sound(OPENRAC_UI_SOUND_OPEN);
        }
        g_square = false;
        if (g_confirm_guard > 0) --g_confirm_guard;
        if (g_confirm && g_confirm_answer >= 0) {
            const bool yes = g_confirm_answer == 1;
            g_confirm = false;
            g_confirm_answer = -1;
            g_confirm_guard = kConfirmGuardFrames;
            if (yes) restore_defaults();
            g_main.sound(yes ? OPENRAC_UI_SOUND_SELECT : OPENRAC_UI_SOUND_CURSOR);
            show_page();
        }
    } else if (event.is(OPENRAC_UI_CHOOSE) || event.is(OPENRAC_UI_CHANGE)) {
        // The port reads Cross itself (not through the pad the mod rewrites): the confirm's Cross also
        // came to it as a change of the row under the cursor. Not taken while the confirm is up or
        // just after; the page shown again as the settings are.
        if (g_confirm || g_confirm_guard > 0) {
            show_main();
            return;
        }
        const std::vector<Row> rows = g_tabs[g_tab].rows();
        const int r = event.item();
        if (r < 0 || r >= static_cast<int>(rows.size())) return;
        if (event.is(OPENRAC_UI_CHANGE)) change_row(rows[r], event);
        show_main();
    }
}

bool page_drawn();  // (with the game's art, below)

void on_main(const openrac::UiPage& page, const openrac::UiEvent& event) {
    if (event.is(OPENRAC_UI_BACK)) {  // (the page made with OPENRAC_UI_OWN_BACK: Triangle)
        if (g_drawn && g_confirm) {
            g_confirm_answer = 0;  // the confirm's Cancel (taken in the next frame)
        } else {
            page.back();
        }
        return;
    }
    if (event.is(OPENRAC_UI_SHOW)) g_drawn = page_drawn();
    if (!g_drawn) {
        text_on_hub(event);
        return;
    }
    on_fancy(event);
}

// =============================================================================================
// The text pages
// =============================================================================================
//
// Where the page can't be drawn in full (the game's art not as expected): Dead Aim is a hub of the tabs
// and Restore Defaults in the game's own page, and each tab a page of its own, its rows
// "Label: Value", made from the same tabs and rows as the drawn page.

std::vector<openrac::UiPage> g_text_pages;  // a page a tab

void text_show_tab(int t) {
    if (!s.has_page || t < 0 || t >= static_cast<int>(g_text_pages.size())) return;
    openrac::UiContent content;
    content.title = g_tabs[t].name;
    for (const Row& row : g_tabs[t].rows()) {
        openrac::UiItem item = openrac::UiItem::choice_of(row.label, row.choices(), static_cast<std::uint32_t>(row.current()));
        if (row.off) item.flags = OPENRAC_UI_DISABLED;
        content.items.push_back(std::move(item));
    }
    g_text_pages[t].set(content);
}

void text_show_tabs() {
    for (int t = 0; t < static_cast<int>(g_tabs.size()); ++t) text_show_tab(t);
}

void text_show_hub() {
    openrac::UiContent content;
    content.title = kPageName;
    for (int t = 0; t < tab_count(); ++t) content.items.push_back(openrac::UiItem::button(g_tabs[t].name));
    content.items.push_back(openrac::UiItem::button("Restore Defaults"));
    g_main.set(content);
}

void text_on_hub(const openrac::UiEvent& event) {
    const int n = tab_count();
    if (event.is(OPENRAC_UI_SHOW)) {
        g_shown = -1;
        show_main();
    } else if (event.is(OPENRAC_UI_HIDE)) {
        if (g_shown == -1) g_shown = -2;
    } else if (event.is(OPENRAC_UI_CHOOSE)) {
        const int i = event.item();
        if (i >= 0 && i < n) {
            text_show_tab(i);
            if (g_text_pages[i].open()) g_main.sound(OPENRAC_UI_SOUND_PAGE);
        } else if (i == n) {
            g_main.confirm("Restore every Dead Aim setting?", kAskRestore);
        }
    } else if (event.is(OPENRAC_UI_ANSWER) && event.tag() == kAskRestore) {
        if (event.value() == 1) {
            restore_defaults();
            g_main.sound(OPENRAC_UI_SOUND_SELECT);
        }
        show_page();
    }
}

void text_on_tab(int t, const openrac::UiEvent& event) {
    if (event.is(OPENRAC_UI_SHOW)) {
        g_shown = t;
        text_show_tab(t);
        return;
    }
    if (event.is(OPENRAC_UI_HIDE)) {
        if (g_shown == t) g_shown = -2;
        return;
    }
    if (event.is(OPENRAC_UI_BACK)) {
        show_main();
        g_main.open();
        return;
    }
    if (!event.is(OPENRAC_UI_CHANGE)) return;
    const std::vector<Row> rows = g_tabs[t].rows();
    const int r = event.item();
    if (r < 0 || r >= static_cast<int>(rows.size())) return;
    change_row(rows[r], event);
    // Shown again either way: the port may have shown a step the mod did not take.
    text_show_tab(t);
}

void text_add_pages(openrac::Mod& mod) {
    for (int t = 0; t < static_cast<int>(g_tabs.size()); ++t) {
        g_text_pages.push_back(
            mod.ui_page([t](const openrac::UiPage&, const openrac::UiEvent& event) { text_on_tab(t, event); }, OPENRAC_UI_OWN_BACK));
    }
}
