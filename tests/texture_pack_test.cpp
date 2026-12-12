// SPDX-License-Identifier: GPL-3.0-or-later
// The names a texture pack knows the game's textures by, and a PCSX2 pack's DDS pictures
// (texture_pack.hpp), on their own. The answers kept here were made with the code as it was checked
// against what it follows: the names against OpenRAC 1.2.0 (it drew a pack's pictures named this
// way, of its own kind and of PCSX2's), XXH3 against xxHash 0.8.4 for every size from 241 to 3000
// bytes and on to 70000, the DDS pictures against Pillow's reading of the same files.
#include "texture_pack.hpp"

#include <cstdio>

namespace {

int failures = 0;

void check_at(bool ok, const char* what, int line) {
    if (!ok) {
        std::printf("FAIL (line %d): %s\n", line, what);
        ++failures;
    }
}
#define CHECK(cond) check_at((cond), #cond, __LINE__)

// Bytes that look like nothing in particular, the same each run.
std::vector<std::uint8_t> noise(std::size_t count) {
    std::vector<std::uint8_t> data(count);
    std::uint32_t x = 12345;
    for (auto& b : data) {
        x = x * 1664525u + 1013904223u;
        b = static_cast<std::uint8_t>(x >> 24);
    }
    return data;
}

void test_own_names() {
    const auto data = noise(70000);
    CHECK(pack::own_name(8, 4, data.data()) == 0x2ff50c61fff46b67ull);
    // The size is part of the name: the same texels as 4 x 8 are another texture.
    CHECK(pack::own_name(4, 8, data.data()) != pack::own_name(8, 4, data.data()));
    std::uint64_t name = 0;
    CHECK(pack::own_name_of("6642021ad575983c", name) && name == 0x6642021ad575983cull);
    CHECK(!pack::own_name_of("6642021AD575983C", name));   // lowercase only, as the port
    CHECK(!pack::own_name_of("6642021ad575983", name));    // 16 digits
    CHECK(!pack::own_name_of("6642021ad575983cc", name));
    CHECK(!pack::own_name_of("readme_for_packs", name));
    CHECK(!pack::own_name_of("", name));
}

void test_xxh3() {
    const auto data = noise(70000);
    const struct {
        std::size_t size;
        std::uint64_t hash;
    } answers[] = {{241, 0xf6e31830f6b8d622ull},  {256, 0x04df5f152e6d2322ull},  {1024, 0xdfc65ee527d39599ull},
                   {1025, 0x54394304b68776bcull}, {4096, 0x5ead6d2e8c9a742dull}, {32768, 0x7e671c99b4b09f9dull}};
    for (const auto& a : answers) CHECK(pack::xxh3_64(data.data(), a.size) == a.hash);
    CHECK(pack::xxh3_64(data.data(), 240) == 0);  // the short forms are not here
}

void test_pcsx2_names() {
    // A block's 256 texels each have their own byte, and the first ones lie as the chip has them.
    bool seen[256] = {};
    bool each_once = true;
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) {
            const int at = pack::pcsx2_block_byte(x, y);
            each_once = each_once && at >= 0 && at < 256 && !seen[at];
            if (at >= 0 && at < 256) seen[at] = true;
        }
    CHECK(each_once);
    CHECK(pack::pcsx2_block_byte(0, 0) == 0 && pack::pcsx2_block_byte(1, 0) == 4 && pack::pcsx2_block_byte(8, 0) == 2);
    CHECK(pack::pcsx2_block_byte(0, 1) == 8 && pack::pcsx2_block_byte(0, 2) == 33 && pack::pcsx2_block_byte(0, 4) == 96);

    const auto data = noise(70000);
    CHECK(pack::pcsx2_format(8, 7) == 0x1e13 && pack::pcsx2_format(6, 6) == 0x1993);
    CHECK(pack::pcsx2_texture_hash(data.data(), 16, 16) == 0xc57b3b1df9b16631ull);
    CHECK(pack::pcsx2_name(data.data(), 8, 7, data.data() + 40000) == "8e5181b580a3ba0d-38cb3515717a04b4-00001e13");
    CHECK(pack::pcsx2_name(data.data() + 100, 6, 6, data.data() + 50000) == "fa8ad890869cf8cf-ceae9269c27f6b75-00001993");

    // A file's name as pcsx2_name spells it: any case, no leading zeros, the old packs' bit dropped.
    CHECK(pack::pcsx2_name_of("8e5181b580a3ba0d-38cb3515717a04b4-00001e13") == "8e5181b580a3ba0d-38cb3515717a04b4-00001e13");
    CHECK(pack::pcsx2_name_of("8E5181B580A3BA0D-38CB3515717A04B4-00005E13") == "8e5181b580a3ba0d-38cb3515717a04b4-00001e13");
    CHECK(pack::pcsx2_name_of("0e5181b580a3ba0d-0000000000000004-00001e13") == "e5181b580a3ba0d-4-00001e13");
    CHECK(pack::pcsx2_name_of("8e5181b580a3ba0d-38cb3515717a04b4-r1000080-00001e13").empty());  // a region of a texture
    CHECK(pack::pcsx2_name_of("8e5181b580a3ba0d-38cb3515717a04b4-1e13").empty());               // the format: 8 digits
    CHECK(pack::pcsx2_name_of("8e5181b580a3ba0d-00001e13").empty());                            // no palette: not indexed
    CHECK(pack::pcsx2_name_of("8e5181b580a3bg0d-38cb3515717a04b4-00001e13").empty());
    CHECK(pack::pcsx2_name_of("6642021ad575983c").empty());
}

