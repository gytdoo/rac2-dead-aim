// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim: the game's own figures for the menu's previews. A model as the port's level extraction
// writes it from the player's disc (a glTF binary, skinned), thinned for a small picture; a class's
// sequences as the running game keeps them in memory, their frames unpacked; a pose's joints, and
// the model's vertices in it. Nothing of the game is in the mod: all of it is read at run time.
//
// The layout of a class, of its sequences and of the hero's packed frames is as the OpenRAC
// project's Going Commando decompilation reads them (AdvanceAndDecodeAnimationFrames and the frame
// decoder it calls), and a pose's arithmetic as OpenRAC's notes describe it
// (docs/engine/systems/MOBY_ANIMATION.md). Written for this mod from those descriptions.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace heromodel {

struct Vec3 {
    float x = 0, y = 0, z = 0;
};
struct Quat {
    float x = 0, y = 0, z = 0, w = 1;
};
// Three rows of four: a turn (and scale) and a place.
struct Mat34 {
    float m[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
};
inline Mat34 operator*(const Mat34& a, const Mat34& b) {
    Mat34 o;
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 4; ++c)
            o.m[r * 4 + c] = a.m[r * 4] * b.m[c] + a.m[r * 4 + 1] * b.m[4 + c] + a.m[r * 4 + 2] * b.m[8 + c] + (c == 3 ? a.m[r * 4 + 3] : 0.0f);
    }
    return o;
}
inline Vec3 operator*(const Mat34& a, Vec3 v) {
    return {a.m[0] * v.x + a.m[1] * v.y + a.m[2] * v.z + a.m[3], a.m[4] * v.x + a.m[5] * v.y + a.m[6] * v.z + a.m[7],
            a.m[8] * v.x + a.m[9] * v.y + a.m[10] * v.z + a.m[11]};
}
inline Vec3 place_of(const Mat34& a) { return {a.m[3], a.m[7], a.m[11]}; }
// A turn about the up axis (z) through `at`, `angle` radians.
inline Mat34 turn_about_up(Vec3 at, float angle) {
    const float c = std::cos(angle), s = std::sin(angle);
    Mat34 o;
    o.m[0] = c, o.m[1] = -s, o.m[4] = s, o.m[5] = c;
    o.m[3] = at.x - (c * at.x - s * at.y), o.m[7] = at.y - (s * at.x + c * at.y);
    return o;
}
// Tipped forward by `angle` about its own left (+y) through its origin: its up toward its front.
inline Mat34 tip_forward(float angle) {
    const float c = std::cos(angle), s = std::sin(angle);
    Mat34 o;
    o.m[0] = c, o.m[2] = s, o.m[8] = -s, o.m[10] = c;
    return o;
}
// A figure's frame in the world: at `at`, facing `yaw` (from +x toward +y), `scale` units a model unit.
inline Mat34 stand_at(Vec3 at, float yaw, float scale) {
    const float c = std::cos(yaw) * scale, s = std::sin(yaw) * scale;
    Mat34 o;
    o.m[0] = c, o.m[1] = -s, o.m[3] = at.x, o.m[4] = s, o.m[5] = c, o.m[7] = at.y, o.m[10] = scale, o.m[11] = at.z;
    return o;
}

// ---------------------------------------------------------------------------------------------
// A glTF binary read
// ---------------------------------------------------------------------------------------------

// JSON, as much of it as a model's header uses.
struct Json {
    enum Kind { Null, Bool, Num, Str, Arr, Obj } kind = Null;
    double num = 0;
    std::string str;
    std::vector<Json> items;
    std::vector<std::pair<std::string, Json>> fields;

    const Json& get(const char* key) const {
        static const Json none;
        for (const auto& f : fields)
            if (f.first == key) return f.second;
        return none;
    }
    const Json& at(std::size_t i) const {
        static const Json none;
        return i < items.size() ? items[i] : none;
    }
    bool has(const char* key) const { return get(key).kind != Null; }
    // (A number past any place in a file: the fallback.)
    long whole(long fallback = -1) const { return kind == Num && num > -2.0e9 && num < 2.0e9 ? static_cast<long>(num) : fallback; }
};

