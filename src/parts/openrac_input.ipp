// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): OpenRAC's own
// keyboard, mouse and gyro (its built-in keyboard-mouse mod).

// ---- OpenRAC's own keyboard, mouse and gyro (its built-in "keyboard-mouse" mod) ----
// It is always on: with the cursor captured in play it turns the follow camera and the first-person
// and aim cameras itself from the mouse (and its gyro, if on), and binds the mouse's buttons to the
// pad's. So the mod leaves the mouse and that gyro to it everywhere it works, and fills in only
// where the mod's camera would throw its turn away: Modern's third-person boom (which owns its
// direction). There it turns as OpenRAC would, by OpenRAC's own settings (kbm::DirectLook: 0.0015
// rad a pixel), read from its `kbm_<key>` lines in the settings file (OpenRAC writes a change there at
// once), else as the built-in read them at the start of this run (mod_setting).

// The built-in's index among the loaded mods (mod_entry), -1 none; found once.
int kbm_index(const openrac::Mod& mod) {
    static int found = -2;
    if (found != -2) return found;
    found = -1;
    const openrac_api& api = mod.api();
    if (!api.mod_count || !api.mod_entry) return found;
    const int n = api.mod_count();
    for (int i = 0; i < n; ++i) {
        openrac_mod_entry e{};
        e.size = sizeof e;
        if (api.mod_entry(i, &e) == OPENRAC_HOOK_OK && e.id != nullptr && std::string(e.id) == "keyboard-mouse") found = i;
    }
    return found;
}

// A setting of the built-in as it reads it this run, or "" when there is none.
std::string kbm_live(const openrac::Mod& mod, const char* key) {
    const int i = kbm_index(mod);
    if (i < 0) return "";
    const openrac_api& api = mod.api();
    openrac_mod_entry e{};
    e.size = sizeof e;
    if (api.mod_entry(i, &e) != OPENRAC_HOOK_OK) return "";
    for (int k = 0; k < e.settings; ++k) {
        openrac_mod_setting m{};
        m.size = sizeof m;
        if (api.mod_setting(i, k, &m) == OPENRAC_HOOK_OK && m.key && std::string(m.key) == key) return m.value ? m.value : "";
    }
    return "";
}

// The port's settings file: its --settings, else the one in OpenRAC's data folder (the mod's own
// folder, data_dir, is two below it: wherever this system and its player keep it), else the home's
// share folder, else the folder it runs in. The places are worked out once; until one of them has
// the file (OpenRAC writes it at its first change), each call looks again.
std::string kbm_settings_path(const openrac::Mod& mod) {
    static std::string found;
    static std::vector<std::string> tries;
    if (!found.empty()) return found;
    if (tries.empty()) {
        const std::string game = "rac2-" + std::string(mod.version());
        if (FILE* f = std::fopen("/proc/self/cmdline", "rb")) {
            std::string all;
            char buf[4096];
            std::size_t n;
            while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) all.append(buf, n);
            std::fclose(f);
            std::vector<std::string> args;
            for (std::size_t i = 0, j; i < all.size(); i = j + 1) {
                j = all.find('\0', i);
                if (j == std::string::npos) j = all.size();
                args.push_back(all.substr(i, j - i));
            }
            for (std::size_t i = 0; i + 1 < args.size(); ++i) {
                if (args[i] == "--settings") tries.push_back(args[i + 1]);
            }
        }
        if (const std::string own = mod.data_dir(); !own.empty()) tries.push_back(own + "/../../settings/" + game + ".ini");
        if (const char* home = std::getenv("HOME")) tries.push_back(std::string(home) + "/.local/share/openrac/settings/" + game + ".ini");
        tries.push_back("settings/" + game + ".ini");
    }
    for (const std::string& t : tries) {
        if (FILE* f = std::fopen(t.c_str(), "r")) {
            std::fclose(f);
            found = t;
            mod.info("OpenRAC's mouse and gyro settings: " + found);
            break;
        }
    }
    return found;
}

