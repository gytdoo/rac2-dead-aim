// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): the player's own
// data folder, and their texture pack's pictures of the textures the mod draws its page with.

// ---------------------------------------------------------------------------------------------
// The player's data folder: where the port keeps the levels it extracted from their disc
// (port/<version>/level_NN/...) and their texture pack (texture_packs/<game id>/...).
// ---------------------------------------------------------------------------------------------

namespace fs = std::filesystem;

// A folder's path from the port's text (UTF-8, as its interface gives every path).
fs::path path_of(const std::string& utf8) { return fs::u8path(utf8); }

// The folders the data may be in, the likeliest first: the one the port names (mod interface 1.33
// and newer), the one the mods' folder is in (<data>/plugins), the one the game runs in (the
// port's own runs start there).
const std::vector<fs::path>& data_folders(const openrac::Mod& mod) {
    static std::vector<fs::path> folders;
    if (!folders.empty()) return folders;
    std::string named;
    if (mod.game_data_dir("rac2", named) > 0) folders.push_back(path_of(named));
    if (const std::string plugins = mod.plugins_folder(); !plugins.empty()) {
        const fs::path beside = path_of(plugins).parent_path();
        if (!beside.empty() && (folders.empty() || folders.front() != beside)) folders.push_back(beside);
    }
    folders.push_back(fs::path("."));
    return folders;
}

// A whole file, at most `most` bytes of it; false for none, an empty one or one that is larger.
bool read_file(const fs::path& path, std::vector<unsigned char>& out, std::size_t most) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    in.seekg(0, std::ios::end);
    const auto size = in.tellg();
    if (size <= 0 || static_cast<std::uint64_t>(size) > most) return false;
    in.seekg(0);
    out.resize(static_cast<std::size_t>(size));
    in.read(reinterpret_cast<char*>(out.data()), size);
    return static_cast<bool>(in);
}

// A file of the player's data (`tail` from the data folder, with forward slashes).
bool data_file(const openrac::Mod& mod, const std::string& tail, std::vector<unsigned char>& out, std::size_t most = 64u << 20) {
    for (const fs::path& folder : data_folders(mod))
        if (read_file(folder / path_of(tail), out, most)) return true;
    return false;
}

// ---------------------------------------------------------------------------------------------
// Texture packs (OpenRAC's docs/port/TEXTURE_PACKS.md): pictures of the player's that the port draws
// in place of the game's textures. Two kinds, as the port reads them (their names: texture_pack.hpp):
// - the player's own pack, <data>/texture_packs/<game id>/ and any folder under it;
// - a PCSX2 pack, the "replacements" folder the launcher names to the game
//   (OPENRAC_PCSX2_TEXTURE_PACK). The player's own comes first where both have a picture.
//
// The port swaps them into what the game itself draws: the HUD, the game's own menus, the crosshair
// in play. The mod's page is drawn with pictures the mod makes of the same textures from the game's
// memory (game_art.ipp), which the port knows nothing of, and the mod interface has no call that
// draws a texture of the game's or names its replacement. So the mod names each texture it reads as
// the port would and takes the pack's picture of that name itself: a pack with a sharper font, button
// icons or crosshairs has them on the mod's page as well.
//
// Read: PNGs, and a PCSX2 pack's DDS files; of the player's own pack an animated texture's first
// frame too (<name>/0001.png). A texture the pack has only as KTX2, SVG or GIF stays the game's own
// on the page (a pack is advised to keep a PNG beside those). Followed: the port's two switches
// (texture_pack: every pack, the launcher's Textures switch; own_texture_pack: the player's own).
//
// The packs are read on a thread of their own, as the port reads its pictures: a large pack's
// folder takes a while to walk and a large picture a while to read, and the game must not wait for
// either. The page is drawn with the game's own pictures until the packs' are there (pack_answers).
//
// A font no pack has a picture of is made sharp on the same thread (sharp_font.hpp), as the port
// draws the game's own text; a pack's font is drawn as its maker made it, as the port draws it.
// ---------------------------------------------------------------------------------------------

