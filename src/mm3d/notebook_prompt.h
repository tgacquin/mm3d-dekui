// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/guest_addresses.h"
#include "mm3d/prompt_text.h"
#include <string_view>
#include "mm3d/native_inventory.h"
#include "mm3d/notebook_font.h"
#include "mm3d/ui_layout.h"

namespace MM3D::NotebookPrompt {

using namespace NativeInventory;
inline std::atomic<bool> enabled{true};
inline std::atomic<float> icon_scale{1.f};
inline GearMenu::AtomicPose pose, map_pose;
inline std::atomic<bool> map_enabled{true}, schedule_enabled{true};
inline std::atomic<float> schedule_y{-40.f};
inline std::atomic<unsigned> status{0};
// Main resource registry, Restoration + HD HUD v110. Its address is unchanged
// from retail; validate the init literal as well as both loaded texture IDs.
constexpr U32 RegistryLiteral = 0x13ace8, Registry = 0x7cdc9c;
constexpr U32 ScratchSize = 0x3000;
constexpr std::string_view Label = "Schedule details", MapLabel = "View map",
                           ScheduleLabel = "View schedule";
constexpr std::string_view AlarmLabel = "Set alarm", EventsLabel = "View events",
                           ScheduleDetailsLabel = "Event details";
// Retail accessors 1C10C8/1C6260/18EFD0 relocate independently in the
// installed Restoration build. Guard their complete bodies and literals.
constexpr std::array<std::pair<U32, U32>, 12> AvailabilityCode{
    {{0x1c12d0, 0xe59f000c},
     {0x1c12d4, 0xe0800081},
     {0x1c12d8, 0xe2800b06},
     {0x1c12dc, 0xe28000ac},
     {0x1c12e0, 0xe12fff1e},
     {0x1c12e4, GuestAddress::ActiveSave},
     {0x1c6468, 0xe0800181},
     {0x1c646c, 0xe2800014},
     {0x1c6470, 0xe12fff1e},
     {0x18f12c, 0xe59f0000},
     {0x18f130, 0xe12fff1e},
     {0x18f134, GuestAddress::NotebookSchedule}}};

template <class Memory>
bool AvailabilityCodeMatches(Memory& memory) {
    for (auto [at, word] : AvailabilityCode)
        if (memory.Read(at) != std::optional<U32>(word))
            return false;
    return true;
}

// Both pages use byte +0x15 for automatic entry updates. Zero is interactive.
template <class Memory>
std::optional<U32> PresentationPhase(Memory& memory, U32 owner) {
    const auto state = Pointer(owner, 0x18) ? memory.Read(owner + 0x14) : std::nullopt;
    if (!state)
        return {};
    return (*state >> 8) & 255;
}

template <class Memory>
std::optional<bool> DetailsAvailable(Memory& memory, U32 owner, bool* transitioning = nullptr) {
    if (transitioning)
        *transitioning = false;
    if (!Pointer(owner, 0x258) || !AvailabilityCodeMatches(memory))
        return {};
    const auto byte = [&](U32 at) -> std::optional<U32> {
        if (!Pointer(at & ~3u))
            return {};
        auto word = memory.Read(at & ~3u);
        return word ? std::optional<U32>((*word >> ((at & 3) * 8)) & 255) : std::nullopt;
    };

    auto table = memory.Read(owner + 0x6c), selection = memory.Read(owner + 0x254);
    if (!table || !selection || !Pointer(*table, 128 * 0x12))
        return {};
    const auto row = (*selection >> 8) & 255, column = (*selection >> 16) & 255;
    // Native indices are signed bytes; reject negative/transitional selections.
    if (row >= 128 || column >= 8)
        return {};
    auto count = byte(*table + row * 0x12);
    if (!count || *count > 8)
        return {};
    // A row change can precede resetting the previous row's sub-event index.
    // Preserve the confirmed opacity until that sub-event index is valid again.
    if (column >= *count) {
        if (transitioning)
            *transitioning = *count != 0;
        return false;
    }
    auto event = byte(*table + row * 0x12 + column * 2 + 2);
    if (!event)
        return {};
    auto flags = byte(GuestAddress::NotebookEvents + *event * 2);
    auto details = byte(GuestAddress::NotebookSchedule + 0x18 + *event * 8);
    if (!flags || !details)
        return {};
    return *details != 0 && (*flags & 0x80) == 0;
}

// The game toggles in_btn_map_anim and this flag together when the
// selected Event Notes stage changes.
template <class Memory>
bool EventMapButtonShown(Memory& memory, U32 owner) {
    return (memory.Read(owner + 0x360).value_or(0) & 0xff00u) != 0;
}

template <class Memory>
std::optional<bool> ScheduleDetailsAvailable(Memory& memory, U32 owner, U32 layout) {
    if (!Pointer(owner, 0x5a0) || memory.Read(owner + 0x44) != std::optional<U32>(layout) ||
        !LayoutNamed(memory, layout, "MenuSchedule"))
        return {};
    auto selection = memory.Read(owner + 0x10), event = memory.Read(owner + 0x59c);
    if (!selection || !event)
        return {};
    // Native schedule navigation stores the selected timeline event at +59C;
    // empty days clear it. Column zero selects the character biography.
    const auto column = *selection & 255;
    if (column == 0 || column > 5 || !*event)
        return false;
    return Pointer(*event) && memory.Read(*event).has_value();
}

struct Hook {
    struct Frame {
        U32 sp = 0;
        std::vector<NativeInventory::Hook::Write> writes;
        std::vector<U32> prompt_panes;
    };

