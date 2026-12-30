// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <imgui.h>
#include "common/math_util.h"
#include "mm3d/hd_font.h"
#include "mm3d/keyboard_texture.h"
#include "mm3d/name_keyboard.h"
#include "mm3d/prompt_text.h"

namespace MM3D::NameKeyboard {

// Add the game's bitmap glyphs to the same ImGui atlas as the HD keyboard. Each
// key can then use the existing renderer, including its growth and slide tracks.
inline void FillNativeFont(ImFont& font, ImFontAtlas& atlas, const ImFontAtlasCustomRect& rect,
                           unsigned char* pixels, const HDFont::NativeFont& source) {
    using Face = HDFont::NativeFont;
    font.ClearOutputData();
    font.ContainerAtlas = &atlas;
    // BuildLookupTable reads the atlas configuration for ellipsis selection.
    font.Sources = atlas.Sources.Data;
    font.SourcesCount = 1;
    font.FontSize = Face::CellHeight;
    for (unsigned y = 0; y < Face::Height; ++y) {
        auto* row = pixels + 4 * ((rect.Y + y) * atlas.TexWidth + rect.X);
        for (unsigned x = 0; x < Face::Width; ++x, row += 4) {
            row[0] = row[1] = row[2] = 255;
            row[3] = source.alpha[y * Face::Width + x];
        }
    }
    for (const auto& g : source.glyphs) {
        unsigned first = Face::CellWidth, end = 0;
        for (unsigned y = 0; y < Face::CellHeight; ++y)
            for (unsigned x = 0; x < Face::CellWidth; ++x)
                if (source.alpha[(g.y + y) * Face::Width + g.x + x]) {
                    first = std::min(first, x);
                    end = std::max(end, x + 1);
                }
        if (!end)
            first = 0;
        const float u = rect.X + g.x, v = rect.Y + g.y;
        font.AddGlyph(nullptr, ImWchar(g.code), float(first) - g.left, 0, float(end) - g.left,
                      Face::CellHeight, (u + first) * atlas.TexUvScale.x, v * atlas.TexUvScale.y,
                      (u + end) * atlas.TexUvScale.x, (v + Face::CellHeight) * atlas.TexUvScale.y,
                      g.advance);
    }
    font.BuildLookupTable();
}

// Only copy printable Latin keyboard cells, so a partial pack does not
// reserve three full high-resolution font pages in the overlay atlas.
constexpr unsigned PackCellWidth = HDFont::NativeFont::CellWidth * FontSheets::Scale;
constexpr unsigned PackCellHeight = HDFont::NativeFont::CellHeight * FontSheets::Scale;
constexpr unsigned PackColumns = 15, PackRows = 14;

inline void FillPackFont(ImFont& font, ImFontAtlas& atlas, const ImFontAtlasCustomRect& rect,
                         unsigned char* pixels, const HDFont::NativeFont& source,
                         const FontSheets& pack, const ImFont& fallback) {
    font.ClearOutputData();
    font.ContainerAtlas = &atlas;
    font.Sources = atlas.Sources.Data;
    font.SourcesCount = 1;
    font.FontSize = fallback.FontSize;
    // ImGui resolves duplicate codes to their last entry. Missing sheets and
    // blank cells therefore keep the selected HD or native glyph and its UVs.
    font.Glyphs = fallback.Glyphs;
    constexpr unsigned scale = FontSheets::Scale;
    const float unit = font.FontSize / HDFont::NativeFont::CellHeight;
    unsigned slot = 0;
    for (const auto& g : source.glyphs) {
        if (!((g.code >= 0x21 && g.code <= 0x7e) || (g.code >= 0xa1 && g.code <= 0xff) ||
              g.code == 0x152 || g.code == 0x153 || g.code == 0x20ac))
            continue;
        const auto& sheet = pack.alpha[g.y / 256];
        if (sheet.empty() || slot >= PackColumns * PackRows)
            continue;
        const unsigned u = rect.X + slot % PackColumns * PackCellWidth;
        const unsigned v = rect.Y + slot / PackColumns * PackCellHeight;
        unsigned first = PackCellWidth, end = 0;
        for (unsigned y = 0; y < PackCellHeight; ++y) {
            const auto* src = sheet.data() + ((g.y % 256) * scale + y) * FontSheets::Stride + g.x * scale;
            auto* dst = pixels + 4 * ((v + y) * atlas.TexWidth + u);
            for (unsigned x = 0; x < PackCellWidth; ++x, dst += 4) {
                dst[0] = dst[1] = dst[2] = 255;
                dst[3] = src[x];
                if (src[x]) {
                    first = std::min(first, x);
                    end = std::max(end, x + 1);
                }
            }
        }
        if (!end)
            continue;
        ++slot;
        font.AddGlyph(nullptr, ImWchar(g.code), (float(first) / scale - g.left) * unit, 0,
                      (float(end) / scale - g.left) * unit, font.FontSize,
                      (u + first) * atlas.TexUvScale.x, v * atlas.TexUvScale.y,
                      (u + end) * atlas.TexUvScale.x, (v + PackCellHeight) * atlas.TexUvScale.y,
                      g.advance * unit);
    }
    font.BuildLookupTable();
}

inline constexpr PromptText::Entry CapsLabel{"Caps",      "Verr. maj.",  "Bloq. may.",
                                             "Feststell", "Bloc Maiusc", {"大文字"}};
inline constexpr PromptText::Entry ShiftLabel{"Shift",    "Maj.",   "Mayús.",
                                              "Umschalt", "Maiusc", {"シフト"}};

inline ModifierLayout MeasureModifiers(ImFont& font, unsigned language) {
    const auto width = [&](const PromptText::Entry& label, float original) {
        const auto translated = PromptText::Translate(language, label);
        if (translated == label.english)
            return original;
        const auto advance = [&](std::string_view text) {
            return font.CalcTextSizeA(20.f, FLT_MAX, 0, text.data(), text.data() + text.size()).x;
        };
        const float english_fit = std::min(1.f, (original - 4.f) / advance(label.english));
        return std::max(original, 4.f + advance(translated) * english_fit);
    };
    return {language, width(CapsLabel, ModifierLayout::CapsWidth),
            width(ShiftLabel, ModifierLayout::ShiftWidth)};
}

struct Placement {
    float x, y, scale;