// A picture: RGBA, top row first. As the game's texels are (128 opaque) until doubled() makes it the
// overlay's.
struct Texels {
    int w = 0, h = 0;
    std::vector<std::uint8_t> rgba;
};

// One of the game's 8-bit textures as it has it: a texel a byte, row by row, and its 256 colors in
// the order the texels count them (R, G, B, A; 128 opaque).
struct GameTexture {
    int w_log2 = 0, h_log2 = 0;
    std::vector<std::uint8_t> texels;
    std::array<std::uint8_t, 256 * 4> palette{};

    int w() const { return 1 << w_log2; }
    int h() const { return 1 << h_log2; }
    Texels picture() const {
        Texels out;
        out.w = w(), out.h = h();
        out.rgba.resize(texels.size() * 4);
        for (std::size_t t = 0; t < texels.size(); ++t) std::memcpy(&out.rgba[4 * t], &palette[4 * texels[t]], 4);
        return out;
    }
};

// A switch of OpenRAC's own settings file (`key = 0` or `1`); `fallback` where it is not there.
bool port_switch(const openrac::Mod& mod, const char* key, bool fallback) {
    const std::string path = kbm_settings_path(mod);
    std::ifstream in;
    if (!path.empty()) in.open(path_of(path));
    for (std::string line; in && std::getline(in, line);) {
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        const auto trimmed = [](const std::string& v) {
            const auto a = v.find_first_not_of(" \t\r\n\""), b = v.find_last_not_of(" \t\r\n\"");
            return a == std::string::npos ? std::string() : v.substr(a, b - a + 1);
        };
        if (trimmed(line.substr(0, eq)) != key) continue;
        const std::string v = trimmed(line.substr(eq + 1));
        return v == "1" || v == "true" || v == "on";
    }
    return fallback;
}

// `from` resized to w x h: each texel of the result the average of what it covers (a tent as wide
// as the step between them, a texel wide at least), its colors weighted by how opaque they are.
Texels resized(const Texels& from, int w, int h) {
    if (from.w == w && from.h == h) return from;
    struct Tap {
        int at;
        float weight;
    };
    const auto taps = [](int size, int into) {
        std::vector<std::vector<Tap>> all(static_cast<std::size_t>(into));
        const float step = static_cast<float>(size) / into, reach = std::fmax(1.0f, step);
        for (int i = 0; i < into; ++i) {
            const float middle = (i + 0.5f) * step - 0.5f;
            float sum = 0;
            for (int s = static_cast<int>(std::floor(middle - reach)); s <= static_cast<int>(std::ceil(middle + reach)); ++s) {
                const float weight = 1.0f - std::fabs(s - middle) / reach;
                if (weight <= 0) continue;
                all[i].push_back({std::clamp(s, 0, size - 1), weight});
                sum += weight;
            }
            for (Tap& t : all[i]) t.weight /= sum;
        }
        return all;
    };
    // Across, then down; the colors times their alpha in between.
    const auto across = taps(from.w, w), down = taps(from.h, h);
    std::vector<float> rows(static_cast<std::size_t>(w) * from.h * 4);
    for (int y = 0; y < from.h; ++y)
        for (int x = 0; x < w; ++x) {
            float sum[4] = {};
            for (const Tap& t : across[x]) {
                const std::uint8_t* q = &from.rgba[4 * (static_cast<std::size_t>(y) * from.w + t.at)];
                const float a = q[3] * t.weight;
                sum[0] += q[0] * a, sum[1] += q[1] * a, sum[2] += q[2] * a, sum[3] += a;
            }
            std::memcpy(&rows[4 * (static_cast<std::size_t>(y) * w + x)], sum, sizeof sum);
        }
    Texels out;
    out.w = w, out.h = h;
    out.rgba.resize(static_cast<std::size_t>(w) * h * 4);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            float sum[4] = {};
            for (const Tap& t : down[y]) {
                const float* q = &rows[4 * (static_cast<std::size_t>(t.at) * w + x)];
                for (int k = 0; k < 4; ++k) sum[k] += q[k] * t.weight;
            }
            std::uint8_t* q = &out.rgba[4 * (static_cast<std::size_t>(y) * w + x)];
            for (int k = 0; k < 3; ++k) q[k] = static_cast<std::uint8_t>(sum[3] > 1e-3f ? std::clamp(sum[k] / sum[3] + 0.5f, 0.0f, 255.0f) : 0);
            q[3] = static_cast<std::uint8_t>(std::clamp(sum[3] + 0.5f, 0.0f, 255.0f));
        }
    return out;
}

