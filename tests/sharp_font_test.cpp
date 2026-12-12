// SPDX-License-Identifier: GPL-3.0-or-later
// The font sheet made sharp for the screen (sharp_font.hpp), on its own: where its edges fall, how
// wide they are, and what is kept inside them.
#include "sharp_font.hpp"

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

// A sheet of w x h texels, all one color, each texel's alpha from `alpha(x, y)`.
template <typename Alpha>
std::vector<std::uint8_t> sheet_of(int w, int h, Alpha alpha) {
    std::vector<std::uint8_t> rgba(static_cast<std::size_t>(w) * h * 4);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            std::uint8_t* q = &rgba[4 * (static_cast<std::size_t>(y) * w + x)];
            q[0] = 100, q[1] = 110, q[2] = 120, q[3] = static_cast<std::uint8_t>(alpha(x, y));
        }
    return rgba;
}

void test_sizes_and_plain_sheets() {
    for (const int k : {2, 3, 4, 6}) {
        const auto empty = sharp::sheet(sheet_of(16, 8, [](int, int) { return 0; }).data(), 16, 8, k);
        CHECK(empty.size() == static_cast<std::size_t>(16 * k) * (8 * k) * 4);
        bool none = true, all = true;
        for (std::size_t i = 3; i < empty.size(); i += 4) none = none && empty[i] == 0;
        CHECK(none);
        const auto full = sharp::sheet(sheet_of(16, 8, [](int, int) { return 128; }).data(), 16, 8, k);
        for (std::size_t i = 0; i < full.size(); i += 4) all = all && full[i] == 100 && full[i + 1] == 110 && full[i + 2] == 120 && full[i + 3] == 128;
        CHECK(all);
    }
}

// A straight edge (opaque left of the 16th texel): sharp, in its place, the same in every row.
void test_edge() {
    const int w = 32, h = 16;
    const auto from = sheet_of(w, h, [](int x, int) { return x < 16 ? 128 : 0; });
    for (const int k : {2, 3, 4, 6}) {
        const auto out = sharp::sheet(from.data(), w, h, k);
        const auto alpha = [&](int x, int y) { return out[4 * (static_cast<std::size_t>(y) * w * k + x) + 3]; };
        for (int y = 0; y < h * k; ++y) {
            int soft = 0, first_clear = -1;
            bool falling = true;
            for (int x = 0; x < w * k; ++x) {
                if (alpha(x, y) > 6 && alpha(x, y) < 122) ++soft;
                if (x > 0 && alpha(x, y) > alpha(x - 1, y)) falling = false;
                if (first_clear < 0 && alpha(x, y) < 64) first_clear = x;
            }
            CHECK(falling);
            CHECK(soft <= 2);  // (smoothed by the graphics card alone it would be k texels wide)
            // The edge is between the last opaque texel and the first clear one: 16 texels in.
            CHECK(first_clear >= 16 * k - k / 2 && first_clear <= 16 * k + (k + 1) / 2);
            CHECK(alpha(0, y) == 128 && alpha(14 * k, y) == 128 && alpha(18 * k, y) == 0 && alpha(w * k - 1, y) == 0);
        }
    }
}

// A glyph that fades downward keeps its fade inside its edge, and a faint one is kept, not cut as
// if it were the soft side of an opaque one.
void test_opacity_kept() {
    const int w = 24, h = 24, k = 4;
    const auto fading = sheet_of(w, h, [](int x, int y) { return x >= 6 && x < 18 && y >= 4 && y < 20 ? 128 - 4 * (y - 4) : 0; });
    const auto out = sharp::sheet(fading.data(), w, h, k);
    const auto alpha = [&](int x, int y) { return static_cast<int>(out[4 * (static_cast<std::size_t>(y) * w * k + x) + 3]); };
    for (int y = 6; y < 18; ++y) {
        const int own = 128 - 4 * (y - 4), got = alpha(12 * k + k / 2, y * k + k / 2);
        CHECK(got >= own - 6 && got <= own + 6);
    }
    CHECK(alpha(12 * k, 1 * k) == 0 && alpha(2 * k, 12 * k) == 0 && alpha(21 * k, 12 * k) == 0 && alpha(12 * k, 22 * k) == 0);
    const auto faint = sheet_of(w, h, [](int x, int y) { return x >= 6 && x < 18 && y >= 4 && y < 20 ? 40 : 0; });
    const auto dim = sharp::sheet(faint.data(), w, h, k);
    CHECK(dim[4 * (static_cast<std::size_t>(12 * k) * w * k + 12 * k) + 3] == 40);
}

// A stroke one texel wide keeps about its width; one texel alone stays a dot.
void test_thin_strokes() {
    const int w = 16, h = 16, k = 4;
    const auto line = sheet_of(w, h, [](int x, int) { return x == 8 ? 128 : 0; });
    const auto out = sharp::sheet(line.data(), w, h, k);
    int across = 0;
    for (int x = 0; x < w * k; ++x) across += out[4 * (static_cast<std::size_t>(8 * k) * w * k + x) + 3] >= 64 ? 1 : 0;
    CHECK(across >= k - 1 && across <= k + 1);
    const auto dot = sheet_of(w, h, [](int x, int y) { return x == 8 && y == 8 ? 128 : 0; });
    const auto one = sharp::sheet(dot.data(), w, h, k);
    int inked = 0;
    for (std::size_t i = 3; i < one.size(); i += 4) inked += one[i] >= 64 ? 1 : 0;
    CHECK(inked >= (k - 1) * (k - 1) / 2 && inked <= (k + 1) * (k + 1));
}

}  // namespace

int main() {
    test_sizes_and_plain_sheets();
    test_edge();
    test_opacity_kept();
    test_thin_strokes();
    if (failures == 0) std::printf("all sharp font tests passed\n");
    return failures == 0 ? 0 : 1;
}