    bool OwnsPromptPane(U32 pane) const {
        for (auto it = frames.rbegin(); it != frames.rend(); ++it)
            if (std::find(it->prompt_panes.begin(), it->prompt_panes.end(), pane) !=
                it->prompt_panes.end())
                return true;
        return false;
    }

    template <class Memory>
    static U32 BlackPane(Memory& memory, Frame& frame, U32 root, U32 plate, U32 sp, float alpha,
                         float left, float top, float width, float height, bool above_content) {
        constexpr U32 Size = 0x800, Node = 0x180, Geo = 0x2c0;
        if (sp < 0x102000 || (sp & 7))
            return root;
        const U32 base = sp - Size;
        for (U32 at = base - Size; at < sp; at += 4)
            if (!memory.Read(at))
                return root;
        std::array<U32, Size / 4> words{};
        auto put = [&](U32 at, U32 v) { words[at / 4] = v; };
        auto number = [&](U32 at, float v) { put(at, std::bit_cast<U32>(v)); };
        auto copy = [&](U32 at, U32 from, U32 size) {
            for (U32 n = 0; n < size; n += 4) {
                auto v = memory.Read(from + n);
                if (!v)
                    return false;
                put(at + n, *v);
            }
            return true;
        };
        if (!copy(0, root, PaneField::Size) || !copy(Node, plate, PaneField::Size))
            return root;
        auto geometry = memory.Read(plate + PaneField::Geometry);
        if (!geometry || !copy(Geo, *geometry, RectField::Size))
            return root;
        put(PaneField::Children, base + PaneField::Size);
        put(PaneField::ChildCount, 2);
        put(PaneField::ChildLayout, 0);
        put(PaneField::ChildGroup, 0xffff);
        put(PaneField::Geometry, 0);
        // Native traversal visits children from last to first.
        put(PaneField::Size, above_content ? base + Node : root);
        put(0x144, above_content ? root : base + Node);
        put(Node + PaneField::Children, 0);
        put(Node + PaneField::ChildCount, 0);
        put(Node + PaneField::ChildLayout, 0);
        put(Node + PaneField::ChildGroup, 0xffff);
        put(Node + PaneField::Geometry, base + Geo);
        put(Node + PaneField::Flags, 15);
        put(Node + 0xdc, words[(Node + 0xdc) / 4] & ~0xff00u);
        for (unsigned i = 0; i < 8; ++i)
            number(Node + PaneField::XX + i * 4, (i == 0 || i == 5) ? 1.f : 0.f);
        for (unsigned i = 0; i < 3; ++i)
            number(Node + PaneField::Red + i * 4, 0);
        number(Node + PaneField::Alpha, std::clamp(alpha, 0.f, 1.f));
        // Keep the type-6 sprite/vtable, but remove its optional texture.
        // The native emitter then selects its untextured color shader.
        put(Geo + 0x10, 0);
        put(Geo + 0xc, 0x00000100);
        put(Geo + 0x38, 0);
        number(Geo + RectField::X, left);
        number(Geo + RectField::Y, top);
        number(Geo + 0x1c, 0);
        number(Geo + RectField::Width, width);
        number(Geo + RectField::Height, height);
        for (unsigned c = 0; c < 16; ++c)
            number(Geo + 0x3c + c * 4, 1.f);
        for (U32 i = 0; i < words.size(); ++i)
            frame.writes.push_back({base + 4 * i, *memory.Read(base + 4 * i), words[i]});
        for (auto w : frame.writes)
            memory.Write(w.address, w.after);
        frame.sp = sp;
        return base;
    }

