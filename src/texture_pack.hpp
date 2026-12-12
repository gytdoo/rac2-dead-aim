// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim: the names a player's texture pack knows the game's textures by, and the DDS pictures a
// PCSX2 pack may hold. Self-contained (the standard library only), with its own test
// (tests/texture_pack_test.cpp); parts/texture_pack.ipp finds and reads the packs with it.
//
// OpenRAC draws a pack's pictures in place of the game's textures (its docs/port/TEXTURE_PACKS.md),
// and reads two kinds of pack:
// - Its own: a picture named by 16 hex digits, FNV-1a (64 bits) over the texture's width and height
//   (4 bytes each, low byte first) and its texels as RGBA, as the game has them (128 opaque).
// - PCSX2's (a "replacements" folder): a picture named <texture>-<palette>-<format>, three hex
//   numbers: XXH3 (64 bits) of the texture's 8-bit texels, as the console's graphics chip keeps them
//   (in blocks of 16 x 16, each in its own order), XXH3 of its 256 colors, and the chip's format
//   word (the pixel format and the log2 of the width and height). The names follow OpenRAC's
//   reading of them (its port/renderer/textures/pcsx2_pack.cpp, GPL-3.0-or-later), so the mod's
//   page finds the pictures the port draws.
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace pack {

// ---- OpenRAC's own names ----

inline std::uint64_t own_name(int w, int h, const std::uint8_t* rgba) {
    std::uint64_t name = 1469598103934665603ull;
    const auto mix = [&name](std::uint8_t byte) { name = (name ^ byte) * 1099511628211ull; };
    for (const int side : {w, h})
        for (int i = 0; i < 4; ++i) mix(static_cast<std::uint8_t>(static_cast<std::uint32_t>(side) >> (8 * i)));
    for (std::size_t i = 0, n = static_cast<std::size_t>(w) * h * 4; i < n; ++i) mix(rgba[i]);
    return name;
}

// The name a file's or a folder's own name spells (16 lowercase hex digits), if it is one.
inline bool own_name_of(const std::string& text, std::uint64_t& name) {
    if (text.size() != 16) return false;
    name = 0;
    for (const char c : text) {
        const int digit = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (digit < 0) return false;
        name = name << 4 | static_cast<std::uint64_t>(digit);
    }
    return true;
}

// ---- XXH3, 64 bits, no seed: the long form alone (inputs past 240 bytes: a texture of 16 x 16
// texels or more, a palette). After Yann Collet's xxHash (BSD 2-Clause), its scalar path. ----

namespace xxh3 {
constexpr std::uint64_t kPrime32_1 = 0x9E3779B1u, kPrime32_2 = 0x85EBCA77u, kPrime32_3 = 0xC2B2AE3Du;
constexpr std::uint64_t kPrime64_1 = 0x9E3779B185EBCA87ull, kPrime64_2 = 0xC2B2AE3D27D4EB4Full, kPrime64_3 = 0x165667B19E3779F9ull,
                        kPrime64_4 = 0x85EBCA77C2B2AE63ull, kPrime64_5 = 0x27D4EB2F165667C5ull;
constexpr std::size_t kSecretSize = 192, kStripe = 64, kBlock = kStripe * ((kSecretSize - kStripe) / 8);
constexpr std::uint8_t kSecret[kSecretSize] = {
    0xb8, 0xfe, 0x6c, 0x39, 0x23, 0xa4, 0x4b, 0xbe, 0x7c, 0x01, 0x81, 0x2c, 0xf7, 0x21, 0xad, 0x1c, 0xde, 0xd4, 0x6d, 0xe9, 0x83, 0x90, 0x97, 0xdb,
    0x72, 0x40, 0xa4, 0xa4, 0xb7, 0xb3, 0x67, 0x1f, 0xcb, 0x79, 0xe6, 0x4e, 0xcc, 0xc0, 0xe5, 0x78, 0x82, 0x5a, 0xd0, 0x7d, 0xcc, 0xff, 0x72, 0x21,
    0xb8, 0x08, 0x46, 0x74, 0xf7, 0x43, 0x24, 0x8e, 0xe0, 0x35, 0x90, 0xe6, 0x81, 0x3a, 0x26, 0x4c, 0x3c, 0x28, 0x52, 0xbb, 0x91, 0xc3, 0x00, 0xcb,
    0x88, 0xd0, 0x65, 0x8b, 0x1b, 0x53, 0x2e, 0xa3, 0x71, 0x64, 0x48, 0x97, 0xa2, 0x0d, 0xf9, 0x4e, 0x38, 0x19, 0xef, 0x46, 0xa9, 0xde, 0xac, 0xd8,
    0xa8, 0xfa, 0x76, 0x3f, 0xe3, 0x9c, 0x34, 0x3f, 0xf9, 0xdc, 0xbb, 0xc7, 0xc7, 0x0b, 0x4f, 0x1d, 0x8a, 0x51, 0xe0, 0x4b, 0xcd, 0xb4, 0x59, 0x31,
    0xc8, 0x9f, 0x7e, 0xc9, 0xd9, 0x78, 0x73, 0x64, 0xea, 0xc5, 0xac, 0x83, 0x34, 0xd3, 0xeb, 0xc3, 0xc5, 0x81, 0xa0, 0xff, 0xfa, 0x13, 0x63, 0xeb,
    0x17, 0x0d, 0xdd, 0x51, 0xb7, 0xf0, 0xda, 0x49, 0xd3, 0x16, 0x55, 0x26, 0x29, 0xd4, 0x68, 0x9e, 0x2b, 0x16, 0xbe, 0x58, 0x7d, 0x47, 0xa1, 0xfc,
    0x8f, 0xf8, 0xb8, 0xd1, 0x7a, 0xd0, 0x31, 0xce, 0x45, 0xcb, 0x3a, 0x8f, 0x95, 0x16, 0x04, 0x28, 0xaf, 0xd7, 0xfb, 0xca, 0xbb, 0x4b, 0x40, 0x7e};

inline std::uint64_t read64(const std::uint8_t* at) {
    std::uint64_t v = 0;
    for (int i = 0; i < 8; ++i) v |= static_cast<std::uint64_t>(at[i]) << (8 * i);
    return v;
}
// The two halves of a 64 x 64 bit product, folded together.
inline std::uint64_t fold(std::uint64_t a, std::uint64_t b) {
    const std::uint64_t a0 = a & 0xFFFFFFFFu, a1 = a >> 32, b0 = b & 0xFFFFFFFFu, b1 = b >> 32;
    const std::uint64_t low = a0 * b0, mid1 = a1 * b0, mid2 = a0 * b1, high = a1 * b1;
    const std::uint64_t carry = ((low >> 32) + (mid1 & 0xFFFFFFFFu) + (mid2 & 0xFFFFFFFFu)) >> 32;
    return (low + (mid1 << 32) + (mid2 << 32)) ^ (high + (mid1 >> 32) + (mid2 >> 32) + carry);
}
inline void accumulate(std::uint64_t acc[8], const std::uint8_t* stripe, const std::uint8_t* secret) {
    for (int i = 0; i < 8; ++i) {
        const std::uint64_t value = read64(stripe + 8 * i), keyed = value ^ read64(secret + 8 * i);
        acc[i ^ 1] += value;
        acc[i] += (keyed & 0xFFFFFFFFu) * (keyed >> 32);
    }
}
}  // namespace xxh3

// 0 for an input of 240 bytes or fewer (the short forms are not here: nothing the mod names is one).
inline std::uint64_t xxh3_64(const std::uint8_t* data, std::size_t size) {
    using namespace xxh3;
    if (size <= 240) return 0;
    std::uint64_t acc[8] = {kPrime32_3, kPrime64_1, kPrime64_2, kPrime64_3, kPrime64_4, kPrime32_2, kPrime64_5, kPrime32_1};
    const std::size_t blocks = (size - 1) / kBlock;
    for (std::size_t b = 0; b < blocks; ++b) {
        for (std::size_t s = 0; s < kBlock / kStripe; ++s) accumulate(acc, data + b * kBlock + s * kStripe, kSecret + 8 * s);
        for (int i = 0; i < 8; ++i) acc[i] = ((acc[i] ^ (acc[i] >> 47)) ^ read64(kSecret + kSecretSize - kStripe + 8 * i)) * kPrime32_1;
    }
    const std::size_t stripes = ((size - 1) - kBlock * blocks) / kStripe;
    for (std::size_t s = 0; s < stripes; ++s) accumulate(acc, data + blocks * kBlock + s * kStripe, kSecret + 8 * s);
    accumulate(acc, data + size - kStripe, kSecret + kSecretSize - kStripe - 7);  // the last 64 bytes, whatever they overlap
    std::uint64_t hash = static_cast<std::uint64_t>(size) * kPrime64_1;
    for (int i = 0; i < 4; ++i) hash += fold(acc[2 * i] ^ read64(kSecret + 11 + 16 * i), acc[2 * i + 1] ^ read64(kSecret + 11 + 16 * i + 8));
    hash ^= hash >> 37;
    hash *= 0x165667919E3779F9ull;
    return hash ^ (hash >> 32);
}

// ---- PCSX2's names ----

// The chip's 8-bit indexed format (PSMT8), and a texture's format word in a name: the format and
// the log2 of its width and height.
constexpr std::uint32_t kPsmt8 = 0x13;
constexpr std::uint32_t pcsx2_format(int width_log2, int height_log2) {
    return kPsmt8 | static_cast<std::uint32_t>(width_log2) << 6 | static_cast<std::uint32_t>(height_log2) << 10;
}

// Where texel (x, y) of a 16 x 16 block lies among the block's 256 bytes in the chip's memory. A
// block is four columns of 16 x 4 texels, each 16 words: rows 0 and 1 of a column fill bytes 0 and 2
// of its words, rows 2 and 3 bytes 1 and 3, and every other pair of rows is four words along.
constexpr int pcsx2_block_byte(int x, int y) {
    constexpr int kWords[2][8] = {{0, 1, 4, 5, 8, 9, 12, 13}, {2, 3, 6, 7, 10, 11, 14, 15}};
    const int column = (y >> 2) & 3, row = y & 3;
    const bool along = ((row >> 1) ^ (column & 1)) != 0;
    const int word = column * 16 + kWords[row & 1][along ? (x + 4) & 7 : x & 7];
    return word * 4 + (row >> 1) + ((x >> 3) & 1) * 2;
}

// The hash PCSX2 names an 8-bit texture by: its texels (`width` x `height`, row by row; each a
// multiple of 16) as the chip keeps them, block by block.
inline std::uint64_t pcsx2_texture_hash(const std::uint8_t* texels, int width, int height) {
    std::vector<std::uint8_t> kept(static_cast<std::size_t>(width) * height);
    std::size_t at = 0;
    for (int by = 0; by < height; by += 16)
        for (int bx = 0; bx < width; bx += 16, at += 256)
            for (int y = 0; y < 16; ++y)
                for (int x = 0; x < 16; ++x) kept[at + pcsx2_block_byte(x, y)] = texels[static_cast<std::size_t>(by + y) * width + bx + x];
    return xxh3_64(kept.data(), kept.size());
}

// A texture's name in a PCSX2 pack: `palette` its 256 colors in the order its texels count them
// (4 bytes each: R, G, B, A as the game has them).
inline std::string pcsx2_name(const std::uint8_t* texels, int width_log2, int height_log2, const std::uint8_t* palette) {
    char name[64];
    std::snprintf(name, sizeof name, "%llx-%llx-%08x", static_cast<unsigned long long>(pcsx2_texture_hash(texels, 1 << width_log2, 1 << height_log2)),
                  static_cast<unsigned long long>(xxh3_64(palette, 256 * 4)), static_cast<unsigned>(pcsx2_format(width_log2, height_log2)));
    return name;
}

// A PCSX2 pack's file name (without its extension) as pcsx2_name spells it: lowercase, no leading
// zeros, without the bit older packs set in the format word. Empty for a name that is not a whole
// texture's (a cropped region's "-r..." among them: the page's textures are replaced whole).
inline std::string pcsx2_name_of(const std::string& stem) {
    const auto first = stem.find('-'), last = stem.rfind('-');
    if (first == std::string::npos || first == last || stem.size() - last != 9 || stem.find('-', first + 1) != last) return {};
    const auto hex = [](const std::string& part, std::uint64_t& value) {
        if (part.empty() || part.size() > 16) return false;
        value = 0;
        for (const char c : part) {
            const int digit = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if (digit < 0) return false;
            value = value << 4 | static_cast<std::uint64_t>(digit);
        }
        return true;
    };
    std::uint64_t texture = 0, palette = 0, format = 0;
    if (!hex(stem.substr(0, first), texture) || !hex(stem.substr(first + 1, last - first - 1), palette) || !hex(stem.substr(last + 1), format)) return {};
    char name[64];
    std::snprintf(name, sizeof name, "%llx-%llx-%08x", static_cast<unsigned long long>(texture), static_cast<unsigned long long>(palette),
                  static_cast<unsigned>(format & ~0x4000ull));
    return name;
}

// ---- DDS: what a PCSX2 pack holds beside PNGs. Read as OpenRAC reads them: DXT1, DXT3 and DXT5
// blocks, or plain 32-bit texels; the largest level alone. ----

// The picture in `bytes` as RGBA (top row first). False for anything else, or a side past `most`.
inline bool dds_picture(const std::vector<std::uint8_t>& bytes, int most, int& width, int& height, std::vector<std::uint8_t>& rgba) {
    const auto word = [&bytes](std::size_t at) {
        return static_cast<std::uint32_t>(bytes[at]) | static_cast<std::uint32_t>(bytes[at + 1]) << 8 | static_cast<std::uint32_t>(bytes[at + 2]) << 16
               | static_cast<std::uint32_t>(bytes[at + 3]) << 24;
    };
    constexpr std::size_t kHeader = 128;
    if (bytes.size() < kHeader || std::memcmp(bytes.data(), "DDS ", 4) != 0 || word(4) != 124 || word(76) != 32) return false;
    const std::uint32_t h = word(12), w = word(16), flags = word(80);
    if (w == 0 || h == 0 || w > static_cast<std::uint32_t>(most) || h > static_cast<std::uint32_t>(most)) return false;
    width = static_cast<int>(w), height = static_cast<int>(h);
    const std::size_t texels = static_cast<std::size_t>(w) * h;
    const std::uint8_t* data = bytes.data() + kHeader;
    const std::size_t left = bytes.size() - kHeader;
    rgba.assign(texels * 4, 0);
    if ((flags & 0x4) == 0) {  // no FourCC: 32-bit texels, each channel where its mask says
        if ((flags & 0x40) == 0 || word(88) != 32 || left < texels * 4) return false;
        int shift[4] = {};
        bool has[4] = {};
        for (int c = 0; c < 4; ++c) {
            const std::uint32_t mask = word(92 + 4 * static_cast<std::size_t>(c));
            has[c] = mask != 0;
            while (has[c] && ((mask >> shift[c]) & 1) == 0) ++shift[c];
            if (has[c] && (mask >> shift[c]) != 0xFF) return false;  // (whole bytes only)
        }
        for (std::size_t t = 0; t < texels; ++t) {
            std::uint32_t v;
            std::memcpy(&v, data + 4 * t, 4);  // (the file's words are low byte first, as every machine the mod runs on)
            for (int c = 0; c < 4; ++c) rgba[4 * t + c] = has[c] ? static_cast<std::uint8_t>(v >> shift[c]) : c == 3 ? 255 : 0;
        }
        return true;
    }
    const int kind = std::memcmp(bytes.data() + 84, "DXT1", 4) == 0 ? 1 : std::memcmp(bytes.data() + 84, "DXT3", 4) == 0 ? 3
                     : std::memcmp(bytes.data() + 84, "DXT5", 4) == 0 ? 5 : 0;
    const std::size_t across = (w + 3) / 4, down = (h + 3) / 4, block = kind == 1 ? 8 : 16;
    if (kind == 0 || left < across * down * block) return false;
    for (std::size_t by = 0; by < down; ++by)
        for (std::size_t bx = 0; bx < across; ++bx) {
            const std::uint8_t* b = data + (by * across + bx) * block;
            const std::uint8_t* colors = kind == 1 ? b : b + 8;
            // The block's four colors: its two (5, 6 and 5 bits), and two between them (or, in DXT1
            // with the first not above the second, their middle and clear).
            const std::uint32_t c0 = colors[0] | colors[1] << 8, c1 = colors[2] | colors[3] << 8;
            std::uint8_t color[4][4];
            const auto wide = [](std::uint32_t c, std::uint8_t* out) {
                const std::uint32_t r = c >> 11, g = (c >> 5) & 63, bl = c & 31;
                out[0] = static_cast<std::uint8_t>(r << 3 | r >> 2), out[1] = static_cast<std::uint8_t>(g << 2 | g >> 4);
                out[2] = static_cast<std::uint8_t>(bl << 3 | bl >> 2), out[3] = 255;
            };
            wide(c0, color[0]), wide(c1, color[1]);
            const bool four = kind != 1 || c0 > c1;
            for (int c = 0; c < 3; ++c) {
                color[2][c] = static_cast<std::uint8_t>(four ? (2 * color[0][c] + color[1][c]) / 3 : (color[0][c] + color[1][c]) / 2);
                color[3][c] = static_cast<std::uint8_t>(four ? (color[0][c] + 2 * color[1][c]) / 3 : 0);
            }
            color[2][3] = 255, color[3][3] = four ? 255 : 0;
            // DXT5's eight alphas: its two, and six (or four, then clear and opaque) between them.
            std::uint8_t alpha[8] = {};
            std::uint64_t picks = 0;
            if (kind == 5) {
                alpha[0] = b[0], alpha[1] = b[1];
                const int steps = alpha[0] > alpha[1] ? 7 : 5;
                for (int i = 1; i < steps; ++i) alpha[1 + i] = static_cast<std::uint8_t>(((steps - i) * alpha[0] + i * alpha[1]) / steps);
                if (steps == 5) alpha[6] = 0, alpha[7] = 255;
                for (int i = 0; i < 6; ++i) picks |= static_cast<std::uint64_t>(b[2 + i]) << (8 * i);
            }
            for (std::size_t y = 0; y < 4 && by * 4 + y < h; ++y)
                for (std::size_t x = 0; x < 4 && bx * 4 + x < w; ++x) {
                    const std::size_t i = y * 4 + x;
                    std::uint8_t* out = &rgba[4 * ((by * 4 + y) * w + bx * 4 + x)];
                    std::memcpy(out, color[(colors[4 + y] >> (2 * x)) & 3], 4);
                    if (kind == 3) out[3] = static_cast<std::uint8_t>(((b[i / 2] >> (4 * (i & 1))) & 15) * 17);
                    if (kind == 5) out[3] = alpha[(picks >> (3 * i)) & 7];
                }
        }
    return true;
}

}  // namespace pack
