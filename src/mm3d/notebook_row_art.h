// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/notebook_prompt.h"
#include "mm3d/ui_layout.h"

namespace MM3D::NotebookRows {

using namespace NativeInventory;
inline std::atomic<bool> hide_event_colors{false};
inline std::atomic<bool> extend_last_event_color{false};
inline std::atomic<bool> fade_last_event_color{false};
inline std::atomic<float> event_fade_rows{.5f};
inline constexpr char EventColorPane[] = "category_color_sheet_pane";

// QuestPlate and the two CursorQuestPlate left caps use cells of a 512-wide
// atlas. Sample the first column at its center, preserving the right endpoint
// where each cursor cap meets its middle strip.
template <class Memory>
bool InsetEventLeftEdge(Memory& memory, U32 name, U32& u, U32& du) {
    const float start = std::bit_cast<float>(u), width = std::bit_cast<float>(du);
    const bool face =
        start == 0 &&
        ((width == 316.f / 512 && DialogueScale::Name(memory, name, "quest_plate_def_pane")) ||
         (width == 344.f / 512 && DialogueScale::Name(memory, name, "quest_plate_sel_pane")));
    const bool cursor = start == 448.f / 512 && width == 32.f / 512 &&
                        (DialogueScale::Name(memory, name, "cursor_quest_pane00") ||
                         DialogueScale::Name(memory, name, "cursor_quest_anim00_pane00"));
    if (!face && !cursor)
        return false;
    u = std::bit_cast<U32>(start + .5f / 512);
    du = std::bit_cast<U32>(width - .5f / 512);
    return true;
}

struct EventCell {
    float center, height;

    // Resolve both ends on the native screen pixel grid after list scaling
    // and scrolling. The shared boundary belongs to exactly one sprite.
    std::array<U32, 2> SheetPose() const {
        const auto edge = [](float y) { return std::floor(y + .5001f); };
        const float top = edge(center - height * .5f), bottom = edge(center + height * .5f);
        return {std::bit_cast<U32>((bottom - top) / 38.f),
                std::bit_cast<U32>((top + bottom) * .5f)};
    }
};

// Work in final top-screen coordinates. Anchor the sheet's top edge and
// change its own transform, since the sprite geometry can be shared by rows.
inline constexpr float BottomGapPixels = 3.f;

inline void ExtendSheet(U32 local_y, U32 height, U32& scale_y, U32& translate_y,
                        float max_gap = std::numeric_limits<float>::infinity()) {
    const float y = std::bit_cast<float>(local_y), h = std::bit_cast<float>(height);
    const float scale = std::bit_cast<float>(scale_y), ty = std::bit_cast<float>(translate_y);
    const float top = ty + scale * y, bottom = top + scale * h;
    if (!std::isfinite(top) || !std::isfinite(bottom) || h <= 0 || scale <= 0 || bottom >= 240.f ||
        240.f - bottom > max_gap)
        return;
    const float extended = (240.f - top) / h;
    scale_y = std::bit_cast<U32>(extended);
    translate_y = std::bit_cast<U32>(top - y * extended);
}

// A tenth logical entry has no persistent native anchor. Keep the output of
// the game's localized row binder, including its resolved glyphs and portrait.
// All texture and font resources still belong to the live notebook.
struct RowArt {
    std::vector<U32> words;
    std::vector<U32> panes, pointers;
    unsigned nodes = 0;
    std::optional<U32> color_pane;

    template <class Memory>
    bool Copy(Memory& memory, U32 source, U32 bytes) {
        if (!Pointer(source, bytes) || words.size() * 4 + bytes > 0x4800)
            return false;
        for (U32 i = 0; i < bytes; i += 4) {
            auto value = memory.Read(source + i);
            if (!value)
                return false;
            words.push_back(*value);
        }
        return true;
    }

    void Relative(U32 offset, U32 value) {
        words[offset / 4] = value;
        pointers.push_back(offset);
    }