    Placement(const Common::Rectangle<u32>& screen, const Pose& pose) {
        const float unit = screen.GetHeight() / 240.f;
        scale = unit * pose.scale;
        x = (screen.left + screen.right) * .5f + unit * pose.x - 160 * scale;
        y = screen.top + unit * (117 + pose.y) - 117 * scale;
    }

    ImVec2 Point(float px, float py) const {
        return {x + scale * px, y + scale * py};
    }
};

inline void DrawKeys(const View& view, const Pose& pose, const std::array<float, 3>& caret_color,
                     const std::array<float, 3>& line_color, const Common::Rectangle<u32>& screen,
                     ImFont& font, ImTextureID font_texture, const ImFontAtlasCustomRect* cursor) {
    auto& draw = *ImGui::GetBackgroundDrawList();

    Placement p(screen, pose);
    const auto color = [alpha = view.Opacity()](int r, int g, int b, float a = 1.f) {
        return IM_COL32(r, g, b, int(255 * a * alpha + .5f));
    };
    const auto rect = [&](float x, float y, float w, float h, ImU32 tl, ImU32 tr, ImU32 br,
                          ImU32 bl) {
        draw.AddRectFilledMultiColor(p.Point(x, y), p.Point(x + w, y + h), tl, tr, br, bl);
    };
    const float unit = screen.GetHeight() / 240.f;
    p.x += unit * view.OffsetX(pose, screen.GetWidth() / unit);

    const auto tint = [alpha = view.Opacity()](const std::array<float, 3>& rgb, float opacity) {
        return ImGui::ColorConvertFloat4ToU32({rgb[0], rgb[1], rgb[2], alpha * opacity});
    };

    // Name field: the two edges fade out horizontally around the caret.
    for (float y : {1.f, 30.f}) {
        const auto edge = tint(line_color, .65f), clear_edge = tint(line_color, 0);
        rect(30, y, 137, 1.2f, clear_edge, edge, edge, clear_edge);
        rect(167, y, 137, 1.2f, edge, clear_edge, clear_edge, edge);
    }
    draw.PushTextureID(font_texture);
    const auto name_ink = color(244, 241, 214);
    for (unsigned i = 0; i < view.length; ++i) {
        const auto code = static_cast<ImWchar>(view.name[i]);
        const auto* glyph = font.FindGlyph(code);
        if (!glyph || !glyph->Visible)
            continue;
        const float size = 20 * p.scale;
        const auto center = p.Point(FieldX + CellWidth * i, 15.f);
        font.RenderChar(&draw, size,
                        {center.x - (glyph->X0 + glyph->X1) * .5f * size / font.FontSize,
                         center.y - size * .5f},
                        name_ink, code);
    }
    draw.PopTextureID();
    const auto caret = tint(caret_color, view.CaretOpacity());
    rect(FieldX + CellWidth * view.length - 5, 24, 10, 1.6f, caret, caret, caret, caret);

    draw.PushTextureID(font_texture);
    const auto clip_min = draw.GetClipRectMin(), clip_max = draw.GetClipRectMax();
    const ImVec4 clip{clip_min.x, clip_min.y, clip_max.x, clip_max.y};
    for (unsigned i = 0; i < view.Count(); ++i) {
        const auto k = view.At(i);
        const bool selected = i == view.focus;
        const int light = selected ? 255 : k.active ? 230 : 166;
        const auto ink = color(light, light, selected ? 102 : light);
        const auto center = p.Point(k.x, k.y);
        if (k.command == Command::Glyph) {
            const ImWchar code = static_cast<ImWchar>(k.glyph);
            const auto* glyph = font.FindGlyph(code);
            if (!glyph || !glyph->Visible)
                continue;
            const float t = view.growth[i], growth = 1.f + .24f * t * t * (3 - 2 * t);
            const float size = 20 * p.scale * growth, ratio = size / font.FontSize;
            font.RenderChar(
                &draw, size,
                {center.x - (glyph->X0 + glyph->X1) * .5f * ratio, center.y - size * .5f}, ink,
                code);
        } else {
            const unsigned language = view.modifiers.language;
            const char* label = "";
            switch (k.command) {
            case Command::Alphabet:
                label = "ABC/123";
                break;
            case Command::Accents:
                label = "À Á";
                break;
            case Command::Caps:
                label = PromptText::Translate(language, CapsLabel).data();
                break;
            case Command::Shift:
                label = PromptText::Translate(language, ShiftLabel).data();
                break;
            case Command::JapanTab:
                label = i == 0 ? "ひらがな" : i == 1 ? "カタカナ" : "ABC/123";
                break;
            case Command::Voice:
                label = "濁点";
                break;
            case Command::HalfVoice:
                label = "半濁点";
                break;
            case Command::Small:
                label = "小文字";
                break;
            case Command::Space:
                label = "空白";
                break;
            case Command::Okay:
                label = view.japanese ? "決定" : "OK";
                break;
            default:
                break;
            }
            const auto text = font.CalcTextSizeA(20.f, FLT_MAX, 0, label);
            const float fit = p.scale * std::min(1.f, (k.width - 4) / text.x);
            font.RenderText(&draw, 20 * fit,
                            {center.x - text.x * fit * .5f, center.y - text.y * fit * .5f}, ink,
                            clip, label, nullptr);
        }
    }
    draw.PopTextureID();
    const auto key = view.At(view.focus);
    const bool word = key.command != Command::Glyph;
    const float height = 29.f;
    const float width = word ? key.width + 6.f : height;
    const float left_x = key.x + pose.cursor_x - width * .5f,
                top_y = key.y + pose.cursor_y - height * .5f;
    if (cursor) {
        // CursorItemCollect uses four 12-texel corners and stretches their shared
        // middle row and column for the edges. Only the second cell pulses.
        const float corner = 6.f;
        const float xs[]{left_x, left_x + corner, left_x + width - corner, left_x + width};
        const float ys[]{top_y, top_y + corner, top_y + height - corner, top_y + height};
        const float uv[]{.5f, 12.f, 12.f, 23.5f};
        const auto* atlas = ImGui::GetIO().Fonts;
        for (unsigned layer = 0; layer < 2; ++layer) {
            const auto ink = color(255, 255, 255, layer ? view.Glow() : 1.f);
            for (unsigned y = 0; y < 3; ++y)
                for (unsigned x = 0; x < 3; ++x) {
                    if (x == 1 && y == 1)
                        continue;
                    const float u = cursor->X + 24 * layer, v = cursor->Y;
                    draw.AddImage(
                        atlas->TexID, p.Point(xs[x], ys[y]), p.Point(xs[x + 1], ys[y + 1]),
                        {(u + uv[x]) * atlas->TexUvScale.x, (v + uv[y]) * atlas->TexUvScale.y},
                        {(u + uv[x + 1]) * atlas->TexUvScale.x,
                         (v + uv[y + 1]) * atlas->TexUvScale.y},
                        ink);
                }
        }
    } else {
        draw.AddRect(p.Point(left_x + 1.5f, top_y + 1.5f),
                     p.Point(left_x + width - 1.5f, top_y + height - 1.5f),
                     color(255, 221, 94, .7f + .3f * view.Glow()), 3 * p.scale, 0, 1.5f * p.scale);
    }
}

// The shadow is part of the native background pass. Protect the actual prompt
// bounds during slides or when F1 places keyboard lettering over the prompts.
inline void Draw(const View& view, const Pose& pose, const std::array<float, 3>& caret_color,
                 const std::array<float, 3>& line_color, const Common::Rectangle<u32>& screen,
                 ImFont& font, ImTextureID font_texture, const ImFontAtlasCustomRect* cursor) {
    const float unit = screen.GetHeight() / 240.f;
    const float x = (screen.left + screen.right) * .5f - 200 * unit, y = screen.top;
    const auto& b = view.prompts;
    const float x0 = std::clamp(x + b.left * unit, float(screen.left), float(screen.right));
    const float x1 = std::clamp(x + b.right * unit, float(screen.left), float(screen.right));
    const float y0 = std::clamp(y + b.top * unit, float(screen.top), float(screen.bottom));
    const float y1 = std::clamp(y + b.bottom * unit, float(screen.top), float(screen.bottom));
    const auto clipped = [&](float left, float top, float right, float bottom) {
        if (left >= right || top >= bottom)
            return;
        auto& draw = *ImGui::GetBackgroundDrawList();
        draw.PushClipRect({left, top}, {right, bottom}, true);
        DrawKeys(view, pose, caret_color, line_color, screen, font, font_texture, cursor);
        draw.PopClipRect();
    };
    if (x0 >= x1 || y0 >= y1)
        clipped(screen.left, screen.top, screen.right, screen.bottom);
    else {
        clipped(screen.left, screen.top, screen.right, y0);
        clipped(screen.left, y0, x0, y1);
        clipped(x1, y0, screen.right, y1);
        clipped(screen.left, y1, screen.right, screen.bottom);
    }
}
} // namespace MM3D::NameKeyboard