    std::vector<Frame> frames;
    U32 details_owner = 0, details_layout = 0, details_table = 0;
    bool last_details_available = false;

    template <class Memory>
    std::optional<bool> EventDetailsAvailable(Memory& memory, U32 owner, U32 layout) {
        const U32 table = memory.Read(owner + 0x6c).value_or(0);
        if (owner != details_owner || layout != details_layout || table != details_table) {
            details_owner = owner;
            details_layout = layout;
            details_table = table;
            last_details_available = false;
        }
        bool transitioning = false;
        auto available = DetailsAvailable(memory, owner, &transitioning);
        if (transitioning)
            return last_details_available;
        if (available)
            last_details_available = *available;
        return available;
    }

    template <class Memory>
    static U32 Child(Memory& memory, U32 node, const char* name) {
        auto list = memory.Read(node + PaneField::Children),
             count = memory.Read(node + PaneField::ChildCount);
        if (!list || !count || *count > 32 || !Pointer(*list, *count * 4))
            return 0;
        for (unsigned i = 0; i < *count; ++i) {
            auto child = memory.Read(*list + 4 * i);
            if (child && Named(memory, *child, name))
                return *child;
        }
        return 0;
    }

    template <class Memory>
    std::optional<float> ScrollbarOpacity(Memory& memory, U32 owner, bool schedule) {
        auto layout = memory.Read(owner + (schedule ? 0x5c0 : 0x78));
        if (!layout || !LayoutNamed(memory, *layout, "ScrollBar"))
            return {};
        // ScrollBar's in/out animations fade its `all` group independently
        // of the selected event and the description window.
        const auto all = Child(memory, *layout + 8, "all");
        if (!all)
            return {};
        auto bits = memory.Read(all + PaneField::Alpha);
        if (!bits)
            return {};
        const float alpha = std::bit_cast<float>(*bits);
        if (std::isfinite(alpha) && alpha >= 0 && alpha <= 1)
            return alpha;
        return {};
    }