    template <class Memory>
    bool CaptureNode(Memory& memory, U32 node) {
        if (++nodes > 96 || !Pointer(node, PaneField::Size))
            return false;
        const auto flags = memory.Read(node + PaneField::Flags),
                   alpha = memory.Read(node + PaneField::Alpha);
        if (!flags || !alpha)
            return false;
        if (!(*flags & 1) || !*alpha)
            return true;
        auto geometry = memory.Read(node + PaneField::Geometry);
        if (!geometry)
            return false;
        const U32 type = *geometry ? (memory.Read(*geometry + 4).value_or(0) & 0xffff) : 0;
        if (type >= 3) {
            const U32 start = U32(words.size() * 4);
            if (type > 7)
                return false;
            if (!Copy(memory, node, PaneField::Size) ||
                !Copy(memory, *geometry, type == 3 ? TextField::Size : RectField::Size))
                return false;
            panes.push_back(start);
            if (type == 4 && Named(memory, node, EventColorPane))
                color_pane = start;
            words[(start + PaneField::Children) / 4] = words[(start + PaneField::ChildCount) / 4] =
                words[(start + PaneField::ChildLayout) / 4] = 0;
            words[(start + PaneField::ChildGroup) / 4] = 0xffff;
            Relative(start + PaneField::Geometry, start + PaneField::Size);
            if (type == 3) {
                const U32 records = words[(start + PaneField::Size + TextField::Glyphs) / 4];
                const U32 count =
                    std::min(words[(start + PaneField::Size + TextField::GlyphCount) / 4],
                             words[(start + PaneField::Size + TextField::VisibleGlyphs) / 4]);
                if (count > 96)
                    return false;
                Relative(start + PaneField::Size + TextField::Glyphs, U32(words.size() * 4));
                for (auto off :
                     {TextField::GlyphCount, TextField::MiddleCount, TextField::VisibleGlyphs})
                    words[(start + PaneField::Size + off) / 4] = count;
                if (count && !Copy(memory, records, count * TextField::GlyphBytes))
                    return false;
            }
        }
        auto attachment = memory.Read(node + PaneField::ChildLayout),
             group = memory.Read(node + PaneField::ChildGroup);
        if (!attachment || !group)
            return false;
        if (*attachment)
            return CaptureNode(memory, *attachment + 8);
        if ((*group & 65535) != 65535) {
            auto owner = memory.Read(node + 4).value_or(0);
            auto table = memory.Read(owner + 0x144).value_or(0);
            const U32 index = *group & 65535;
            if (index >= memory.Read(owner + 0x148).value_or(0))
                return false;
            auto target = memory.Read(table + 4 * index);
            return target && (!*target || CaptureNode(memory, *target + 4));
        }
        auto list = memory.Read(node + PaneField::Children),
             count = memory.Read(node + PaneField::ChildCount);
        if (!list || !count || *count > 64)
            return false;
        for (unsigned i = 0; i < *count; ++i) {
            auto child = memory.Read(*list + 4 * i);
            if (!child || (*child && !CaptureNode(memory, *child)))
                return false;
        }
        return true;
    }

    template <class Memory>
    void Capture(Memory& memory, U32 layout) {
        *this = {};
        if (!layout || !CaptureNode(memory, layout + 8) || panes.empty())
            words.clear();
    }