// OpenRAC's mouse and gyro settings, at once and then every second: the file's, else as the
// built-in read them. None while the built-in is not there (turned off).
void kbm_refresh(const openrac::Mod& mod) {
    if (!g_builtin_known) {
        g_builtin_known = true;
        g_builtin_input = kbm_index(mod) >= 0 && !kbm_live(mod, "mouse_sensitivity").empty() && !kbm_live(mod, "gyro").empty();
        mod.info(std::string("mouse and gyro: ") + (g_builtin_input ? "OpenRAC has its built-in keyboard, mouse and gyro"
                                                                     : "this OpenRAC has no built-in mouse and gyro: the mod's own"));
    }
    if (!g_builtin_input) return;
    static int tick = 0;
    if (tick++ % 60 != 0) return;
    const std::string path = kbm_settings_path(mod);
    // Read again only once the file has changed (the live reads behind it are the run's start's).
    static bool read_once = false;
    static std::filesystem::file_time_type read_at{};
    std::error_code missing;
    const auto changed_at = path.empty() ? std::filesystem::file_time_type{} : std::filesystem::last_write_time(std::filesystem::u8path(path), missing);
    const auto stamp = missing ? std::filesystem::file_time_type{} : changed_at;
    if (read_once && stamp == read_at) return;
    read_once = true, read_at = stamp;
    Kbm k;
    std::map<std::string, std::string> file;
    if (FILE* f = path.empty() ? nullptr : std::fopen(path.c_str(), "r")) {
        char line[512];
        while (std::fgets(line, sizeof line, f)) {
            std::string l(line);
            if (l.rfind("kbm_", 0) != 0) continue;
            const auto eq = l.find('=');
            if (eq == std::string::npos) continue;
            const auto trim = [](std::string v) {
                const auto a = v.find_first_not_of(" \t\r\n\"");
                const auto b = v.find_last_not_of(" \t\r\n\"");
                return a == std::string::npos ? std::string() : v.substr(a, b - a + 1);
            };
            file[trim(l.substr(4, eq - 4))] = trim(l.substr(eq + 1));
        }
        std::fclose(f);
    }
    // The file first: OpenRAC writes a change into it at once, while mod_setting answers what the
    // built-in read at the start of the run. The live read only for what the file has not got.
    const auto get = [&](const char* key) {
        const auto it = file.find(key);
        return it != file.end() ? it->second : kbm_live(mod, key);
    };
    const auto num = [&](const char* key, float fallback) {
        const std::string v = get(key);
        char* end = nullptr;
        const float x = std::strtof(v.c_str(), &end);
        // (Far past anything OpenRAC's own menu sets: a file edited by hand stays a turn that can be made.)
        return !v.empty() && end != v.c_str() && std::isfinite(x) ? std::clamp(x, -1000.0f, 1000.0f) : fallback;
    };
    const auto yes = [&](const char* key, bool fallback) {
        const std::string v = get(key);
        if (v.empty()) return fallback;
        return v == "true" || v == "1" || v == "on";
    };
    k.sens_x = num("mouse_sensitivity", 1.0f);
    k.sens_y = num("mouse_sensitivity_y", 1.0f);
    k.aim_sens = num("aim_sensitivity", 1.0f);
    if (!(k.aim_sens > 0.0f)) k.aim_sens = 1.0f;
    k.invert_y = yes("invert_y", false);
    k.capture = yes("capture_cursor", true);
    k.gyro = get("gyro").empty() ? "off" : get("gyro");
    k.gyro_x = num("gyro_sensitivity", 2.0f);
    k.gyro_y = num("gyro_sensitivity_y", 2.0f);
    k.gyro_invert_x = yes("gyro_invert_x", false);
    k.gyro_invert_y = yes("gyro_invert_y", false);
    k.gyro_space = get("gyro_space").empty() ? "player" : get("gyro_space");
    k.gyro_dead_zone = num("gyro_dead_zone", 0.0f);
    k.gyro_smoothing = num("gyro_smoothing", 3.0f);
    k.gyro_calibrate = yes("gyro_calibrate", true);
    if (!get("gyro_button").empty()) k.gyro_button = get("gyro_button");
    if (!get("gyro_button_action").empty()) k.gyro_button_action = get("gyro_button_action");
    // A bind the file holds, even none (cleared); else the live one, else the default.
    for (int i = 0; i < kKbmCount; ++i) {
        const auto it = file.find(kKbmKeys[i]);
        const std::string live = it != file.end() ? it->second : kbm_live(mod, kKbmKeys[i]);
        if (it != file.end() || !live.empty()) k.binds[i] = live;
    }
    {
        const auto it = file.find("camera_reset");
        const std::string live = it != file.end() ? it->second : kbm_live(mod, "camera_reset");
        const std::vector<std::string> names = bind_names(it != file.end() || !live.empty() ? live : "KeyQ");
        for (std::size_t i = 0; i < 2 && i < names.size(); ++i) k.camera_reset[i] = openrac_bind_from_name(names[i].c_str());
    }
    g_kbm = k;
}

// OpenRAC's Reset camera key gone down this tick, as OpenRAC takes it: not with its own menu up, and a button
// of the mouse only while that is play's.
bool camera_reset_pressed(const openrac::Mod& mod) {
    if (!openrac_input()) return false;
    const auto input = mod.input();
    if (input.raw().overlay) return false;
    for (const int bind : g_kbm.camera_reset) {
        if (bind != OPENRAC_BIND_NONE && (bind < OPENRAC_BIND_MOUSE_LEFT || input.raw().captured) && input.pressed(bind)) return true;
    }
    return false;
}