    template <class Memory>
    U32 Build(Memory& memory, U32 layout, U32 owner, U32 sp, float alpha, float brightness = 1.f) {
        frames.emplace_back();
        status = 1;
        if (PresentationPhase(memory, owner) != 0)
            return layout + 8;
        const bool schedule = LayoutNamed(memory, layout, "MenuSchedule");
        const auto detail_label =
            PromptText::Codes(PromptText::Get(memory, schedule ? ScheduleDetailsLabel : Label));
        const auto map_label =
            PromptText::Codes(PromptText::Get(memory, schedule ? AlarmLabel : MapLabel));
        const auto page_label =
            PromptText::Codes(PromptText::Get(memory, schedule ? EventsLabel : ScheduleLabel));
        const auto back_label =
            PromptText::Codes(PromptText::Get(memory, schedule ? "Back" : "Return"));
        // Store all four runs contiguously after the last pane. Localized rows
        // share this space; the English labels do not set per-row limits.
        constexpr U32 Glyphs = 0x1d00, GlyphBytes = 15 * sizeof(U32);
        if (detail_label.empty() || map_label.empty() || page_label.empty() || back_label.empty() ||
            detail_label.size() + map_label.size() + page_label.size() + back_label.size() >
                (ScratchSize - Glyphs) / GlyphBytes)
            return layout + 8;
        const U32 map_records = Glyphs + detail_label.size() * GlyphBytes;
        const U32 page_records = map_records + map_label.size() * GlyphBytes;
        const U32 back_records = page_records + page_label.size() * GlyphBytes;
        const bool show_a = enabled.load(), show_map = map_enabled.load(),
                   show_schedule = schedule_enabled.load();
        if ((!show_a && !show_map && !show_schedule) || alpha <= 0)
            return layout + 8;
        const float x = pose.x.load(), y = pose.y.load(), scale = pose.scale.load();
        const float icons = icon_scale.load(), sy = schedule_y.load();
        if (show_schedule && !std::isfinite(sy))
            return layout + 8;
        if (!std::isfinite(icons) || icons <= 0)
            return layout + 8;
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(scale) || scale <= 0 ||
            !std::isfinite(alpha) || alpha > 1 || sp < 0x104000 || (sp & 7))
            return layout + 8;
        const float mx = map_pose.x.load(), my = map_pose.y.load(), ms = map_pose.scale.load();
        if (show_map && (!std::isfinite(mx) || !std::isfinite(my) || !std::isfinite(ms) || ms <= 0))
            return layout + 8;
        if (memory.Read(RegistryLiteral) != std::optional<U32>(Registry))
            return layout + 8;
        // Pictogram has three nodes and a single textured pane. Use the bound
        // A prompt as a read-only template, even when its character is hidden.
        auto prompt = memory.Read(owner + 0x2a8), anchor = memory.Read(owner + 0x290);
        if (!prompt || !anchor || !LayoutNamed(memory, *prompt, "Pictogram") ||
            !Named(memory, *anchor, "disp_a_icon_n") || memory.Read(*prompt + 0x180) != anchor)
            return layout + 8;
        U32 all = Child(memory, *prompt + 8, "all"), pict = all ? Child(memory, all, "pict") : 0;
        auto geometry = pict ? memory.Read(pict + PaneField::Geometry) : std::optional<U32>{};
        if (!geometry || !Pointer(*geometry, RectField::Size) || !Named(memory, pict, "pict"))
            return layout + 8;
        auto type = memory.Read(*geometry + 4), texture = memory.Read(*geometry + 0x10);
        if (!type || (*type & 65535) != 6 || !texture)
            return layout + 8;
        // Reuse the font bound to the actual event-description text widget.
        const U32 panel_all = Child(memory, layout + 8, "all");
        const U32 detail = panel_all ? Child(memory, panel_all,
                                             schedule ? "sche_quest_detail" : "quest_list_detail")
                                     : 0;
        NativeInventory::Hook helper;
        std::vector<NativeInventory::Hook::Write> unused;
        std::vector<U32> nodes;
        if (!detail || !helper.Transform(memory, detail, unused, nodes, {1, 0, 0, 1, 0, 0}))
            return layout + 8;
        U32 text_node = 0, text_geometry = 0;
        std::vector<NotebookFont::Glyph> glyphs(detail_label.size());
        std::vector<NotebookFont::Glyph> map_glyphs(map_label.size());
        std::vector<NotebookFont::Glyph> schedule_glyphs(page_label.size());
        std::vector<NotebookFont::Glyph> back_glyphs(back_label.size());
        float text_height = 0, detail_width = 0, map_width = 0, page_width = 0, back_width = 0;
        for (auto candidate : nodes) {
            auto geo = memory.Read(candidate + PaneField::Geometry);
            if (!geo || !Pointer(*geo, TextField::Size))
                continue;
            auto kind = memory.Read(*geo + 4), font = memory.Read(*geo + TextField::Font);
            if (!kind || (*kind & 65535) != 3 || !font || !Pointer(*font, 0x14))
                continue;
            float pen = 0;
            bool valid = true;
            for (unsigned i = 0; i < detail_label.size(); ++i) {
                auto glyph = NotebookFont::Lookup(memory, *font, unsigned(detail_label[i]), pen);
                if (!glyph) {
                    valid = false;
                    break;
                }
                glyphs[i] = *glyph;
                pen += glyph->advance;
            }
            if (valid) {
                detail_width = pen;
                const auto lookup = [&](std::u32string_view label, auto& out, float& width) {
                    width = 0;
                    for (unsigned i = 0; i < label.size(); ++i) {
                        auto glyph = NotebookFont::Lookup(memory, *font, unsigned(label[i]), width);
                        if (!glyph)
                            return false;
                        out[i] = *glyph;
                        width += glyph->advance;
                    }
                    return true;
                };
                valid = (!show_map || lookup(map_label, map_glyphs, map_width)) &&
                        (!show_schedule || lookup(page_label, schedule_glyphs, page_width)) &&
                        lookup(back_label, back_glyphs, back_width);
            }
            if (valid) {
                text_node = candidate;
                text_geometry = *geo;
                text_height = std::bit_cast<float>(glyphs[0].words[9]);
                break;
            }
        }
        if (!text_node || text_height <= 0)
            return layout + 8;
        status = 2;
        // A scoped guest stack reservation is consumed only by the synchronous
        // native draw. No heap objects, texture resources or queue entries are
        // retained. Leave another scratch-sized region of mapped stack for native recursion.
        const U32 scratch = sp - ScratchSize;
        for (U32 at = scratch - ScratchSize; at < sp; at += 4)
            if (!memory.Read(at))
                return layout + 8;
        std::array<U32, ScratchSize / 4> words{};
        auto copy = [&](U32 dest, U32 source, U32 size) {
            for (U32 i = 0; i < size; i += 4) {
                auto v = memory.Read(source + i);
                if (!v)
                    return false;
                words[(dest + i) / 4] = *v;
            }
            return true;
        };
        auto put = [&](U32 offset, U32 value) { words[offset / 4] = value; };
        auto number = [&](U32 offset, float value) { put(offset, std::bit_cast<U32>(value)); };
        // Native text traversal draws the offset glyph using color slot -2,
        // then its face. The textbox uses a one-glyph-pixel offset and 90% black.
        const auto textbox_shadow = [&](U32 geo) {
            number(geo + 0x34, 1.f);
            number(geo + 0x38, 1.f);
            for (U32 channel = 0; channel < 4; ++channel)
                number(geo + 0x58 + 4 * channel, channel == 3 ? .9f : 0.f);
            put(geo + 0x118, (words[(geo + 0x118) / 4] & ~0xff00u) | 0x100u);
        };
        auto node = [&](U32 offset, U32 geo, float tx, float ty) {
            put(offset + PaneField::Children, 0);
            put(offset + PaneField::ChildCount, 0);
            put(offset + PaneField::ChildLayout, 0);
            put(offset + PaneField::ChildGroup, 0xffff);
            put(offset + PaneField::Geometry, geo);
            put(offset + PaneField::Flags, 15);
            // DD is the traversal group marker; DF is the computed native
            // drawing depth. Preserve DF and the world Z row from the source.
            put(offset + 0xdc, words[(offset + 0xdc) / 4] & ~0xff00u);
            for (U32 i = 0; i < 8; ++i)
                number(offset + PaneField::XX + i * 4, (i == 0 || i == 5) ? scale : 0.f);
            number(offset + PaneField::TranslateX, tx);
            number(offset + PaneField::TranslateY, ty);
            for (U32 i = 0; i < 6; ++i)
                number(offset + PaneField::UvTransform + i * 4, (i == 0 || i == 4) ? 1.f : 0.f);
            for (U32 i = 0; i < 4; ++i)
                number(offset + PaneField::Red + i * 4, i == 3 ? alpha : alpha * brightness);
        };

