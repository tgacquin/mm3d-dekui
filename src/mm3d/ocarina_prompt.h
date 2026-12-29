// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <chrono>
#include <optional>
#include "mm3d/notebook_prompt.h"
#include "mm3d/file_name_outline.h"
#include "mm3d/ocarina_vignette.h"
#include "mm3d/ocarina_input.h"

namespace MM3D::OcarinaPrompt {

using namespace NativeInventory;

struct Group {
    float x = 0, y = 0, scale = 1, icon_scale = 1;
};

struct Options {
    bool enabled = true;
    float x = 0, y = 0, scale = 1, icon_scale = 1, spacing = 22;
};

inline std::atomic<bool> enabled{true};
inline std::atomic<float> x{0}, y{0}, scale{1}, icon_scale{1}, spacing{22};
inline std::atomic<unsigned> status{0};

inline void Apply(const Options& o) {
    enabled = o.enabled;
    x = o.x;
    y = o.y;
    scale = o.scale;
    icon_scale = o.icon_scale;
    spacing = o.spacing;
}

struct SinglePrompt {
    ButtonPose pose;
    U32 content_root;
    U32 arrow_texture = 0;
    std::array<ButtonPose, 3> elements{};
    bool reverse = false;
    std::string_view label{};
    U32 button_u = 144, button_v = 0;
    float icon_scale = 1;
};

struct PairPrompt {
    Options options;
    U32 content_root;
    std::array<std::string_view, 2> labels;
    std::array<U32, 2> buttons;
    NameKeyboard::PromptBounds* bounds = nullptr;
    const std::array<ButtonPose, 2>* row_poses = nullptr;
    float backdrop_opacity = 0.f;
    bool fractional = false;
};

struct Hook {
    NotebookPrompt::Hook scratch;
    U32 pass = ~0u, panel = 0, icon = 0, text = 0, texture = 0;
    using Clock = std::chrono::steady_clock;
    Clock::time_point opened{};
    std::optional<Clock::time_point> closing;
    float displayed_alpha = 0, closing_alpha = 0;
    U32 prompt_manager = 0;
    float native_alpha = 0;
    bool map_mode = false, list_mode = false;
    Options map_options{true, 0, 0, 1, 1, 20};
    Group group;
    U32 instrument_layout = 0;

    // Main package, group0 resource11 is the localized parts atlas. Resolve the
    // live record each frame; never retain a resource across package unloading.
    template <class Memory>
    U32 Parts(Memory& memory, U32 id = 11) {
        constexpr U32 registry = NotebookPrompt::Registry;
        if (memory.Read(NotebookPrompt::RegistryLiteral) != std::optional<U32>(registry))
            return 0;
        // The resource registry is the manager subobject at +4.
        // Manager+24 is the layout-name table, not the resource groups.
        auto groups = memory.Read(registry + 4 + 0x24), entries = memory.Read(registry + 4 + 0x28);
        if (!groups || !entries || !Pointer(*groups, 8) || !Pointer(*entries))
            return 0;
        auto range = memory.Read(*groups);
        if (!range || (*range & 65535) <= id)
            return 0;
        const U32 index = (*range >> 16) + id;
        if (index > 4096)
            return 0;
        auto record = memory.Read(*entries + index * 4);
        if (!record || !Pointer(*record, 0x60) ||
            memory.Read(*record + 4) != std::optional<U32>(id << 16))
            return 0;
        return *record + 0xc;
    }

    template <class Memory>
    bool Templates(Memory& memory, U32 layout) {
        icon = text = 0;
        native_alpha = 1;
        texture = Parts(memory);
        if (!texture)
            return false;
        auto list = memory.Read(layout + 0x154), count = memory.Read(layout + 0x158);
        if (!list || !count || *count > 256 || !Pointer(*list, *count * 4))
            return false;
        unsigned buttons = 0;
        for (unsigned i = 0; i < *count; ++i) {
            auto w = memory.Read(*list + 4 * i);
            if (!w)
                continue;
            if (Named(memory, *w, "btn_quit_g") || Named(memory, *w, "btn_music_g")) {
                auto a = memory.Read(*w + 0x134), flags = memory.Read(*w + 0xd4);
                if (!a || !flags)
                    return false;
                const float alpha = std::bit_cast<float>(*a);
                if (!std::isfinite(alpha) || alpha < 0 || alpha > 1)
                    return false;
                native_alpha = std::min(native_alpha, (*flags & 1) ? alpha : 0.f);
                ++buttons;
            }
            auto geo = memory.Read(*w + 0x28);
            if (!geo || !Pointer(*geo, 0x14))
                continue;
            auto kind = memory.Read(*geo + 4);
            if (!kind)
                continue;
            if (Named(memory, *w, "btn_music_pane") &&
                ((*kind & 65535) == 6 || (*kind & 65535) == 4))
                icon = *w;
            if (Named(memory, *w, "e_message_pane") && (*kind & 65535) == 3)
                text = *w;
        }
        return icon && text && buttons == 2;
    }

