// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim: the game's font sheet made sharp for the screen.
//
// The game's fonts are small (a capital is 10 to 14 texels tall), and a picture of one drawn several
// times its size with the graphics card's smoothing is soft. OpenRAC draws the game's own text sharp
// at any size: it reads the glyphs' shape through a smooth curve of their alpha and puts the edge
// where that passes half the glyph's opacity nearby, a pixel wide (its TexturePool::distance_field
// and direct.frag). That is done in the port's shader, which a mod's pictures do not go through, so
// the same edge is baked here into a picture `k` times the sheet's size: drawn near that size it is
// as sharp as the game's own text beside it.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace sharp {

// `rgba` (w x h texels, R G B A, top row first; `opaque` an opaque texel's alpha: 128 as the game
// has them) at `k` times its size each way (2 or more): the glyphs' edges sharp, a texel of the
// result wide; inside them each glyph's own opacity (the game's fonts fade their glyphs downward)
// and its own colors.
inline std::vector<std::uint8_t> sheet(const std::uint8_t* rgba, int w, int h, int k, float opaque = 128.0f) {
    constexpr float kRamp = 1.2f;  // the edge's width, in the result's texels
    const int big_w = w * k, big_h = h * k;
    const auto texel = [&](int x, int y) { return static_cast<std::size_t>(std::clamp(y, 0, h - 1)) * w + std::clamp(x, 0, w - 1); };
    std::vector<float> alpha(static_cast<std::size_t>(w) * h), local(alpha.size()), rows(alpha.size());
    for (std::size_t i = 0; i < alpha.size(); ++i) alpha[i] = rgba[4 * i + 3];
    // How opaque the glyph is near each texel: the most of the 5 x 5 round it.
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            float most = 0;
            for (int d = -2; d <= 2; ++d) most = std::fmax(most, alpha[texel(x + d, y)]);
            rows[texel(x, y)] = most;
        }
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            float most = 0;
            for (int d = -2; d <= 2; ++d) most = std::fmax(most, rows[texel(x, y + d)]);
            local[texel(x, y)] = most;
        }
    // Each of the result's columns and rows among the sheet's: the texel before it, how far past
    // that, and the four weights of the cubic through it (Catmull-Rom: a curve smooth across texels
    // that passes through every one, so thin strokes and accents keep their weight).
    struct Tap {
        int at;
        float past, weight[4];
    };
    const auto taps = [k](int size) {
        std::vector<Tap> all(static_cast<std::size_t>(size) * k);
        for (std::size_t i = 0; i < all.size(); ++i) {
            const float s = (static_cast<float>(i) + 0.5f) / k - 0.5f, t = s - std::floor(s), t2 = t * t, t3 = t2 * t;
            all[i] = {static_cast<int>(std::floor(s)), t,
                      {(-t3 + 2 * t2 - t) * 0.5f, (3 * t3 - 5 * t2 + 2) * 0.5f, (-3 * t3 + 4 * t2 + t) * 0.5f, (t3 - t2) * 0.5f}};
        }
        return all;
    };
    const std::vector<Tap> across = taps(w), down = taps(h);
    std::vector<float> wide(static_cast<std::size_t>(big_w) * h);  // the alpha through the cubic, across
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < big_w; ++x) {
            const Tap& t = across[x];
            float sum = 0;
            for (int i = 0; i < 4; ++i) sum += t.weight[i] * alpha[texel(t.at - 1 + i, y)];
            wide[static_cast<std::size_t>(y) * big_w + x] = sum;
        }
    // How far over the edge each texel of the result is (`level`: the smooth alpha less the edge's,
    // half the glyph's opacity nearby and never under a 32nd of opaque), and the glyph's own opacity
    // there (`own`: held up to the edge, not fading with the curve).
    std::vector<float> level(static_cast<std::size_t>(big_w) * big_h), own(level.size());
    for (int y = 0; y < big_h; ++y) {
        const Tap& ty = down[y];
        for (int x = 0; x < big_w; ++x) {
            const Tap& tx = across[x];
            float smooth = 0;
            for (int j = 0; j < 4; ++j) smooth += ty.weight[j] * wide[static_cast<std::size_t>(std::clamp(ty.at - 1 + j, 0, h - 1)) * big_w + x];
            const std::size_t q[4] = {texel(tx.at, ty.at), texel(tx.at + 1, ty.at), texel(tx.at, ty.at + 1), texel(tx.at + 1, ty.at + 1)};
            const float near_local = (local[q[0]] * (1 - tx.past) + local[q[1]] * tx.past) * (1 - ty.past)
                                     + (local[q[2]] * (1 - tx.past) + local[q[3]] * tx.past) * ty.past;
            const float edge = std::fmax(near_local * 0.5f, opaque / 32.0f);
            const float near_alpha = std::fmax(std::fmax(alpha[q[0]], alpha[q[1]]), std::fmax(alpha[q[2]], alpha[q[3]]));
            const std::size_t i = static_cast<std::size_t>(y) * big_w + x;
            level[i] = smooth - edge;
            own[i] = std::fmin(smooth >= edge ? std::fmax(smooth, std::fmin(near_alpha, smooth * 2)) : near_alpha, opaque);
        }
    }
    std::vector<std::uint8_t> out(level.size() * 4);
    for (int y = 0; y < big_h; ++y) {
        const Tap& ty = down[y];
        const int up = std::max(y - 1, 0), under = std::min(y + 1, big_h - 1);
        for (int x = 0; x < big_w; ++x) {
            const Tap& tx = across[x];
            const std::size_t i = static_cast<std::size_t>(y) * big_w + x;
            // Its distance over the edge, in the result's texels: the level over its slope.
            const int left = std::max(x - 1, 0), right = std::min(x + 1, big_w - 1);
            const float slope_x = (level[static_cast<std::size_t>(y) * big_w + right] - level[static_cast<std::size_t>(y) * big_w + left]) / std::max(right - left, 1);
            const float slope_y = (level[static_cast<std::size_t>(under) * big_w + x] - level[static_cast<std::size_t>(up) * big_w + x]) / std::max(under - up, 1);
            float cover = std::clamp(0.5f + level[i] / (std::fmax(std::hypot(slope_x, slope_y), 1e-3f) * kRamp), 0.0f, 1.0f);
            cover = cover * cover * (3 - 2 * cover);
            // Its colors: the four texels' round it, by how opaque each is; none of them: the nearest's.
            const std::size_t q[4] = {texel(tx.at, ty.at), texel(tx.at + 1, ty.at), texel(tx.at, ty.at + 1), texel(tx.at + 1, ty.at + 1)};
            const float share[4] = {(1 - tx.past) * (1 - ty.past), tx.past * (1 - ty.past), (1 - tx.past) * ty.past, tx.past * ty.past};
            float color[3] = {}, sum = 0;
            for (int c = 0; c < 4; ++c) {
                const float by = share[c] * alpha[q[c]];
                for (int v = 0; v < 3; ++v) color[v] += by * rgba[4 * q[c] + v];
                sum += by;
            }
            const std::size_t nearest = q[(tx.past >= 0.5f ? 1 : 0) + (ty.past >= 0.5f ? 2 : 0)];
            for (int v = 0; v < 3; ++v)
                out[4 * i + v] = sum > 1e-3f ? static_cast<std::uint8_t>(std::clamp(color[v] / sum + 0.5f, 0.0f, 255.0f)) : rgba[4 * nearest + v];
            out[4 * i + 3] = static_cast<std::uint8_t>(std::clamp(cover * own[i] + 0.5f, 0.0f, 255.0f));
        }
    }
    return out;
}

}  // namespace sharp