        constexpr U32 Children = PaneField::Size, Icon = 0x180, IconGeometry = 0x2c0, Text = 0x340,
                      TextGeometry = 0x480;
        if (!copy(0, layout + PaneField::RootOffset, PaneField::Size) ||
            !copy(Icon, pict, PaneField::Size) || !copy(IconGeometry, *geometry, RectField::Size) ||
            !copy(Text, text_node, PaneField::Size) ||
            !copy(TextGeometry, text_geometry, TextField::Size))
            return layout + 8;
        node(0, 0, 0, 0);
        put(PaneField::Children, scratch + Children);
        unsigned child_count = 0;
        const auto child = [&](U32 offset) { put(Children + 4 * child_count++, scratch + offset); };
        if (show_a) {
            child(Icon);
            child(Text);
        }
        // Render at 12 native pixels high, using the textbox font's own advances.
        const float font_scale = 12.f / text_height;
        // The editor's X origin is the left edge of English "Schedule details"
        // (116 units in the 18-high Latin font). Keep that reference on both
        // notebook pages, even for fonts with different advances or no Latin.
        constexpr float reference_width = 116.f * (12.f / 18.f);
        const auto icon_x = [&](float left, float group_scale) {
            return std::min(left + (reference_width + 4.f) * group_scale,
                            400.f - 16.f * icons * group_scale);
        };
        const auto text_x = [&](float width, float left, float group_scale) {
            return icon_x(left, group_scale) - (4.f + width * font_scale) * group_scale;
        };
        node(Icon, scratch + IconGeometry, icon_x(x, scale),
             228.f + (y - 20.f - 8.f * icons) * scale);
        number(Icon + PaneField::XX, scale * icons);
        number(Icon + PaneField::YY, scale * icons);
        put(IconGeometry + 0xc, 0x00010101);
        number(IconGeometry + RectField::X, 0);
        number(IconGeometry + RectField::Y, 0);
        number(IconGeometry + 0x1c, 0);
        number(IconGeometry + RectField::Width, 16);
        number(IconGeometry + RectField::Height, 16);
        number(IconGeometry + RectField::U, 112.f / 256);
        number(IconGeometry + RectField::V, 0);
        number(IconGeometry + RectField::UWidth, 1.f / 16);
        number(IconGeometry + RectField::VHeight, 1.f / 8);
        put(IconGeometry + 0x38, 0);
        for (U32 c = 0; c < 16; ++c)
            number(IconGeometry + 0x3c + c * 4, 1.f);
        node(Text, scratch + TextGeometry, text_x(detail_width, x, scale),
             228.f + (y - 26.f) * scale);
        number(Text + PaneField::XX, scale * font_scale);
        number(Text + PaneField::YY, scale * font_scale);
        // Native text renderer consumes these glyph records directly. Uniform
        // white (color index -1), existing font texture, no message ID changes.
        textbox_shadow(TextGeometry);
        put(TextGeometry + TextField::Glyphs, scratch + Glyphs);
        for (U32 off : {TextField::GlyphCount, TextField::MiddleCount, TextField::VisibleGlyphs})
            put(TextGeometry + off, detail_label.size());
        for (unsigned i = 0; i < detail_label.size(); ++i)
            for (unsigned j = 0; j < 15; ++j)
                put(Glyphs + i * TextField::GlyphBytes + j * 4, glyphs[i].words[j]);
        if (show_map) {
            constexpr U32 MapText = 0xb20, MapGeo = 0xc60;
            constexpr U32 MapIcon = 0x11a0, MapIconGeo = 0x12e0;
            const float left = mx, cy = 228.f + (my - 20.f) * ms;
            const auto text = [&](U32 at, U32 geo, U32 records, const auto& gs, float tx, float ty,
                                  float fs) {
                if (!copy(at, text_node, PaneField::Size) || !copy(geo, text_geometry, TextField::Size))
                    return false;
                node(at, scratch + geo, tx, ty);
                number(at + PaneField::XX, ms * fs);
                number(at + PaneField::YY, ms * fs);
                textbox_shadow(geo);
                put(geo + TextField::Glyphs, scratch + records);
                for (U32 off :
                     {TextField::GlyphCount, TextField::MiddleCount, TextField::VisibleGlyphs})
                    put(geo + off, gs.size());
                for (unsigned i = 0; i < gs.size(); ++i)
                    for (unsigned j = 0; j < 15; ++j)
                        put(records + i * TextField::GlyphBytes + j * 4, gs[i].words[j]);
                child(at);
                return true;
            };
            if (!text(MapText, MapGeo, map_records, map_glyphs, text_x(map_width, left, ms),
                      cy - 6.f * ms, font_scale))
                return layout + 8;
            // Clone the already prepared A geometry, changing only atlas cell:
            // native parts.ctxb X is x144,y0,16x16 (A is x112).
            for (U32 i = 0; i < PaneField::Size; i += 4)
                put(MapIcon + i, words[(Icon + i) / 4]);
            for (U32 i = 0; i < RectField::Size; i += 4)
                put(MapIconGeo + i, words[(IconGeometry + i) / 4]);
            node(MapIcon, scratch + MapIconGeo, icon_x(left, ms), cy - 8.f * icons * ms);
            number(MapIcon + PaneField::XX, ms * icons);
            number(MapIcon + PaneField::YY, ms * icons);
            number(MapIconGeo + RectField::U, 144.f / 256.f);
            child(MapIcon);
            // Event Notes sets this byte when the selected stage exposes its
            // native map button (in_btn_map_anim). Schedule uses X for alarms.
            if (!schedule && !EventMapButtonShown(memory, owner)) {
                for (U32 at : {MapText, MapIcon})
                    for (unsigned channel = 0; channel < 4; ++channel)
                        number(at + PaneField::Red + 4 * channel,
                               .5f * alpha * (channel == 3 ? 1.f : brightness));
            }
        }
        if (show_schedule) {
            constexpr U32 MapText = 0x1380, MapGeo = 0x14c0;
            constexpr U32 MapIcon = 0x1b40, MapIconGeo = 0x1c80;
            static_assert(MapIconGeo + RectField::Size <= Glyphs);
            const float ms = scale;
            const float left = x, cy = 228.f + (sy - 20.f) * ms;
            const auto text = [&](U32 at, U32 geo, U32 records, const auto& gs, float tx, float ty,
                                  float fs) {
                if (!copy(at, text_node, PaneField::Size) || !copy(geo, text_geometry, TextField::Size))
                    return false;
                node(at, scratch + geo, tx, ty);
                number(at + PaneField::XX, ms * fs);
                number(at + PaneField::YY, ms * fs);
                textbox_shadow(geo);
                put(geo + TextField::Glyphs, scratch + records);
                for (U32 off :
                     {TextField::GlyphCount, TextField::MiddleCount, TextField::VisibleGlyphs})
                    put(geo + off, gs.size());
                for (unsigned i = 0; i < gs.size(); ++i)
                    for (unsigned j = 0; j < 15; ++j)
                        put(records + i * TextField::GlyphBytes + j * 4, gs[i].words[j]);
                child(at);
                return true;
            };
            if (!text(MapText, MapGeo, page_records, schedule_glyphs, text_x(page_width, left, ms),
                      cy - 6.f * ms, font_scale))
                return layout + 8;
            // Clone the already prepared A geometry, changing only atlas cell:
            // native parts.ctxb Y is x160,y0,16x16 (A is x112).
            for (U32 i = 0; i < PaneField::Size; i += 4)
                put(MapIcon + i, words[(Icon + i) / 4]);
            for (U32 i = 0; i < RectField::Size; i += 4)
                put(MapIconGeo + i, words[(IconGeometry + i) / 4]);
            node(MapIcon, scratch + MapIconGeo, icon_x(left, ms), cy - 8.f * icons * ms);
            number(MapIcon + PaneField::XX, ms * icons);
            number(MapIcon + PaneField::YY, ms * icons);
            number(MapIconGeo + RectField::U, 160.f / 256.f); // Y: native View Schedule shortcut
            child(MapIcon);
        }