// A DDS file's header: 128 bytes, the fields the reader looks at set.
std::vector<std::uint8_t> dds_header(std::uint32_t w, std::uint32_t h, const char* fourcc) {
    std::vector<std::uint8_t> bytes(128, 0);
    const auto put = [&bytes](std::size_t at, std::uint32_t v) {
        for (int i = 0; i < 4; ++i) bytes[at + i] = static_cast<std::uint8_t>(v >> (8 * i));
    };
    std::memcpy(bytes.data(), "DDS ", 4);
    put(4, 124), put(12, h), put(16, w), put(76, 32);
    if (fourcc != nullptr) {
        put(80, 0x4);
        std::memcpy(bytes.data() + 84, fourcc, 4);
    } else {
        put(80, 0x41), put(88, 32);  // 32-bit texels: B, G, R, A in a word's bytes
        put(92, 0x00FF0000u), put(96, 0x0000FF00u), put(100, 0x000000FFu), put(104, 0xFF000000u);
    }
    return bytes;
}

void test_dds() {
    int w = 0, h = 0;
    std::vector<std::uint8_t> rgba;
    const auto texel = [&](int x, int y) { return &rgba[4 * (y * w + x)]; };
    const auto is = [](const std::uint8_t* t, int r, int g, int b, int a) { return t[0] == r && t[1] == g && t[2] == b && t[3] == a; };

    // DXT1, one block: red and blue (red the larger, so four colors), a texel of each of the four.
    auto file = dds_header(4, 4, "DXT1");
    const std::uint8_t dxt1[8] = {0x00, 0xF8, 0x1F, 0x00, 0xE4, 0x00, 0x00, 0x00};  // row 0: colors 0, 1, 2, 3
    file.insert(file.end(), dxt1, dxt1 + 8);
    CHECK(pack::dds_picture(file, 8192, w, h, rgba) && w == 4 && h == 4);
    CHECK(is(texel(0, 0), 255, 0, 0, 255) && is(texel(1, 0), 0, 0, 255, 255) && is(texel(2, 0), 170, 0, 85, 255) && is(texel(3, 0), 85, 0, 170, 255));
    // The same two the other way round: three colors and clear.
    file = dds_header(4, 4, "DXT1");
    const std::uint8_t clear[8] = {0x1F, 0x00, 0x00, 0xF8, 0xE4, 0x00, 0x00, 0x00};
    file.insert(file.end(), clear, clear + 8);
    CHECK(pack::dds_picture(file, 8192, w, h, rgba));
    CHECK(is(texel(0, 0), 0, 0, 255, 255) && is(texel(2, 0), 127, 0, 127, 255) && is(texel(3, 0), 0, 0, 0, 0));

    // DXT5: the alphas 200 and 40 and the six between them; DXT3: four bits of alpha a texel.
    file = dds_header(4, 4, "DXT5");
    const std::uint8_t dxt5[16] = {200, 40, 0x88, 0xC6, 0xFA, 0, 0, 0, 0x00, 0xF8, 0x1F, 0x00, 0, 0, 0, 0};  // alpha picks 0 to 7 across rows 0 and 1
    file.insert(file.end(), dxt5, dxt5 + 16);
    CHECK(pack::dds_picture(file, 8192, w, h, rgba));
    CHECK(texel(0, 0)[3] == 200 && texel(1, 0)[3] == 40 && texel(2, 0)[3] == 177 && texel(3, 0)[3] == 154 && texel(3, 1)[3] == 62);
    CHECK(is(texel(0, 3), 255, 0, 0, 200));
    file = dds_header(4, 4, "DXT3");
    const std::uint8_t dxt3[16] = {0xF0, 0x5A, 0, 0, 0, 0, 0, 0, 0x00, 0xF8, 0x1F, 0x00, 0, 0, 0, 0};
    file.insert(file.end(), dxt3, dxt3 + 16);
    CHECK(pack::dds_picture(file, 8192, w, h, rgba));
    CHECK(texel(0, 0)[3] == 0 && texel(1, 0)[3] == 255 && texel(2, 0)[3] == 170 && texel(3, 0)[3] == 85);

    // Plain texels, a picture whose sides are not a block's: each channel from where its mask says.
    file = dds_header(3, 2, nullptr);
    for (int t = 0; t < 6; ++t) {
        const std::uint8_t bgra[4] = {static_cast<std::uint8_t>(10 + t), static_cast<std::uint8_t>(20 + t), static_cast<std::uint8_t>(30 + t), static_cast<std::uint8_t>(40 + t)};
        file.insert(file.end(), bgra, bgra + 4);
    }
    CHECK(pack::dds_picture(file, 8192, w, h, rgba) && w == 3 && h == 2);
    CHECK(is(texel(0, 0), 30, 20, 10, 40) && is(texel(2, 1), 35, 25, 15, 45));

    // Refused: a file cut short, another block format, one too large, something that is no DDS.
    file.resize(file.size() - 1);
    CHECK(!pack::dds_picture(file, 8192, w, h, rgba));
    CHECK(!pack::dds_picture(dds_header(4, 4, "DX10"), 8192, w, h, rgba));
    CHECK(!pack::dds_picture(dds_header(4, 4, "DXT1"), 8192, w, h, rgba));  // (no blocks after the header)
    file = dds_header(9000, 4, "DXT1");
    file.resize(file.size() + 9000 * 8);
    CHECK(!pack::dds_picture(file, 8192, w, h, rgba));
    CHECK(!pack::dds_picture(std::vector<std::uint8_t>(200, 0x41), 8192, w, h, rgba));
    CHECK(!pack::dds_picture({}, 8192, w, h, rgba));
}

}  // namespace

int main() {
    test_own_names();
    test_xxh3();
    test_pcsx2_names();
    test_dds();
    if (failures == 0) std::printf("all texture pack tests passed\n");
    return failures == 0 ? 0 : 1;
}