// The game's texels as a picture of the overlay's: each channel doubled (the GS draws a texel of
// 128 at a plain color's full strength, and its alpha of 128 opaque).
void doubled(std::vector<std::uint8_t>& rgba) {
    for (std::uint8_t& v : rgba) v = static_cast<std::uint8_t>(std::min(255, v * 2));
}

// A texture the page asks a better picture of, and that picture.
struct PackAsk {
    int slot = 0;       // the page's own number for it
    GameTexture own;    // the texture as the game has it
    int most = 8;       // the largest multiple of its size worth having
    bool text = false;  // a font's sheet: where no pack has a picture of it, the game's own made sharp
};
struct PackAnswer {
    int slot = 0;
    int scale = 1;   // how many times the texture's size the picture is, each way: a whole number
    Texels picture;  // a picture of the overlay's (255 opaque)
};

// The reader: a thread out on one job at a time (the packs read, once a run, and the fonts made sharp;
// later the fonts alone, at another size). While a job is out (`thread` joinable) all below `want` is
// the job's own; the game's thread has it back when the job has set `done` (pack_answers).
struct PackReader {
    std::thread thread;
    std::atomic<bool> quit{false}, done{false};
    std::atomic<int> want{0};  // the size the page wants its text sharp at (pack_text_size); 0 not said yet
    std::vector<PackAsk> asks;  // the page's textures
    std::vector<char> packed;   // which of them a pack has a picture of
    fs::path own, pcsx2;        // the two packs' folders; empty for none, or one switched off
    int sharp = 0;              // the size the text was last made sharp at
    // A job's results.
    std::vector<PackAnswer> answers;
    std::vector<std::string> notes;            // what could not be used, for the log
    std::size_t own_used = 0, pcsx2_used = 0;  // the packs' answers, from each
    double seconds = 0;
};
PackReader g_pack;

// The game's fonts are drawn sharp where no pack has a picture of them, as OpenRAC draws the game's
// own text (sharp_font.hpp): their sheets made a few times as large, for a screen that shows a texel
// of them about that many pixels wide. The size until the page says (it has not been drawn yet, or
// the screen's size cannot be read): a 1080-line screen's.
constexpr int kTextSize = 3;
// The page, as it is drawn: `pixels` of the screen to a texel of its text (0: not known).
void pack_text_size(float pixels) {
    if (pixels > 0) g_pack.want = std::clamp(static_cast<int>(std::ceil(pixels - 0.05f)), 2, 6);
}