struct JsonReader {
    const char* p;
    const char* end;
    void space() {
        while (p < end && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) ++p;
    }
    bool text(std::string& out) {
        if (p >= end || *p != '"') return false;
        for (++p; p < end && *p != '"'; ++p) {
            if (*p != '\\') {
                out.push_back(*p);
                continue;
            }
            if (++p >= end) return false;
            if (*p == 'u') {  // (a model's names are plain: any other letter is kept as a mark)
                if (end - p < 5) return false;
                p += 4;
                out.push_back('?');
            } else {
                out.push_back(*p == 'n' ? '\n' : *p == 't' ? '\t' : *p == 'r' ? '\r' : *p == 'b' ? '\b' : *p == 'f' ? '\f' : *p);
            }
        }
        if (p >= end) return false;
        ++p;
        return true;
    }
    bool value(Json& out, int depth) {
        if (depth > 48) return false;
        space();
        if (p >= end) return false;
        if (*p == '{') {
            out.kind = Json::Obj;
            ++p;
            space();
            if (p < end && *p == '}') return ++p, true;
            for (;;) {
                space();
                std::pair<std::string, Json> field;
                if (!text(field.first)) return false;
                space();
                if (p >= end || *p != ':') return false;
                ++p;
                if (!value(field.second, depth + 1)) return false;
                out.fields.push_back(std::move(field));
                space();
                if (p < end && *p == ',') {
                    ++p;
                    continue;
                }
                if (p < end && *p == '}') return ++p, true;
                return false;
            }
        }
        if (*p == '[') {
            out.kind = Json::Arr;
            ++p;
            space();
            if (p < end && *p == ']') return ++p, true;
            for (;;) {
                out.items.emplace_back();
                if (!value(out.items.back(), depth + 1)) return false;
                space();
                if (p < end && *p == ',') {
                    ++p;
                    continue;
                }
                if (p < end && *p == ']') return ++p, true;
                return false;
            }
        }
        if (*p == '"') {
            out.kind = Json::Str;
            return text(out.str);
        }
        const auto word = [&](const char* w) {
            const std::size_t n = std::strlen(w);
            if (static_cast<std::size_t>(end - p) < n || std::memcmp(p, w, n) != 0) return false;
            p += n;
            return true;
        };
        if (word("true")) return out.kind = Json::Bool, out.num = 1, true;
        if (word("false")) return out.kind = Json::Bool, true;
        if (word("null")) return true;
        char number[40];
        std::size_t n = 0;
        while (p < end && n + 1 < sizeof number && (std::strchr("+-.eE", *p) != nullptr || (*p >= '0' && *p <= '9'))) number[n++] = *p++;
        if (n == 0) return false;
        number[n] = 0;
        out.kind = Json::Num;
        out.num = std::strtod(number, nullptr);
        return true;
    }
};

// A model as its file has it: every piece's vertices together, each with the joints it follows.
struct RawModel {
    std::vector<Vec3> pos;
    std::vector<std::array<std::uint8_t, 4>> joints;
    std::vector<std::array<float, 4>> weights;
    std::vector<std::uint32_t> tris;  // three a triangle
    std::vector<Mat34> inverse_bind;  // a joint each: from the model to the joint, as it was bound
};

inline std::uint32_t le32(const unsigned char* b) {
    return static_cast<std::uint32_t>(b[0]) | static_cast<std::uint32_t>(b[1]) << 8 | static_cast<std::uint32_t>(b[2]) << 16 |
           static_cast<std::uint32_t>(b[3]) << 24;
}

// An accessor's numbers, as floats (`comps` a piece). False if any of it is outside the file.
inline bool glb_numbers(const Json& doc, const unsigned char* bin, std::size_t bin_size, long index, std::vector<float>& out, int& comps) {
    const Json& acc = doc.get("accessors").at(static_cast<std::size_t>(index));
    if (index < 0 || acc.kind != Json::Obj) return false;
    const Json& view = doc.get("bufferViews").at(static_cast<std::size_t>(acc.get("bufferView").whole()));
    if (view.kind != Json::Obj || view.get("buffer").whole(0) != 0) return false;
    const std::string& type = acc.get("type").str;
    comps = type == "SCALAR" ? 1 : type == "VEC2" ? 2 : type == "VEC3" ? 3 : type == "VEC4" ? 4 : type == "MAT4" ? 16 : 0;
    const long kind = acc.get("componentType").whole(), count = acc.get("count").whole(0);
    const int wide = kind == 5126 || kind == 5125 ? 4 : kind == 5123 || kind == 5122 ? 2 : kind == 5121 || kind == 5120 ? 1 : 0;
    if (comps == 0 || wide == 0 || count <= 0 || count > 4000000) return false;
    const std::int64_t piece = comps * wide, stride = view.get("byteStride").whole(comps * wide);
    const std::int64_t start = std::int64_t{view.get("byteOffset").whole(0)} + acc.get("byteOffset").whole(0);
    if (stride < piece || start < 0 || start + stride * (count - 1) + piece > static_cast<std::int64_t>(bin_size)) return false;
    const bool normalized = acc.get("normalized").kind == Json::Bool && acc.get("normalized").num != 0;
    out.resize(static_cast<std::size_t>(count) * comps);
    for (long i = 0; i < count; ++i) {
        const unsigned char* b = bin + start + stride * i;
        for (int c = 0; c < comps; ++c, b += wide) {
            float v = 0;
            switch (kind) {
            case 5126:
                std::memcpy(&v, b, 4);
                if (!std::isfinite(v)) return false;
                break;
            case 5125: v = static_cast<float>(le32(b)); break;
            case 5123: v = static_cast<float>(b[0] | b[1] << 8) / (normalized ? 65535.0f : 1.0f); break;
            case 5122: v = static_cast<float>(static_cast<std::int16_t>(b[0] | b[1] << 8)) / (normalized ? 32767.0f : 1.0f); break;
            case 5121: v = static_cast<float>(b[0]) / (normalized ? 255.0f : 1.0f); break;
            default: v = static_cast<float>(static_cast<std::int8_t>(b[0])) / (normalized ? 127.0f : 1.0f); break;
            }
            out[static_cast<std::size_t>(i) * comps + c] = v;
        }
    }
    return true;
}