        // B occupies the former bottom row; the other rows move up one step.
        constexpr U32 BackText = 0x17e0, BackIcon = 0x1920, BackIconGeo = 0x1a60, BackGeo = 0x800;
        static_assert(0x14c0 + TextField::Size <= BackText && BackIconGeo + RectField::Size <= 0x1b40);
        if (!copy(BackText, text_node, PaneField::Size) ||
            !copy(BackGeo, text_geometry, TextField::Size))
            return layout + 8;
        const float back_center = 228.f + (y - 20.f) * scale + (y * scale - my * ms);
        node(BackText, scratch + BackGeo, text_x(back_width, x, scale), back_center - 6.f * scale);
        number(BackText + PaneField::XX, scale * font_scale);
        number(BackText + PaneField::YY, scale * font_scale);
        textbox_shadow(BackGeo);
        put(BackGeo + TextField::Glyphs, scratch + back_records);
        for (U32 off : {TextField::GlyphCount, TextField::MiddleCount, TextField::VisibleGlyphs})
            put(BackGeo + off, back_glyphs.size());
        for (unsigned i = 0; i < back_glyphs.size(); ++i)
            for (unsigned j = 0; j < 15; ++j)
                put(back_records + i * TextField::GlyphBytes + j * 4, back_glyphs[i].words[j]);
        for (U32 i = 0; i < PaneField::Size; i += 4)
            put(BackIcon + i, words[(Icon + i) / 4]);
        for (U32 i = 0; i < RectField::Size; i += 4)
            put(BackIconGeo + i, words[(IconGeometry + i) / 4]);
        node(BackIcon, scratch + BackIconGeo, icon_x(x, scale), back_center - 8.f * icons * scale);
        number(BackIcon + PaneField::XX, scale * icons);
        number(BackIcon + PaneField::YY, scale * icons);
        number(BackIconGeo + RectField::U, 128.f / 256.f);
        child(BackIcon);
        child(BackText);
        // Apply after cloning X/Y so only A and its label receive this factor.
        if (show_a &&
            (schedule ? ScheduleDetailsAvailable(memory, owner, layout)
                      : EventDetailsAvailable(memory, owner, layout)) == std::optional<bool>(false))
            for (U32 at : {Icon, Text})
                for (U32 i = 0; i < 4; ++i)
                    number(at + PaneField::Red + i * 4, alpha * .4f * (i == 3 ? 1.f : brightness));
        put(Children + 4 * child_count++, layout + 8);
        put(PaneField::ChildCount, child_count);
        auto& frame = frames.back();
        frame.sp = sp;
        frame.prompt_panes.assign(words.begin() + Children / 4,
                                  words.begin() + Children / 4 + child_count - 1);
        frame.writes.reserve(words.size());
        for (U32 i = 0; i < words.size(); ++i)
            frame.writes.push_back({scratch + i * 4, *memory.Read(scratch + i * 4), words[i]});
        for (auto w : frame.writes)
            memory.Write(w.address, w.after);
        status = 3;
        return scratch;
    }

    template <class Memory>
    U32 End(Memory& memory) {
        if (frames.empty())
            return 0;
        auto& frame = frames.back();
        const U32 sp = frame.sp;
        for (auto i = frame.writes.rbegin(); i != frame.writes.rend(); ++i)
            memory.Write(i->address, i->before);
        frames.pop_back();
        return sp;
    }
};
}