    template <class Memory>
    U32 Draw(Memory& memory, NotebookPrompt::Hook::Frame& frame, U32 content, U32 stack_pointer,
             float x, float y, float sx, float sy, float opacity, bool extend_color = false,
             U32* drawn_color = nullptr, std::optional<EventCell> cell = {},
             float card_visibility = 1.f, bool bottom_row = false) const {
        if (words.empty() || !std::isfinite(x + y + sx + sy + opacity) || opacity <= 0)
            return content;
        const U32 data = (PaneField::Size + 4 * (1 + U32(panes.size())) + 7) & ~7u;
        const U32 size = (data + 4 * U32(words.size()) + 7) & ~7u;
        if (stack_pointer < 0x100000 + 2 * size || (stack_pointer & 7))
            return content;
        const U32 base = stack_pointer - size;
        std::vector<U32> image(size / 4);
        for (U32 i = 0; i < PaneField::Size; i += 4) {
            auto v = memory.Read(content + i);
            if (!v)
                return content;
            image[i / 4] = *v;
        }
        image[PaneField::Children / 4] = base + PaneField::Size;
        image[PaneField::ChildCount / 4] = U32(panes.size() + 1);
        image[PaneField::ChildLayout / 4] = image[PaneField::Geometry / 4] = 0;
        image[PaneField::ChildGroup / 4] = 0xffff;
        image[PaneField::Size / 4] = content;
        std::copy(words.begin(), words.end(), image.begin() + data / 4);
        if (hide_event_colors && color_pane)
            image[(data + *color_pane + PaneField::Flags) / 4] &= ~1u;
        for (auto pointer : pointers)
            image[(data + pointer) / 4] += base + data;
        for (size_t i = 0; i < panes.size(); ++i) {
            U32 offset = data + panes[i];
            image[0x144 / 4 + i] = base + offset;
            auto apply = [&](U32 off, float scale, float shift) {
                U32& v = image[(offset + off) / 4];
                v = std::bit_cast<U32>(std::bit_cast<float>(v) * scale + shift);
            };
            for (unsigned j = 0; j < 4; ++j) {
                apply(PaneField::XX + 4 * j, sx, j == 3 ? x : 0);
                apply(PaneField::YX + 4 * j, sy, j == 3 ? y : 0);
            }

            // During list scrolling the artwork fades at the window edge, but
            // the category sheet keeps its own native tint and opacity.
            apply(PaneField::Alpha, opacity * (color_pane == panes[i] ? 1.f : card_visibility), 0);
            const U32 geometry = offset + PaneField::Size;
            if (HudSampling::active != HudSampling::Mode::Nearest &&
                (image[(geometry + 4) / 4] & 0xffff) == 6)
                InsetEventLeftEdge(memory, image[(offset + PaneField::Name) / 4],
                                   image[(geometry + 0x28) / 4], image[(geometry + 0x30) / 4]);
            if (cell && color_pane == panes[i]) {
                const auto pose = cell->SheetPose();
                image[(offset + PaneField::YY) / 4] = pose[0];
                image[(offset + PaneField::TranslateY) / 4] = pose[1];
            }
            if ((extend_color || bottom_row) && color_pane == panes[i]) {
                ExtendSheet(
                    image[(geometry + RectField::Y) / 4], image[(geometry + RectField::Height) / 4],
                    image[(offset + PaneField::YY) / 4], image[(offset + PaneField::TranslateY) / 4],
                    extend_color ? std::numeric_limits<float>::infinity() : BottomGapPixels);
            }
        }

        // Leave mapped headroom for native draw recursion.
        if (!memory.Read(base - 0x1000))
            return content;
        const auto first_write = frame.writes.size();
        for (unsigned i = 0; i < image.size(); ++i) {
            auto old = memory.Read(base + 4 * i);
            if (!old) {
                frame.writes.resize(first_write);
                return content;
            }
            frame.writes.push_back({base + 4 * i, *old, image[i]});
        }
        for (auto i = first_write; i < frame.writes.size(); ++i)
            memory.Write(frame.writes[i].address, frame.writes[i].after);
        if (!frame.sp)
            frame.sp = stack_pointer;
        if (drawn_color && color_pane)
            *drawn_color = base + data + *color_pane;
        return base;
    }
};

template <class Memory>
U32 DrawFade(Memory& memory, NotebookPrompt::Hook::Frame& frame, U32 content, U32 stack_pointer,
             U32 pane) {
    const float length = event_fade_rows.load();
    if (!pane || !(length > 0))
        return content;
    RowArt strip;
    if (!strip.CaptureNode(memory, pane) || strip.color_pane != 0u || strip.panes.size() != 1)
        return content;
    // Attach the gradient to the original sheet for this draw. Native
    // ancestors select pixel snapping, so drawing a detached copy at the
    // list root can move both edges even with identical world matrices.
    if (memory.Read(pane + PaneField::ChildCount) != 0u ||
        memory.Read(pane + PaneField::ChildLayout) != 0u ||
        (memory.Read(pane + PaneField::ChildGroup).value_or(0) & 65535) != 65535)
        return content;
    const auto original = strip.words;
    const auto* solid = original.data() + PaneField::Size / 4;
    auto* fade = strip.words.data() + PaneField::Size / 4;
    const auto scalar = [](U32 v) { return std::bit_cast<float>(v); };
    const auto bits = [](float v) { return std::bit_cast<U32>(v); };
    const float y = scalar(solid[0x18 / 4]), h = scalar(solid[0x24 / 4]);
    const float sy = scalar(strip.words[PaneField::YY / 4]),
                ty = scalar(strip.words[PaneField::TranslateY / 4]);
    const float bottom = ty + sy * (y + h);
    if (!(sy > 0 && h > 0 && bottom < 240.f) || !std::isfinite(bottom))
        return content;
    fade[0x18 / 4] = bits(y + h);
    fade[0x24 / 4] = bits(std::min(h * length, (240.f - bottom) / sy));
    const U32 flags = solid[0xc / 4];
    fade[0xc / 4] = flags & ~0xffff00u;
    for (unsigned i = 0; i < 16; ++i) {
        const unsigned channel = i % 4;
        // Continue the bottom two vertex colors into the fade.
        const U32 color = (flags & 0xff0000)
                              ? (channel == 3 ? solid[0x48 / 4] : bits(1.f))
                              : solid[0x3c / 4 + ((flags & 0xff00) ? channel : 8 + i % 8)];
        fade[0x3c / 4 + i] = (i == 11 || i == 15) ? 0 : color;
    }
    const U32 root =
        strip.Draw(memory, frame, content, frame.sp ? content : stack_pointer, 0, 0, 1, 1, 1);
    if (root != content) {
        const U32 list = *memory.Read(root + PaneField::Children);
        const auto set = [&](U32 at, U32 value) {
            frame.writes.push_back({at, *memory.Read(at), value});
            memory.Write(at, value);
        };
        set(root + PaneField::ChildCount, 1); // The wrapper reserves scratch stack space.
        set(root + 0xdc, *memory.Read(root + 0xdc) & ~0xff00u);
        set(pane + PaneField::Children, list + 4);
        set(pane + PaneField::ChildCount, 1);
    }
    return root;
}
}