    template <class Memory>
    void Pass(Memory& memory, U32 manager, U32 screen, Clock::time_point now = Clock::now()) {
        pass = screen;
        if (screen != 5)
            return;
        const U32 previous = panel;
        panel = 0;
        status = 0;
        if (!Pointer(manager, 0x20)) {
            OcarinaInput::instrument_open = false;
            return;
        }
        auto bottom = memory.Read(manager + 28), top = memory.Read(manager + 20);
        NativeInventory::Hook helper;
        NativeInventory::Hook::Buckets from, to;
        if (!bottom || !top || *bottom == *top || !helper.ReadQueue(memory, *bottom, from) ||
            !helper.ReadQueue(memory, *top, to)) {
            OcarinaInput::instrument_open = false;
            return;
        }
        const bool was_instrument = previous && !list_mode && prompt_manager == manager;
        prompt_manager = manager;
        U32 candidate = 0, list = 0;
        list_mode = false;
        for (const auto* buckets : {&from, &to})
            for (const auto& bucket : *buckets)
                for (U32 layout : bucket)
                    if (LayoutNamed(memory, layout, "MenuMusicList"))
                        list = layout;
        for (const auto& bucket : from)
            for (U32 layout : bucket)
                if (LayoutNamed(memory, layout, "MenuOcarina")) {
                    if (candidate)
                        return;
                    candidate = layout;
                }
        if (candidate)
            instrument_layout = candidate;
        if (list && !candidate && LayoutNamed(memory, instrument_layout, "MenuOcarina"))
            candidate = instrument_layout;
        OcarinaInput::instrument_open = candidate || list;
        if (!enabled)
            return;
        // Recognition can hide the native buttons or drop the instrument from
        // the bottom queue entirely. Only the extra top draw gets a fade tail.
        const bool removed = !candidate;
        if (removed && was_instrument && (displayed_alpha > 0 || closing) &&
            LayoutNamed(memory, previous, "MenuOcarina"))
            candidate = previous;
        if (!candidate)
            return;
        status = 1;
        if (!Templates(memory, candidate) || to[15].size() >= 32)
            return;
        if (list) {
            const auto all = scratch.Child(memory, list + 8, "all"),
                       music = scratch.Child(memory, all, "btn_music_g");
            const auto alpha = memory.Read(music + 0x134), flags = memory.Read(music + 0xd4);
            if (!alpha || !flags)
                return;
            const float a = std::bit_cast<float>(*alpha);
            if (!std::isfinite(a) || a < 0 || a > 1)
                return;
            list_mode = true;
            native_alpha = (*flags & 1) ? a : 0.f;
        }
        if (removed || (!list && native_alpha == 0)) {
            if (!was_instrument || candidate != previous || displayed_alpha <= 0)
                return;
            if (!closing) {
                closing = now;
                closing_alpha = displayed_alpha;
            }
            const float elapsed = std::chrono::duration<float>(now - *closing).count();
            native_alpha = closing_alpha * std::clamp(1.f - elapsed / .2f, 0.f, 1.f);
            if (native_alpha <= 0) {
                closing.reset();
                displayed_alpha = 0;
                return;
            }
        } else {
            closing.reset();
        }
        for (const auto& bucket : to)
            if (std::find(bucket.begin(), bucket.end(), candidate) != bucket.end())
                return;
        const U32 at = *top + 4 + 15 * 0x80 + U32(to[15].size()) * 4;
        auto total = memory.Read(*top + 0x844);
        if (!total || !memory.Read(at))
            return;
        panel = candidate;
        if (panel != previous) {
            opened = now;
            displayed_alpha = 0;
        }
        memory.Write(at, panel);
        memory.Write(*top + 0x804 + 15 * 4, U32(to[15].size() + 1));
        memory.Write(*top + 0x844, *total + 1);
        status = 2;
    }