// A pack's picture of a texture, read from `path` (a PNG, or a PCSX2 pack's DDS): `scale` times the
// texture's size each way, a whole number from 1 to `most` (a picture of another size or shape is
// resized to the nearest), so that what the page cuts from the texture by its texels it cuts from
// the picture alike.
bool pack_read(const fs::path& path, const PackAsk& ask, PackAnswer& out) {
    constexpr int kLargest = 8192;  // a side of a picture worth reading
    std::vector<unsigned char> bytes;
    if (!read_file(path, bytes, 64u << 20)) return false;
    Texels read;
    std::string kind = path.extension().u8string();
    for (char& c : kind) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (kind == ".dds") {
        if (!pack::dds_picture(bytes, kLargest, read.w, read.h, read.rgba)) return false;
    } else {
        int n = 0;
        if (!stbi_info_from_memory(bytes.data(), static_cast<int>(bytes.size()), &read.w, &read.h, &n) || read.w < 1 || read.h < 1
            || read.w > kLargest || read.h > kLargest)
            return false;
        unsigned char* rgba = stbi_load_from_memory(bytes.data(), static_cast<int>(bytes.size()), &read.w, &read.h, &n, 4);
        if (rgba == nullptr) return false;
        read.rgba.assign(rgba, rgba + static_cast<std::size_t>(read.w) * read.h * 4);
        stbi_image_free(rgba);
    }
    out.slot = ask.slot;
    out.scale = std::clamp(static_cast<int>(std::lround(static_cast<float>(read.w) / ask.own.w())), 1, ask.most);
    out.picture = resized(read, ask.own.w() * out.scale, ask.own.h() * out.scale);
    doubled(out.picture.rgba);
    return true;
}

// Every file under `folder`, to `each` (its path), until the reader is told to stop.
template <typename Each>
void pack_walk(const fs::path& folder, Each each) {
    std::error_code e;
    for (auto it = fs::recursive_directory_iterator(folder, fs::directory_options::skip_permission_denied, e);
         !e && it != fs::recursive_directory_iterator() && !g_pack.quit; it.increment(e))
        each(*it);
}

// The packs' folders walked for the pictures named as textures, then the asked ones read.
void pack_find() {
    std::unordered_map<std::uint64_t, fs::path> own;
    std::unordered_map<std::string, fs::path> pcsx2;
    if (!g_pack.own.empty()) {
        std::unordered_map<std::uint64_t, fs::path> frames;  // an animated texture's first
        pack_walk(g_pack.own, [&](const fs::directory_entry& entry) {
            const fs::path& path = entry.path();
            std::uint64_t name = 0;
            std::error_code ignored;
            if (entry.is_directory(ignored)) {
                if (pack::own_name_of(path.filename().u8string(), name) && fs::is_regular_file(path / "0001.png", ignored)) frames[name] = path / "0001.png";
            } else if (path.extension() == ".png" && pack::own_name_of(path.stem().u8string(), name)) {
                own.emplace(name, path);
            }
        });
        // (An animation comes before a still picture of the same name, as the port has it.)
        for (auto& [name, path] : frames) own.insert_or_assign(name, std::move(path));
    }
    if (!g_pack.pcsx2.empty()) {
        pack_walk(g_pack.pcsx2, [&](const fs::directory_entry& entry) {
            const fs::path& path = entry.path();
            std::string kind = path.extension().u8string();
            for (char& c : kind) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (kind != ".png" && kind != ".dds") return;
            if (const std::string name = pack::pcsx2_name_of(path.stem().u8string()); !name.empty()) pcsx2.emplace(name, path);
        });
    }
    for (std::size_t i = 0; i < g_pack.asks.size() && !g_pack.quit; ++i) {
        const PackAsk& ask = g_pack.asks[i];
        const fs::path* file = nullptr;
        bool from_own = false;
        if (!own.empty()) {
            const Texels picture = ask.own.picture();
            if (const auto found = own.find(pack::own_name(picture.w, picture.h, picture.rgba.data())); found != own.end()) file = &found->second, from_own = true;
        }
        if (file == nullptr && !pcsx2.empty()) {
            const auto found = pcsx2.find(pack::pcsx2_name(ask.own.texels.data(), ask.own.w_log2, ask.own.h_log2, ask.own.palette.data()));
            if (found != pcsx2.end()) file = &found->second;
        }
        if (file == nullptr) continue;
        PackAnswer answer;
        if (pack_read(*file, ask, answer)) {
            g_pack.answers.push_back(std::move(answer));
            g_pack.packed[i] = 1;
            ++(from_own ? g_pack.own_used : g_pack.pcsx2_used);
        } else {
            g_pack.notes.push_back(file->filename().u8string() + " is not a picture the page can use: the game's own is drawn there");
        }
    }
}

