// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <numbers>
#include <QDir>
#include <QImageReader>
#include <imgui.h>
#include "common/math_util.h"
#include "mm3d/n64_clock.h"
#include "mm3d/n64_clock_sprites.h"

namespace MM3D::N64Clock {

struct Art : Sprites {
    struct Tile {
        int id = -1;
        float w{}, h{};
        ImVec2 uv0{}, uv1{};
    };

    using Tiles = std::array<Tile, Count>;
    Tiles tiles{};
    bool ready = false;

    void Invalidate() {
        ready = false;
    }

    // Keep one set of slots large enough for any accepted scale. Reimporting
    // only updates pixels and UVs, so other HUD rectangles never move.
    void Load(ImFontAtlas& atlas, const QString& directory) {
        Invalidate();
        if (tiles.front().id < 0) {
            for (int i = 0; i < Count; ++i) {
                const auto part = Describe(i);
                const auto id = atlas.AddCustomRectRegular(part.w * MaxScale + 2, part.h * MaxScale + 2);
                tiles[i] = {id, float(part.w), float(part.h)};
            }
        }
        const QDir folder(directory);
        unsigned char* pixels;
        int width, height;
        atlas.GetTexDataAsRGBA32(&pixels, &width, &height);
        for (int i = 0; i < Count; ++i) {
            QImageReader reader(folder.filePath(Describe(i).name + ".png"), "png");
            if (!Fill(atlas, tiles[i], ReadPng(i, reader), pixels, width, height))
                return;
        }
        ready = true;
    }

    static bool Fill(ImFontAtlas& atlas, Tile& tile, const QImage& image, unsigned char* pixels,
                     int width, int height) {
        if (tile.id < 0 || image.isNull())
            return false;
        const auto* r = atlas.GetCustomRectByIndex(tile.id);
        if (!r || !r->IsPacked() || image.width() + 2 > r->Width || image.height() + 2 > r->Height)
            return false;
        // Duplicate the edge texels so the two mirrored halves meet cleanly.
        const int x = r->X + 1, y = r->Y + 1, w = image.width(), h = image.height();
        for (int j = -1; j <= h; ++j) {
            auto* row = pixels + 4 * ((y + j) * width + x);
            std::memcpy(row, image.constScanLine(std::clamp(j, 0, h - 1)), 4 * w);
            std::memcpy(row - 4, row, 4);
            std::memcpy(row + 4 * w, row + 4 * (w - 1), 4);
        }
        tile.uv0 = {float(x) / width, float(y) / height};
        tile.uv1 = {float(x + w) / width, float(y + h) / height};
        return true;
    }

    static void Draw(const Tiles& tiles, const View& v, const Common::Rectangle<u32>& screen,
                     ImTextureID texture) {
        if (v.opacity <= 0 || v.day < 1 || v.day > 3 || v.scale <= 0)
            return;
        const float unit = screen.GetHeight() / 240.f, scale = unit * v.scale;
        const float cx = (screen.left + screen.right) * .5f + (v.x - 200.f) * unit;
        const float bottom = screen.top + v.bottom * unit;
        const auto point = [&](float x, float y) {
            return ImVec2{cx + (x - 160) * scale, bottom + (y - 230) * scale};
        };
        auto& draw = *ImGui::GetBackgroundDrawList();
        draw.PushClipRect({float(screen.left), float(screen.top)},
                          {float(screen.right), float(screen.bottom)}, true);
        const auto tint = [&](int r, int g, int b, float opacity = 1.f) {
            return IM_COL32(r, g, b, int(v.opacity * opacity * 255 + .5f));
        };
        const auto yellow = tint(255, 255, 155);
        const auto tile = [&](int id, float x, float y, ImU32 color, float angle = 0, float dx = 0,
                              float dy = 0, bool mirror = false) {
            const auto& sprite = tiles[id];
            const float c = std::cos(angle), s = std::sin(angle);
            const auto corner = [&](float u, float t) {
                u += dx;
                t += dy;
                return point(x + c * u - s * t, y + s * u + c * t);
            };
            auto a = sprite.uv0, b = sprite.uv1;
            if (mirror)
                std::swap(a.x, b.x);
            draw.AddImageQuad(texture, corner(0, 0), corner(sprite.w, 0),
                              corner(sprite.w, sprite.h), corner(0, sprite.h), a, {b.x, a.y}, b,
                              {a.x, b.y}, color);
        };
        for (bool mirror : {false, true}) {
            const float x = mirror ? 160 : 96;
            tile(Lines, x, 180, tint(130, 130, 130), 0, 0, 0, mirror);
            tile(Border, x, 168, tint(255, 255, 255), 0, 0, 0, mirror);
        }

        constexpr float pi = std::numbers::pi_v<float>;
        const float hour = v.ticks * (24.f / 65536.f), angle = hour * pi / 12;
        const bool final = v.FinalHours();
        if (!final) {
            tile(Diamond, 140, 190, v.inverted ? tint(50, 174, 255) : tint(0, 170, 100));
            tile(Day + v.day - 1, 137, 192, yellow);
            tile(Star, 160, 206,
                 tint(255, 255, 110, .79f + .21f * std::cos(float(ImGui::GetTime()) * 2 * pi)),
                 (hour - std::floor(hour)) * 2 * pi, -8, -24);
        }
        draw.PushClipRect(point(100, 155), point(220, 215), true);
        for (int id : {Sun, Moon}) {
            const float a = angle + (id == Sun ? pi : 0);
            tile(id, 148 + 40 * std::sin(a), 202 - 34 * std::cos(a),
                 id == Sun ? tint(255, 100, 110) : tint(255, 255, 55));
        }
        draw.PopClipRect();
        draw.PushClipRect(point(100, 155), point(220, 218), true);
        const int numeral = Hour + int(hour) % 12;
        for (float a : {angle - pi, angle}) {
            tile(numeral, 160, 214, tint(0, 0, 0), a, -7, -58);
            tile(numeral, 160, 214, yellow, a, -8, -59);
        }
        draw.PopClipRect();
        if (final) {
            const int total = int(std::ceil((6. - double(hour)) * 3600));
            const int h = total / 3600, m = total / 60 % 60, s = total % 60;
            const int digits[]{h / 10, h % 10, -1, m / 10, m % 10, -1, s / 10, s % 10};
            constexpr float pos[]{127, 136, 144, 151, 160, 168, 175, 184};
            tile(Frame, 119, 202, tint(255, 255, 195));
            for (int i = 0; i < 8; ++i)
                tile(digits[i] < 0 ? Colon : Digit + digits[i], pos[i], 205, tint(255, 65, 60));
        }
        draw.PopClipRect();
    }
};
} // namespace MM3D::N64Clock