    template <class Memory>
    U32 Root(Memory& memory, U32 layout, U32 sp, bool wide, const SinglePrompt* single = nullptr,
             const PairPrompt* pair = nullptr) {
        scratch.frames.emplace_back();
        auto& frame = scratch.frames.back();
        if (pass != 3 || !panel || layout != panel)
            return layout + 8;
        // If scratch/font validation fails, suppress the extra top-screen copy.
        const U32 root = pair ? pair->content_root : single ? single->content_root : layout + 8;
        const bool flat = single && !single->label.empty();
        if (single && !flat && !single->arrow_texture)
            return root;
        auto flags = memory.Read(root + 0xd4);
        if (!flags)
            return root;
        if (!map_mode && !single && !pair) {
            frame.writes.push_back({root + 0xd4, *flags, *flags & ~1u});
            memory.Write(root + 0xd4, *flags & ~1u);
        }
        const bool instrument = !map_mode && !single && !pair;
        const U32 corner_texture = instrument ? Parts(memory, 6) : 0;
        constexpr U32 CornerNode = 0x2400, CornerGeo = CornerNode + 0x140, MaxSize = 0x25c0;
        const bool backdrop = pair && pair->backdrop_opacity > 0.f;
        const U32 Size = (corner_texture || backdrop) ? MaxSize : CornerNode;
        if (sp < 0x104000 || (sp & 7))
            return root;
        const float s = pair       ? pair->options.scale
                        : single   ? single->pose.scale
                        : map_mode ? map_options.scale
                                   : scale.load(),
                    is = pair       ? pair->options.icon_scale
                         : single   ? single->icon_scale
                         : map_mode ? map_options.icon_scale
                                    : icon_scale.load(),
                    dx = pair       ? pair->options.x
                         : single   ? single->pose.x
                         : map_mode ? map_options.x
                                    : x.load(),
                    dy = pair       ? pair->options.y
                         : single   ? single->pose.y
                         : map_mode ? map_options.y
                                    : y.load(),
                    gap = pair       ? pair->options.spacing
                          : single   ? 0
                          : map_mode ? map_options.spacing
                                     : spacing.load();
        if (!std::isfinite(s) || s <= 0 || !std::isfinite(is) || is <= 0 || !std::isfinite(dx) ||
            !std::isfinite(dy) || !std::isfinite(gap))
            return root;
        const float fade = std::clamp(
            std::chrono::duration<float>(std::chrono::steady_clock::now() - opened).count() / .2f,
            0.f, 1.f);
        const float alpha = ((!instrument || closing) ? 1.f : fade) * native_alpha;
        if (alpha <= 0)
            return root;
        const U32 base = sp - Size;
        for (U32 at = base - Size; at < sp; at += 4)
            if (!memory.Read(at))
                return root;
        auto ig = memory.Read(icon + 0x28), tg = memory.Read(text + 0x28);
        if (!ig || !tg)
            return root;
        auto font = memory.Read(*tg + 0x28);
        if (!font || !Pointer(*font, 0x14))
            return root;
        const std::array<std::string_view, 2> labels =
            pair     ? pair->labels
            : single ? std::array<std::string_view, 2>{flat              ? single->label
                                                       : single->reverse ? "Items"
                                                                         : "Map",
                                                       ""}
            : map_mode ? std::array<std::string_view, 2>{"Move cursor", "Return"}
                       : std::array<std::string_view, 2>{"Songs", list_mode ? "Back" : "Cancel"};
        std::array<std::vector<NotebookFont::Glyph>, 2> glyphs;
        std::array<float, 2> label_width{};
        float height = 0, width = 0;
        for (unsigned row = 0; row < (single ? 1u : 2u); ++row) {
            float pen = 0;
            for (char32_t c : PromptText::Codes(PromptText::Get(memory, labels[row]))) {
                auto g = NotebookFont::Lookup(memory, *font, unsigned(c), pen);
                if (!g)
                    return root;
                glyphs[row].push_back(*g);
                pen += g->advance;
                height = std::bit_cast<float>(g->words[9]);
            }
            // Flat single prompts can use the unused second row for longer labels.
            if (glyphs[row].empty() || glyphs[row].size() > (flat ? 32u : 16u))
                return root;
            label_width[row] = pen;
            width = std::max(width, pen);
        }
        if (height <= 0 || !std::isfinite(height))
            return root;
        bool outlined_label = false;
        if constexpr (requires { memory.HasNameOutline(U32{}); }) {
            // The stacked shoulder-button prompts are the two pause-page destinations.
            if (single && !flat && HDFont::enabled.load() && HDFont::smooth_file_names.load()) {
                auto outlined = glyphs[0];
                outlined_label = std::ranges::all_of(outlined, [&](auto& glyph) {
                    return FileNameOutline::PrepareGlyph(memory, glyph.words);
                });
                if (outlined_label)
                    glyphs[0] = std::move(outlined);
            }
        }
        std::array<U32, MaxSize / 4> words{};
        const auto put = [&](U32 at, U32 v) { words[at / 4] = v; };
        const auto number = [&](U32 at, float v) { put(at, std::bit_cast<U32>(v)); };
        const auto copy = [&](U32 to, U32 from, U32 n) {
            for (U32 i = 0; i < n; i += 4) {
                auto v = memory.Read(from + i);
                if (!v)
                    return false;
                put(to + i, *v);
            }
            return true;
        };
        const auto node = [&](U32 at, U32 geo, float px, float py, float factor) {
            put(at + 0x14, 0);
            put(at + 0x18, 0);
            put(at + 0x20, 0);
            put(at + 0x24, 0xffff);
            put(at + 0x28, geo);
            put(at + 0xd4, 15);
            put(at + 0xdc, words[(at + 0xdc) / 4] & ~0xff00u);
            for (unsigned i = 0; i < 8; ++i)
                number(at + 0xe0 + 4 * i, (i == 0 || i == 5) ? factor : 0);
            number(at + 0xec, px);
            number(at + 0xfc, py);
            for (unsigned i = 0; i < 6; ++i)
                number(at + 0x110 + 4 * i, (i == 0 || i == 4) ? 1 : 0);
            for (unsigned i = 0; i < 3; ++i)
                number(at + 0x128 + 4 * i, 1);
            number(at + 0x134, alpha);
        };
        if (!copy(0, root, 0x140))
            return root;
        node(0, 0, 0, 0, 1);
        put(0x14, base + 0x140);
        put(0x18, single ? (flat ? 5 : 7) : (map_mode || pair) ? 9 : 8);
        if (single)
            put(flat ? 0x150 : 0x158, root);
        else if (map_mode || pair)
            put(0x160, root);
        const float font_scale =
            single && !flat ? std::min(12 / height, 36.f / std::max(1.f, width)) : 12 / height;
        const float right = (wide ? 400.f + (240.f * 16 / 9 - 400) / 2 : 400.f) - 12 + dx;
        const float icon_width = 16 * is,
                    left =
                        right - (single && !flat ? 36.f : icon_width + 4 + width * font_scale) * s;
        const bool icon_on_right = !single || flat;
        if (backdrop) {
            // The last child draws behind both the wrapped photo and the two prompt rows.
            if (!copy(CornerNode, icon, 0x140) || !copy(CornerGeo, *ig, 0x7c))
                return root;
            put(0x164, base + CornerNode);
            put(0x18, 10);
            const float half_width = wide ? 240.f * 16.f / 9.f / 2.f : 200.f;
            node(CornerNode, base + CornerGeo, 200.f - half_width, 0, 1);
            for (unsigned c = 0; c < 3; ++c)
                number(CornerNode + 0x128 + 4 * c, 0);
            number(CornerNode + 0x134, alpha * pair->backdrop_opacity);
            put(CornerGeo + 0xc, 0x100);
            put(CornerGeo + 0x10, 0);
            put(CornerGeo + 0x38, 0);
            for (U32 at : {0x14u, 0x18u, 0x1cu})
                number(CornerGeo + at, 0);
            number(CornerGeo + 0x20, 2 * half_width);
            number(CornerGeo + 0x24, 240);
            for (unsigned c = 0; c < 16; ++c)
                number(CornerGeo + 0x3c + 4 * c, 1);
        }
        if (corner_texture) {
            if (!copy(CornerNode, icon, 0x140) || !copy(CornerGeo, *ig, 0x7c))
                return root;
            // Native traversal is back-to-front. The last child sits under both rows.
            put(0x160, base + CornerNode);
            put(0x18, 9);
            const float screen_right = wide ? 200.f + 240.f * 16 / 9 / 2 : 400.f;
            node(CornerNode, base + CornerGeo, screen_right - OcarinaVignette::Width,
                 240 - OcarinaVignette::Height, 1);
            put(CornerGeo + 4, (words[(CornerGeo + 4) / 4] & 0xffff0000u) | 6);
            OcarinaVignette::SetGeometry(CornerGeo, corner_texture, OcarinaVignette::UV, put,
                                         number);
        }
        for (unsigned row = 0; row < (single ? 1u : 2u); ++row) {
            const U32 offset = 0x180 + row * 0xa00, igoff = offset + 0x140, txt = offset + 0x1c0,
                      tgoff = offset + 0x300, records = offset + 0x610;
            if (!copy(offset, icon, 0x140) || !copy(igoff, *ig, 0x7c) || !copy(txt, text, 0x140) ||
                !copy(tgoff, *tg, 0x30c))
                return root;
            const U32 shadow = 0x1600 + row * 0x500, shadow_geo = shadow + 0x140;
            const U32 icon_shadow = 0x2000 + row * 0x1c0, icon_shadow_geo = icon_shadow + 0x140;
            // Native emission uses front-first ordering for these equal-depth
            // panes. Foregrounds must precede their shadow copies.
            put(0x140 + row * 16, base + offset);
            put(0x144 + row * 16, base + txt);
            put(0x148 + row * 16, base + icon_shadow);
            put(0x14c + row * 16, base + shadow);
            const float cy = 228 + dy -
                             (single && !flat ? 18 * s
                              : row == 0      ? gap * s * (map_mode ? 2 : 1)
                                              : 0);
            const float icon_x = icon_on_right ? right - icon_width * s : left;
            const float text_x = icon_on_right
                                     ? icon_x - (4 + label_width[row] * font_scale +
                                                 icon_width * (group.icon_scale - 1) * .5f) *
                                                    s
                                 : single && !flat ? left + (36 - width * font_scale) * .5f * s
                                                   : left + (icon_width + 4) * s;
            const float text_y = single && !flat ? cy + 14 * s : cy - 6 * s;
            node(offset, base + igoff, icon_x, cy - 8 * is * s, s * is);
            put(igoff + 4, (words[(igoff + 4) / 4] & 0xffff0000u) | 6);
            put(igoff + 0xc, 0x00010101);
            put(igoff + 0x10, texture);
            for (U32 at : {0x14u, 0x18u, 0x1cu})
                number(igoff + at, 0);
            number(igoff + 0x20, 16);
            number(igoff + 0x24, 16);
            // Localized parts.ctxb: START208,0,16x16; B128,0,16x16.
            number(igoff + 0x28, float(pair       ? pair->buttons[row]
                                       : single   ? (flat              ? single->button_u
                                                     : single->reverse ? 176
                                                                       : 192)
                                       : row      ? 128
                                       : map_mode ? 96
                                                  : 208) /
                                     256);
            number(igoff + 0x2c, single && flat                ? float(single->button_v) / 128
                                 : map_mode && !single && !row ? 16.f / 128.f
                                                               : 0.f);
            number(igoff + 0x30, 16.f / 256);
            number(igoff + 0x34, 16.f / 128);
            put(igoff + 0x38, 0);
            for (unsigned i = 0; i < 16; ++i)
                number(igoff + 0x3c + 4 * i, 1);
            node(txt, base + tgoff, text_x, text_y, s * font_scale);
            number(tgoff + 0x34, 0);
            number(tgoff + 0x38, 0);
            put(tgoff + 0x118, words[(tgoff + 0x118) / 4] & ~0xff00u);
            put(tgoff + 0x2fc, base + records);
            for (U32 at : {0x300u, 0x304u, 0x308u})
                put(tgoff + at, glyphs[row].size());
            for (unsigned i = 0; i < glyphs[row].size(); ++i)
                for (unsigned j = 0; j < 15; ++j)
                    put(records + i * 60 + j * 4, glyphs[row][i].words[j]);
            // Draw the same native glyphs in black behind the white label.
            // One native pixel down/right; offset and opacity follow the group.
            for (U32 i = 0; i < 0x140; i += 4)
                put(shadow + i, words[(txt + i) / 4]);
            for (U32 i = 0; i < 0x30c; i += 4)
                put(shadow_geo + i, words[(tgoff + i) / 4]);
            node(shadow, base + shadow_geo, text_x + s, text_y + s, s * font_scale);
            for (U32 i = 0; i < 3; ++i)
                number(shadow + 0x128 + 4 * i, 0);
            number(shadow + 0x134, alpha * .8f);
            if (outlined_label)
                put(shadow + 0xd4, 0);
            for (U32 i = 0; i < 0x140; i += 4)
                put(icon_shadow + i, words[(offset + i) / 4]);
            for (U32 i = 0; i < 0x7c; i += 4)
                put(icon_shadow_geo + i, words[(igoff + i) / 4]);
            node(icon_shadow, base + icon_shadow_geo, icon_x + s * is, cy - 7 * is * s, s * is);
            for (U32 i = 0; i < 3; ++i)
                number(icon_shadow + 0x128 + 4 * i, 0);
            number(icon_shadow + 0x134, alpha * .8f);
        }
        if (single && !flat) {
            // menu_common_parts00 (resource8): native right arrow432,104,16x24,
            // used by UpHintMenu and CursorEventCharSeal. Keep its aspect ratio.
            constexpr U32 arrow = 0xb80, geo = arrow + 0x140, shadow = 0xd40,
                          shadow_geo = shadow + 0x140;
            for (U32 i = 0; i < 0x140; i += 4)
                put(arrow + i, words[(0x180 + i) / 4]);
            for (U32 i = 0; i < 0x7c; i += 4)
                put(geo + i, words[(0x2c0 + i) / 4]);
            node(arrow, base + geo, left + 20 * s, 228 + dy - 30 * s, s);
            put(geo + 0x10, single->arrow_texture);
            number(geo + 0x24, 24);
            number(geo + 0x28, 432.f / 512);
            number(geo + 0x2c, (single->reverse ? 80.f : 104.f) / 128);
            number(geo + 0x30, 16.f / 512);
            number(geo + 0x34, 24.f / 128);
            for (U32 i = 0; i < 0x140; i += 4)
                put(shadow + i, words[(arrow + i) / 4]);
            for (U32 i = 0; i < 0x7c; i += 4)
                put(shadow_geo + i, words[(geo + i) / 4]);
            node(shadow, base + shadow_geo, left + 21 * s, 228 + dy - 29 * s, s);
            for (U32 i = 0; i < 3; ++i)
                number(shadow + 0x128 + 4 * i, 0);
            number(shadow + 0x134, alpha * .8f);
            put(0x150, base + arrow);
            put(0x154, base + shadow);
            // Local adjustments are centered on each element, then carried by
            // the global prompt pose. Shadows use the same transform.
            const std::array<std::array<U32, 2>, 3> nodes{
                {{0x180, 0x2000}, {arrow, shadow}, {0x340, 0x1600}}};
            const std::array<float, 3> centers_x{left + 8 * s, left + 28 * s, left + 18 * s};
            const std::array<float, 3> centers_y{228 + dy - 18 * s, 228 + dy - 18 * s,
                                                 228 + dy + 2 * s};
            for (unsigned i = 0; i < 3; ++i) {
                const auto& p = single->elements[i];
                if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.scale) ||
                    p.scale <= 0)
                    return root;
                for (U32 at : nodes[i]) {
                    const auto get = [&](U32 field) {
                        return std::bit_cast<float>(words[(at + field) / 4]);
                    };
                    number(at + 0xec,
                           centers_x[i] + (get(0xec) - centers_x[i]) * p.scale + p.x * s);
                    number(at + 0xfc,
                           centers_y[i] + (get(0xfc) - centers_y[i]) * p.scale + p.y * s);
                    number(at + 0xe0, get(0xe0) * p.scale);
                    number(at + 0xf4, get(0xf4) * p.scale);
                    if (single->reverse) {
                        const float w = (i == 2 ? width * font_scale : 16.f) * s * p.scale;
                        // Mirror the arrangement, never the artwork or text.
                        const float shadow_shift = at == nodes[i][1] ? 2 * s * p.scale : 0;
                        number(at + 0xec, 400 - get(0xec) - w + shadow_shift);
                    }
                }
            }
        }
        if (!std::isfinite(group.x) || !std::isfinite(group.y) || !std::isfinite(group.scale) ||
            !std::isfinite(group.icon_scale) || group.scale <= 0 || group.icon_scale <= 0)
            return root;
        if (group.x != 0 || group.y != 0 || group.scale != 1 || group.icon_scale != 1) {
            // Transform only this prompt's generated panes, never its wrapped
            // content. Each dungeon hint uses the same screen-space anchor.
            const float anchor_x = (wide ? 400.f + (240.f * 16 / 9 - 400) / 2 : 400.f) - 12;
            const auto get = [&](U32 at) { return std::bit_cast<float>(words[at / 4]); };
            for (unsigned row = 0; row < (single ? 1u : 2u); ++row) {
                const U32 icon_at = 0x180 + row * 0xa00;
                const float cx = get(icon_at + 0xec) + 8 * get(icon_at + 0xe0);
                const float cy = get(icon_at + 0xfc) + 8 * get(icon_at + 0xf4);
                for (const U32 at :
                     {icon_at, icon_at + 0x1c0, 0x2000 + row * 0x1c0, 0x1600 + row * 0x500}) {
                    const bool icon_pane = at == icon_at || at == 0x2000 + row * 0x1c0;
                    const float factor = icon_pane ? group.icon_scale : 1.f;
                    const float px =
                        icon_pane ? cx + (get(at + 0xec) - cx) * factor : get(at + 0xec);
                    const float py =
                        icon_pane ? cy + (get(at + 0xfc) - cy) * factor : get(at + 0xfc);
                    number(at + 0xec, anchor_x + (px - anchor_x) * group.scale + group.x);
                    number(at + 0xfc, 228 + (py - 228) * group.scale + group.y);
                    number(at + 0xe0, get(at + 0xe0) * group.scale * factor);
                    number(at + 0xf4, get(at + 0xf4) * group.scale * factor);
                }
            }
        }
        if (pair && pair->row_poses) {
            for (unsigned row = 0; row < 2; ++row) {
                const auto& p = (*pair->row_poses)[row];
                const float cy = 228 + dy - (row == 0 ? gap * s : 0);
                const U32 head = 0x180 + row * 0xa00;
                for (U32 at : {head, head + 0x1c0, 0x1600 + row * 0x500, 0x2000 + row * 0x1c0}) {
                    const auto get = [&](U32 off) {
                        return std::bit_cast<float>(words[(at + off) / 4]);
                    };
                    number(at + 0xec, right + (get(0xec) - right) * p.scale + p.x);
                    number(at + 0xfc, cy + (get(0xfc) - cy) * p.scale + p.y);
                    number(at + 0xe0, get(0xe0) * p.scale);
                    number(at + 0xf4, get(0xf4) * p.scale);
                }
            }
        }
        if (pair && pair->bounds) {
            // Report the final screen-space geometry, including localization, F1
            // scaling and shadows, to the keyboard foreground compositor.
            NameKeyboard::PromptBounds bounds{1e6f, 1e6f, -1e6f, -1e6f};
            const auto include = [&](U32 node, float x, float y, float w, float h) {
                const auto get = [&](U32 at) {
                    return std::bit_cast<float>(words[(node + at) / 4]);
                };
                const float sx = get(0xe0), sy = get(0xf4), px = get(0xec) + x * sx,
                            py = get(0xfc) + y * sy;
                bounds.left = std::min(bounds.left, px);
                bounds.top = std::min(bounds.top, py);
                bounds.right = std::max(bounds.right, px + w * sx);
                bounds.bottom = std::max(bounds.bottom, py + h * sy);
            };
            for (unsigned row = 0; row < 2; ++row) {
                for (U32 at : {0x180 + row * 0xa00, 0x2000 + row * 0x1c0})
                    include(at, 0, 0, 16, 16);
                for (const auto& glyph : glyphs[row]) {
                    const auto f = [&](unsigned i) { return std::bit_cast<float>(glyph.words[i]); };
                    for (U32 at : {0x340 + row * 0xa00, 0x1600 + row * 0x500})
                        include(at, f(5), f(6), f(8), f(9));
                }
            }
            *pair->bounds = bounds;
        }
        if (pair && pair->fractional)
            frame.prompt_panes.assign(words.begin() + 0x140 / 4, words.begin() + 0x160 / 4);
        for (U32 i = 0; i < Size / 4; ++i)
            frame.writes.push_back({base + i * 4, *memory.Read(base + i * 4), words[i]});
        for (auto w : frame.writes)
            memory.Write(w.address, w.after);
        frame.sp = sp;
        status = 3;
        if (instrument)
            displayed_alpha = alpha;
        return base;
    }

    template <class Memory>
    U32 End(Memory& memory) {
        return scratch.End(memory);
    }
};
}