// A job, on the reader's thread: the packs read (`packs`), then each font no pack has a picture of
// made sharp at `sharp` times its size.
void pack_run(bool packs, int sharp) {
    const auto start = std::chrono::steady_clock::now();
    if (packs) pack_find();
    for (std::size_t i = 0; i < g_pack.asks.size() && !g_pack.quit; ++i) {
        const PackAsk& ask = g_pack.asks[i];
        if (!ask.text || g_pack.packed[i]) continue;
        const Texels own = ask.own.picture();
        PackAnswer answer;
        answer.slot = ask.slot, answer.scale = sharp;
        answer.picture.w = own.w * sharp, answer.picture.h = own.h * sharp;
        answer.picture.rgba = sharp::sheet(own.rgba.data(), own.w, own.h, sharp);
        doubled(answer.picture.rgba);
        g_pack.answers.push_back(std::move(answer));
    }
    g_pack.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    g_pack.done = true;
}

// Sends the reader out (it is in).
void pack_job(bool packs, int sharp) {
    g_pack.done = false;
    g_pack.answers.clear(), g_pack.notes.clear();
    g_pack.own_used = g_pack.pcsx2_used = 0;
    g_pack.sharp = sharp;
    g_pack.thread = std::thread([packs, sharp] { pack_run(packs, sharp); });
}

// The page's textures, once a run: the player's packs read for them (those they have switched on),
// and the fonts made sharp.
void pack_start(const openrac::Mod& mod, std::vector<PackAsk> asks) {
    if (!g_pack.asks.empty() || g_pack.thread.joinable()) return;
    g_pack.asks = std::move(asks);
    g_pack.packed.assign(g_pack.asks.size(), 0);
    if (!port_switch(mod, "texture_pack", true)) {
        mod.info("texture packs: switched off in OpenRAC's settings: the page's pictures are the game's own");
    } else {
        std::error_code e;
        if (port_switch(mod, "own_texture_pack", true)) {
            const fs::path tail = fs::path("texture_packs") / ("rac2-" + std::string(mod.version()));
            for (const fs::path& data : data_folders(mod)) {
                if (!fs::is_directory(data / tail, e)) continue;
                g_pack.own = data / tail;
                break;
            }
        }
        if (const char* folder = std::getenv("OPENRAC_PCSX2_TEXTURE_PACK"); folder != nullptr && *folder != 0 && fs::is_directory(path_of(folder), e))
            g_pack.pcsx2 = path_of(folder);
    }
    const int want = g_pack.want;
    pack_job(!g_pack.own.empty() || !g_pack.pcsx2.empty(), want != 0 ? want : kTextSize);
}

// The job's pictures, on the tick the reader is back with them (true then). The page's text is
// wanted at another size than it was made sharp at (the window resized, the page first drawn on a
// large screen): the reader sent out again for that, once it is in.
bool pack_answers(const openrac::Mod& mod, std::vector<PackAnswer>& out) {
    if (!g_pack.thread.joinable()) {
        const int want = g_pack.want;
        if (!g_pack.asks.empty() && want != 0 && want != g_pack.sharp) pack_job(false, want);
        return false;
    }
    if (!g_pack.done) return false;
    g_pack.thread.join();
    out = std::move(g_pack.answers);
    g_pack.answers.clear();
    for (const std::string& note : g_pack.notes) mod.warn("texture packs: " + note);
    return true;
}

// The game ends: the reader with it, before the library goes.
void pack_stop() {
    g_pack.quit = true;
    if (g_pack.thread.joinable()) g_pack.thread.join();
}