// The model in a glTF binary: every mesh's triangles, its first skin's joints. False if it is not one
// this reads (the file is the player's own data: nothing of it is trusted to be whole).
inline bool read_glb(const std::vector<unsigned char>& file, RawModel& out) {
    if (file.size() < 28 || le32(file.data()) != 0x46546C67u) return false;
    const std::size_t json_size = le32(file.data() + 12);
    if (le32(file.data() + 16) != 0x4E4F534Au || json_size > file.size() - 20) return false;
    const std::size_t bin_at = 20 + json_size;
    if (bin_at + 8 > file.size() || le32(file.data() + bin_at + 4) != 0x004E4942u) return false;
    const std::size_t bin_size = le32(file.data() + bin_at);
    if (bin_size > file.size() - bin_at - 8) return false;
    const unsigned char* bin = file.data() + bin_at + 8;
    Json doc;
    JsonReader reader{reinterpret_cast<const char*>(file.data()) + 20, reinterpret_cast<const char*>(file.data()) + 20 + json_size};
    if (!reader.value(doc, 0) || doc.kind != Json::Obj) return false;

    out = RawModel();
    std::vector<float> v;
    int comps = 0;
    for (const Json& mesh : doc.get("meshes").items) {
        for (const Json& prim : mesh.get("primitives").items) {
            if (prim.get("mode").whole(4) != 4) continue;  // triangles only
            const Json& attrs = prim.get("attributes");
            const std::size_t base = out.pos.size();
            if (!glb_numbers(doc, bin, bin_size, attrs.get("POSITION").whole(), v, comps) || comps != 3) return false;
            const std::size_t count = v.size() / 3;
            for (std::size_t i = 0; i < count; ++i) out.pos.push_back({v[i * 3], v[i * 3 + 1], v[i * 3 + 2]});
            out.joints.resize(base + count, {0, 0, 0, 0});
            out.weights.resize(base + count, {1, 0, 0, 0});
            if (attrs.has("JOINTS_0") && attrs.has("WEIGHTS_0")) {
                if (!glb_numbers(doc, bin, bin_size, attrs.get("JOINTS_0").whole(), v, comps) || comps != 4 || v.size() != count * 4) return false;
                for (std::size_t i = 0; i < count; ++i)
                    for (int c = 0; c < 4; ++c) out.joints[base + i][c] = static_cast<std::uint8_t>(std::clamp(v[i * 4 + c], 0.0f, 255.0f));
                if (!glb_numbers(doc, bin, bin_size, attrs.get("WEIGHTS_0").whole(), v, comps) || comps != 4 || v.size() != count * 4) return false;
                for (std::size_t i = 0; i < count; ++i) {
                    float sum = 0;
                    for (int c = 0; c < 4; ++c) sum += std::fmax(0.0f, v[i * 4 + c]);
                    for (int c = 0; c < 4; ++c) out.weights[base + i][c] = sum > 1e-6f ? std::fmax(0.0f, v[i * 4 + c]) / sum : (c == 0 ? 1.0f : 0.0f);
                }
            }
            if (prim.has("indices")) {
                if (!glb_numbers(doc, bin, bin_size, prim.get("indices").whole(), v, comps) || comps != 1) return false;
                for (std::size_t i = 0; i + 2 < v.size(); i += 3) {
                    if (v[i] < 0 || v[i + 1] < 0 || v[i + 2] < 0) return false;
                    const std::uint32_t t[3] = {static_cast<std::uint32_t>(v[i]), static_cast<std::uint32_t>(v[i + 1]), static_cast<std::uint32_t>(v[i + 2])};
                    if (t[0] >= count || t[1] >= count || t[2] >= count) return false;
                    for (const std::uint32_t k : t) out.tris.push_back(static_cast<std::uint32_t>(base) + k);
                }
            } else {
                for (std::size_t i = 0; i + 2 < count; i += 3)
                    for (std::size_t k = 0; k < 3; ++k) out.tris.push_back(static_cast<std::uint32_t>(base + i + k));
            }
        }
    }
    const Json& skin = doc.get("skins").at(0);
    if (skin.kind == Json::Obj && skin.has("inverseBindMatrices")) {
        if (!glb_numbers(doc, bin, bin_size, skin.get("inverseBindMatrices").whole(), v, comps) || comps != 16) return false;
        for (std::size_t i = 0; i + 15 < v.size(); i += 16) {  // (a column after a column in the file)
            Mat34 m;
            for (int r = 0; r < 3; ++r)
                for (int c = 0; c < 4; ++c) m.m[r * 4 + c] = v[i + c * 4 + r];
            out.inverse_bind.push_back(m);
        }
    }
    if (out.inverse_bind.empty()) out.inverse_bind.emplace_back();
    for (auto& j : out.joints)
        for (auto& k : j)
            if (k >= out.inverse_bind.size()) return false;
    return !out.pos.empty() && !out.tris.empty() && out.inverse_bind.size() <= 255;
}

// ---------------------------------------------------------------------------------------------
// The model thinned
// ---------------------------------------------------------------------------------------------

// A model to draw: its vertices where the file's share a place made one, or all those within a cell
// made one; its triangles; and its edges, each with the triangles on its two sides (-1: none), for
// the outline.
struct Lod {
    struct Edge {
        std::uint16_t a, b;
        std::int32_t f0, f1;
    };
    std::vector<Vec3> pos;
    std::vector<std::array<std::uint8_t, 4>> joints;
    std::vector<std::array<float, 4>> weights;
    std::vector<std::array<std::uint16_t, 3>> tris;
    std::vector<Edge> edges;
    Vec3 low, high;  // its reach, as it was bound
};

// `cell`: the size of a cell (the model's units); 0: only the vertices at one place made one. Only
// vertices that follow the same joint most are made one: two limbs that lie together as the model was
// bound (his feet, his hands at his sides) stay two, and nothing is stretched between them as they
// part. A cell's vertex is the one of its own nearest their middle, so it keeps a real vertex's joints.
// False if the model is too large to draw.
inline bool thin(const RawModel& raw, float cell, Lod& out) {
    out = Lod();
    const float size = cell > 0 ? cell : 1.0f / 1024.0f;
    struct Key {
        std::int32_t x, y, z, joint;
        bool operator==(const Key& o) const { return x == o.x && y == o.y && z == o.z && joint == o.joint; }
    };
    struct KeyHash {
        std::size_t operator()(const Key& k) const {
            std::uint64_t h = 0x9E3779B97F4A7C15ull;
            for (const std::int32_t v : {k.x, k.y, k.z, k.joint}) h = (h ^ static_cast<std::uint32_t>(v)) * 0x100000001B3ull, h ^= h >> 29;
            return static_cast<std::size_t>(h);
        }
    };
    const auto key_of = [&](std::size_t i) {
        const auto part = [&](float v) { return static_cast<std::int32_t>(std::clamp(cell > 0 ? std::floor(v / size) : std::round(v / size), -2.0e9f, 2.0e9f)); };
        int most = 0;
        for (int c = 1; c < 4; ++c)
            if (raw.weights[i][c] > raw.weights[i][most]) most = c;
        return Key{part(raw.pos[i].x), part(raw.pos[i].y), part(raw.pos[i].z), raw.joints[i][most]};
    };
    std::unordered_map<Key, std::uint32_t, KeyHash> cells;
    std::vector<std::uint32_t> cell_of(raw.pos.size());
    std::vector<Vec3> mid;
    std::vector<std::uint32_t> members;
    for (std::size_t i = 0; i < raw.pos.size(); ++i) {
        const auto found = cells.try_emplace(key_of(i), static_cast<std::uint32_t>(mid.size()));
        if (found.second) mid.push_back({0, 0, 0}), members.push_back(0);
        const std::uint32_t c = found.first->second;
        cell_of[i] = c;
        mid[c].x += raw.pos[i].x, mid[c].y += raw.pos[i].y, mid[c].z += raw.pos[i].z;
        ++members[c];
    }
    if (mid.size() > 65535) return false;
    std::vector<float> nearest(mid.size(), 1e30f);
    std::vector<std::uint32_t> pick(mid.size(), 0);
    for (std::size_t i = 0; i < raw.pos.size(); ++i) {
        const std::uint32_t c = cell_of[i];
        const float n = static_cast<float>(members[c]);
        const float dx = raw.pos[i].x - mid[c].x / n, dy = raw.pos[i].y - mid[c].y / n, dz = raw.pos[i].z - mid[c].z / n;
        const float d = dx * dx + dy * dy + dz * dz;
        if (d < nearest[c]) nearest[c] = d, pick[c] = static_cast<std::uint32_t>(i);
    }
    out.low = {1e30f, 1e30f, 1e30f}, out.high = {-1e30f, -1e30f, -1e30f};
    for (std::size_t c = 0; c < mid.size(); ++c) {
        const Vec3 p = raw.pos[pick[c]];
        out.pos.push_back(p);
        out.joints.push_back(raw.joints[pick[c]]);
        out.weights.push_back(raw.weights[pick[c]]);
        out.low = {std::fmin(out.low.x, p.x), std::fmin(out.low.y, p.y), std::fmin(out.low.z, p.z)};
        out.high = {std::fmax(out.high.x, p.x), std::fmax(out.high.y, p.y), std::fmax(out.high.z, p.z)};
    }
    std::unordered_set<std::uint64_t> seen;
    std::unordered_map<std::uint32_t, std::uint32_t> edge_at;
    for (std::size_t i = 0; i + 2 < raw.tris.size(); i += 3) {
        std::uint16_t t[3] = {static_cast<std::uint16_t>(cell_of[raw.tris[i]]), static_cast<std::uint16_t>(cell_of[raw.tris[i + 1]]),
                              static_cast<std::uint16_t>(cell_of[raw.tris[i + 2]])};
        if (t[0] == t[1] || t[1] == t[2] || t[0] == t[2]) continue;
        // A triangle the thinning turned over (its corners moved past each other) is wound back to look
        // the way it did: one left looking inward among its neighbors is a hole in him with an outline
        // round it (two on the back of his head, in the small picture's model).
        {
            const auto normal_of = [](const Vec3& a, const Vec3& b, const Vec3& c) {
                const Vec3 u{b.x - a.x, b.y - a.y, b.z - a.z}, v{c.x - a.x, c.y - a.y, c.z - a.z};
                return Vec3{u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
            };
            const Vec3 was = normal_of(raw.pos[raw.tris[i]], raw.pos[raw.tris[i + 1]], raw.pos[raw.tris[i + 2]]);
            const Vec3 is = normal_of(out.pos[t[0]], out.pos[t[1]], out.pos[t[2]]);
            if (was.x * is.x + was.y * is.y + was.z * is.z < 0) std::swap(t[1], t[2]);
        }
        std::uint16_t order[3] = {t[0], t[1], t[2]};
        std::sort(order, order + 3);
        if (!seen.insert(static_cast<std::uint64_t>(order[0]) << 32 | static_cast<std::uint64_t>(order[1]) << 16 | order[2]).second) continue;
        const std::int32_t face = static_cast<std::int32_t>(out.tris.size());
        out.tris.push_back({t[0], t[1], t[2]});
        for (int k = 0; k < 3; ++k) {
            const std::uint16_t a = std::min(t[k], t[(k + 1) % 3]), b = std::max(t[k], t[(k + 1) % 3]);
            const auto found = edge_at.try_emplace(static_cast<std::uint32_t>(a) << 16 | b, static_cast<std::uint32_t>(out.edges.size()));
            if (found.second) out.edges.push_back({a, b, face, -1});
            else if (out.edges[found.first->second].f1 < 0) out.edges[found.first->second].f1 = face;
        }
    }
    return !out.tris.empty();
}

// ---------------------------------------------------------------------------------------------
// A class's sequences, read from the game's memory
// ---------------------------------------------------------------------------------------------

// The game's memory, read with care: an address outside it reads as nothing and marks the reading bad.
struct Ram {
    const std::uint8_t* base = nullptr;
    std::uint32_t size = 0;
    mutable bool bad = false;

    bool has(std::uint32_t at, std::uint32_t len) const { return at >= 0x10000 && at < size && len <= size - at; }
    template <class T>
    T read(std::uint32_t at) const {
        T v{};
        if (!has(at, sizeof v)) return bad = true, v;
        std::memcpy(&v, base + at, sizeof v);
        return v;
    }
    std::uint8_t u8(std::uint32_t at) const { return read<std::uint8_t>(at); }
    std::int8_t s8(std::uint32_t at) const { return read<std::int8_t>(at); }
    std::uint16_t u16(std::uint32_t at) const { return read<std::uint16_t>(at); }
    std::int16_t s16(std::uint32_t at) const { return read<std::int16_t>(at); }
    std::uint32_t u32(std::uint32_t at) const { return read<std::uint32_t>(at); }
    float f32(std::uint32_t at) const { return read<float>(at); }
};

// A frame unpacked: a quaternion a joint (the game's shorts, 32768 to one), and its records: a
// joint's scale (4096 to one; flag 0x80: its children scale with it) or place (1024 to a model unit).
struct Frame {
    struct Record {
        std::int16_t v[3];
        std::uint8_t joint, flags;
    };
    float ticks = 1;  // how long it lasts
    std::vector<std::int16_t> quats;
    std::vector<Record> scales, places;
};
struct Sequence {
    std::vector<Frame> frames;
    float ticks = 0;  // all of it
};

// A class's layout (docs/engine/formats/MOBY.md).
constexpr std::uint32_t kClassJoints = 0x8, kClassSequences = 0xC, kClassRest = 0x18, kClassOnto = 0x1C, kClassScale = 0x24, kClassSequence = 0x48;
constexpr std::uint32_t kSeqFrames = 0x10, kSeqExtra = 0x13, kSeqFrame = 0x1C;

// A frame kept plain: its header (how fast it plays, its sizes), a quaternion a joint, its records.
inline bool plain_frame(const Ram& ram, std::uint32_t at, int joints, Frame& out) {
    const float rate = ram.f32(at);
    const std::uint32_t quat_bytes = ram.u16(at + 8), scales = ram.u16(at + 10), places_at = ram.u16(at + 12), places = ram.u16(at + 14);
    if (ram.bad || quat_bytes < static_cast<std::uint32_t>(joints) * 8 || scales > 255 || places > 255) return false;
    out.ticks = rate > 1e-4f && rate < 1e4f ? 1.0f / rate : 1.0f;
    out.quats.resize(static_cast<std::size_t>(joints) * 4);
    for (int i = 0; i < joints * 4; ++i) out.quats[i] = ram.s16(at + 16 + i * 2);
    const auto records = [&](std::uint32_t from, std::uint32_t count, std::vector<Frame::Record>& to) {
        for (std::uint32_t i = 0; i < count; ++i) {
            const std::uint32_t q = from + i * 8;
            to.push_back({{ram.s16(q), ram.s16(q + 2), ram.s16(q + 4)}, ram.u8(q + 6), ram.u8(q + 7)});
        }
    };
    records(at + 16 + quat_bytes, scales, out.scales);
    records(at + 16 + places_at, places, out.places);
    return !ram.bad;
}

// A frame packed (the hero's): each number its sequence's base, changed by the frame's streams (a
// byte, ten bits of a word, or a short of its own, by the base's low two bits); the fourth of each
// quaternion is what makes it whole, its sign a bit.
inline bool packed_frame(const Ram& ram, std::uint32_t table, std::uint32_t ref, int joints, Frame& out) {
    const std::uint32_t part = ref & 0x0FFFFFFFu, word = ram.u32(table);
    std::uint32_t words = part + 4, bytes = words + ((word >> 10) & 0x7FF), shorts = words + (word & 0x3FF), flags = words + (word >> 21);
    int shift = 22;
    out.ticks = static_cast<float>(ram.u16(part));
    if (out.ticks <= 0) out.ticks = 1;
    out.quats.resize(static_cast<std::size_t>(joints) * 4);
    for (int j = 0; j < joints; ++j) {
        for (int k = 0; k < 3; ++k) {
            std::int32_t v = ram.s16(table + 4 + j * 6 + k * 2);
            switch (v & 3) {
            case 1: v += ram.s8(bytes++) * 4; break;
            case 2: {
                const std::int32_t ten = static_cast<std::int32_t>(ram.u32(words) << shift) >> 22;
                v += ten * 4;
                shift -= 10;
                if (shift <= 0) shift = 22, words += 4;
                break;
            }
            case 3: v = ram.s16(shorts), shorts += 2; break;
            default: break;
            }
            out.quats[j * 4 + k] = static_cast<std::int16_t>(v);
        }
    }
    int bits = ram.u8(flags++), left = 8;
    for (int j = 0; j < joints; ++j) {
        const float x = out.quats[j * 4] / 32768.0f, y = out.quats[j * 4 + 1] / 32768.0f, z = out.quats[j * 4 + 2] / 32768.0f;
        const int w = std::min(static_cast<int>(std::sqrt(std::fmax(0.0f, 1.0f - x * x - y * y - z * z)) * 32768.0f), 0x7FFF);
        if (left <= 0) bits = ram.u8(flags++), left = 7;
        else --left;
        out.quats[j * 4 + 3] = static_cast<std::int16_t>(bits & 1 ? -w : w);
        bits >>= 1;
    }
    std::uint32_t rec = table + static_cast<std::uint32_t>(joints) * 6;
    const int counts[2] = {ram.u8(rec + 4), ram.u8(rec + 5)};
    rec += 6;
    std::uint32_t stream = flags;
    for (int which = 0; which < 2; ++which) {
        for (int i = 0; i < counts[which]; ++i, rec += 8) {
            int code = ram.u8(stream++);
            Frame::Record r{};
            for (int k = 0; k < 3; ++k, code >>= 2) {
                std::int32_t v = ram.s16(rec + k * 2);
                if ((code & 3) == 1) v += ram.s8(stream++) * 4;
                else if ((code & 3) == 2) v = ram.s16(stream), stream += 2;
                r.v[k] = static_cast<std::int16_t>(v);
            }
            r.joint = ram.u8(rec + 6), r.flags = ram.u8(rec + 7);
            (which == 0 ? out.scales : out.places).push_back(r);
        }
    }
    return !ram.bad;
}

// Sequence `index` of the class at `cls`. False if it has none, or it does not read whole.
inline bool read_sequence(const Ram& ram, std::uint32_t cls, int index, int joints, Sequence& out) {
    ram.bad = false;
    out = Sequence();
    if (index < 0 || index >= ram.u8(cls + kClassSequences)) return false;
    const std::uint32_t at = ram.u32(cls + kClassSequence + 4 * static_cast<std::uint32_t>(index));
    if (ram.bad || !ram.has(at, kSeqFrame)) return false;
    const std::uint32_t count = ram.u8(at + kSeqFrames), extra = ram.u8(at + kSeqExtra);
    if (count == 0) return false;
    out.frames.resize(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        const std::uint32_t ref = ram.u32(at + kSeqFrame + 4 * i);
        const bool ok = extra == 0xFF ? plain_frame(ram, ref, joints, out.frames[i]) : packed_frame(ram, at + kSeqFrame + 4 * count + 4 * extra, ref, joints, out.frames[i]);
        if (!ok) return false;
        for (const Frame::Record& r : out.frames[i].scales)
            if (r.joint >= 255) return false;
        out.ticks += out.frames[i].ticks;
    }
    return !ram.bad;
}

// A class's own: its joints (each one's parent, and its place from it at rest), and the sequences
// read of it. A part's set (the hero's weapon arm) has its own few joints: `onto` says which of the
// whole figure's each is.
struct AnimSet {
    int joints = 0;
    float scale = 1;  // the world's units a model unit
    std::vector<Vec3> rest;
    std::vector<std::int16_t> parent;
    std::vector<std::uint8_t> onto;
    std::map<int, Sequence> seqs;

    const Sequence* seq(int index) const {
        const auto it = seqs.find(index);
        return it == seqs.end() ? nullptr : &it->second;
    }
};

// The class at `cls`: its joints; `whole`: their parents and places too (a figure's own class).
inline bool read_class(const Ram& ram, std::uint32_t cls, bool whole, AnimSet& out) {
    ram.bad = false;
    out = AnimSet();
    out.joints = ram.u8(cls + kClassJoints);
    if (ram.bad || out.joints == 0) return false;
    if (whole) {
        const std::uint32_t rest = ram.u32(cls + kClassRest);
        out.scale = ram.f32(cls + kClassScale);
        if (!(out.scale > 1e-4f && out.scale < 100.0f)) return false;
        for (int j = 0; j < out.joints; ++j) {
            const std::uint32_t at = rest + static_cast<std::uint32_t>(j) * 16, link = ram.u32(at + 12);
            out.rest.push_back({ram.f32(at) / 1024.0f, ram.f32(at + 4) / 1024.0f, ram.f32(at + 8) / 1024.0f});
            const std::int32_t parent = link == 0 ? -1 : static_cast<std::int32_t>((link - 0x70000000u) / 0x40);
            if (parent >= j || parent < -1) return false;  // (a joint's parent comes before it)
            out.parent.push_back(static_cast<std::int16_t>(parent));
        }
    } else {
        const std::uint32_t onto = ram.u32(cls + kClassOnto);
        for (int j = 0; j < out.joints; ++j) out.onto.push_back(ram.u8(onto + 4 + static_cast<std::uint32_t>(j)));
    }
    return !ram.bad;
}

// ---------------------------------------------------------------------------------------------
// A pose
// ---------------------------------------------------------------------------------------------

// A joint in a pose: its turn, its place from its parent, its scale (`deep`: its children's too).
struct Local {
    Quat q;
    Vec3 t, s{1, 1, 1};
    bool deep = true;
};
using Pose = std::vector<Local>;

inline float lerp(float a, float b, float k) { return a + (b - a) * k; }

// Where `time` (ticks) falls in a sequence: its frame, the one after, and how far between them.
// `loop`: round and round; else it stays at its last frame.
inline void frames_at(const Sequence& seq, float time, bool loop, int& a, int& b, float& k) {
    const int n = static_cast<int>(seq.frames.size());
    if (loop && seq.ticks > 0) time = time - std::floor(time / seq.ticks) * seq.ticks;
    time = std::fmax(0.0f, time);
    a = 0;
    while (a + 1 < n && time >= seq.frames[a].ticks) time -= seq.frames[a].ticks, ++a;
    b = a + 1 < n ? a + 1 : loop ? 0 : a;
    k = b == a ? 0.0f : std::clamp(time / std::fmax(1e-3f, seq.frames[a].ticks), 0.0f, 1.0f);
}

// A sequence's joints at `time`, written over `out`: all of a figure's own (`set.onto` empty), or
// the few of a part's set, each onto the joint it is.
inline void sample(const AnimSet& set, const Sequence& seq, float time, bool loop, Pose& out) {
    int a = 0, b = 0;
    float k = 0;
    frames_at(seq, time, loop, a, b, k);
    const Frame& fa = seq.frames[a];
    const Frame& fb = seq.frames[b];
    const bool part = !set.onto.empty();
    if (!part) {
        out.resize(static_cast<std::size_t>(set.joints));
        for (int j = 0; j < set.joints; ++j) out[j].t = set.rest[j], out[j].s = {1, 1, 1}, out[j].deep = true;
    }
    for (int j = 0; j < set.joints; ++j) {
        const std::size_t to = part ? set.onto[j] : static_cast<std::size_t>(j);
        if (to >= out.size()) continue;
        // (A turn and its opposite four numbers are one turn: the next frame's taken as the nearer of them.)
        const std::int16_t* ia = &fa.quats[static_cast<std::size_t>(j) * 4];
        const std::int16_t* ib = &fb.quats[static_cast<std::size_t>(j) * 4];
        const float qa[4] = {static_cast<float>(ia[0]), static_cast<float>(ia[1]), static_cast<float>(ia[2]), static_cast<float>(ia[3])};
        const float qb[4] = {static_cast<float>(ib[0]), static_cast<float>(ib[1]), static_cast<float>(ib[2]), static_cast<float>(ib[3])};
        const float way = qa[0] * qb[0] + qa[1] * qb[1] + qa[2] * qb[2] + qa[3] * qb[3] < 0 ? -1.0f : 1.0f;
        Quat q;
        q.x = lerp(qa[0], way * qb[0], k), q.y = lerp(qa[1], way * qb[1], k);
        q.z = lerp(qa[2], way * qb[2], k), q.w = lerp(qa[3], way * qb[3], k);
        const float n = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
        out[to].q = n > 1e-6f ? Quat{q.x / n, q.y / n, q.z / n, q.w / n} : Quat{};
    }
    const auto other = [](const std::vector<Frame::Record>& list, std::uint8_t joint) -> const Frame::Record* {
        for (const Frame::Record& r : list)
            if (r.joint == joint) return &r;
        return nullptr;
    };
    for (const Frame::Record& r : fa.places) {
        if (r.joint >= out.size()) continue;
        const Frame::Record* n = other(fb.places, r.joint);
        if (n == nullptr) n = &r;
        out[r.joint].t = {lerp(r.v[0], n->v[0], k) / 1024.0f, lerp(r.v[1], n->v[1], k) / 1024.0f, lerp(r.v[2], n->v[2], k) / 1024.0f};
    }
    for (const Frame::Record& r : fa.scales) {
        if (r.joint >= out.size()) continue;
        const Frame::Record* n = other(fb.scales, r.joint);
        if (n == nullptr) n = &r;
        const auto u = [](std::int16_t v) { return static_cast<float>(static_cast<std::uint16_t>(v)); };
        out[r.joint].s = {lerp(u(r.v[0]), u(n->v[0]), k) / 4096.0f, lerp(u(r.v[1]), u(n->v[1]), k) / 4096.0f, lerp(u(r.v[2]), u(n->v[2]), k) / 4096.0f};
        out[r.joint].deep = (r.flags & 0x80) != 0;
    }
}

// Pose `a` moved `k` of the way to `b`, in its joints `from` up to `to`.
inline void blend(Pose& a, const Pose& b, float k, std::size_t from = 0, std::size_t to = 1000) {
    if (k <= 0) return;
    k = std::fmin(k, 1.0f);
    to = std::min({to, a.size(), b.size()});
    for (std::size_t j = from; j < to; ++j) {
        Quat& p = a[j].q;
        const Quat& q = b[j].q;
        const float side = p.x * q.x + p.y * q.y + p.z * q.z + p.w * q.w < 0 ? -1.0f : 1.0f;
        Quat r{lerp(p.x, side * q.x, k), lerp(p.y, side * q.y, k), lerp(p.z, side * q.z, k), lerp(p.w, side * q.w, k)};
        const float n = std::sqrt(r.x * r.x + r.y * r.y + r.z * r.z + r.w * r.w);
        if (n > 1e-6f) p = {r.x / n, r.y / n, r.z / n, r.w / n};
        a[j].t = {lerp(a[j].t.x, b[j].t.x, k), lerp(a[j].t.y, b[j].t.y, k), lerp(a[j].t.z, b[j].t.z, k)};
        a[j].s = {lerp(a[j].s.x, b[j].s.x, k), lerp(a[j].s.y, b[j].s.y, k), lerp(a[j].s.z, b[j].s.z, k)};
        if (k > 0.5f) a[j].deep = b[j].deep;
    }
}

// A turn of the figure above a joint, about the up axis: its hips one way, its chest another.
struct Twist {
    int joint = -1;
    float angle = 0;
};

// Each joint's frame in the model, posed: its own (the turn the game keeps is from the joint to its
// parent, so its opposite here), scaled, at its place, in its parent's.
inline void joints_of(const AnimSet& set, const Pose& pose, const Twist* twists, int twist_count, std::vector<Mat34>& out) {
    out.resize(static_cast<std::size_t>(set.joints));
    for (int j = 0; j < set.joints; ++j) {
        const Local& l = pose[j];
        const float x = -l.q.x, y = -l.q.y, z = -l.q.z, w = l.q.w;
        Mat34 m;
        m.m[0] = 1 - 2 * (y * y + z * z), m.m[1] = 2 * (x * y - z * w), m.m[2] = 2 * (x * z + y * w), m.m[3] = l.t.x;
        m.m[4] = 2 * (x * y + z * w), m.m[5] = 1 - 2 * (x * x + z * z), m.m[6] = 2 * (y * z - x * w), m.m[7] = l.t.y;
        m.m[8] = 2 * (x * z - y * w), m.m[9] = 2 * (y * z + x * w), m.m[10] = 1 - 2 * (x * x + y * y), m.m[11] = l.t.z;
        if (l.deep)
            for (int r = 0; r < 3; ++r) m.m[r * 4] *= l.s.x, m.m[r * 4 + 1] *= l.s.y, m.m[r * 4 + 2] *= l.s.z;
        out[j] = set.parent[j] < 0 ? m : out[set.parent[j]] * m;
        for (int i = 0; i < twist_count; ++i)
            if (twists[i].joint == j && twists[i].angle != 0) out[j] = turn_about_up(place_of(out[j]), twists[i].angle) * out[j];
    }
    for (int j = 0; j < set.joints; ++j) {  // a scale of the joint's own: after its children have its frame
        const Local& l = pose[j];
        if (l.deep) continue;
        for (int r = 0; r < 3; ++r) out[j].m[r * 4] *= l.s.x, out[j].m[r * 4 + 1] *= l.s.y, out[j].m[r * 4 + 2] *= l.s.z;
    }
}

// The model's vertices in the world: each by the joints it follows, `root` the figure's own frame.
inline void skin(const Lod& lod, const std::vector<Mat34>& joints, const std::vector<Mat34>& inverse_bind, const Mat34& root, std::vector<Vec3>& out) {
    static thread_local std::vector<Mat34> by;
    const std::size_t n = std::min(joints.size(), inverse_bind.size());
    by.resize(n);
    for (std::size_t j = 0; j < n; ++j) by[j] = root * (joints[j] * inverse_bind[j]);
    out.resize(lod.pos.size());
    for (std::size_t i = 0; i < lod.pos.size(); ++i) {
        Vec3 sum{0, 0, 0};
        for (int c = 0; c < 4; ++c) {
            const float w = lod.weights[i][c];
            if (w <= 0 || lod.joints[i][c] >= n) continue;
            const Vec3 p = by[lod.joints[i][c]] * lod.pos[i];
            sum.x += p.x * w, sum.y += p.y * w, sum.z += p.z * w;
        }
        out[i] = sum;
    }
}

// A frame with its turn's three axes made a unit long each (a joint's, to hold a thing by).
inline Mat34 without_scale(const Mat34& m) {
    Mat34 o = m;
    for (int c = 0; c < 3; ++c) {
        const float n = std::sqrt(m.m[c] * m.m[c] + m.m[4 + c] * m.m[4 + c] + m.m[8 + c] * m.m[8 + c]);
        if (n > 1e-6f) o.m[c] /= n, o.m[4 + c] /= n, o.m[8 + c] /= n;
    }
    return o;
}
inline Mat34 scaled(const Mat34& m, float k) {
    Mat34 o = m;
    for (int r = 0; r < 3; ++r) o.m[r * 4] *= k, o.m[r * 4 + 1] *= k, o.m[r * 4 + 2] *= k;
    return o;
}

}  // namespace heromodel
