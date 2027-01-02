// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/guest_addresses.h"
#include "mm3d/items_map_prompt.h"
#include "mm3d/hud_adjustments.h"
#include "mm3d/native_item_present.h"
#include "mm3d/stick_controls.h"
#include "mm3d/control_swap.h"
#include "mm3d/ui_layout.h"
#include "mm3d/widescreen.h"

namespace MM3D::MenuHelp {

using namespace NativeInventory;
inline constexpr std::array<const char*, 5> Labels{"Change tab", "Choose", "Return", "Equip to I",
                                                   "Equip to II"};

struct BottomVignette {
    bool enabled = true;
    float width = 100.f, height = 23.f, opacity = .49f;
};

struct Options {
    bool enabled = true;
    ButtonPose pose{280, 148, .8f};
    bool horizontal = false;
    float spacing = 6, button_gap = 4, button_scale = 1, text_scale = 1, opacity = 1;
    BottomVignette vignette;
};

inline std::atomic<bool> enabled{true};
inline AtomicButtonPose pose{280, 148, .8f};
inline std::atomic<bool> horizontal{false};
inline std::atomic<float> spacing{6}, button_gap{4}, button_scale{1}, text_scale{1};
inline std::atomic<bool> vignette_enabled{true};
inline std::atomic<float> vignette_width{100.f}, vignette_height{23.f}, vignette_opacity{.49f};

inline void ApplyVignette(const BottomVignette& v) {
    vignette_enabled = v.enabled;
    vignette_width = v.width;
    vignette_height = v.height;
    vignette_opacity = v.opacity;
}

inline void Apply(const Options& o) {
    ApplyVignette(o.vignette);
    enabled = o.enabled;
    pose.x = o.pose.x;
    pose.y = o.pose.y;
    pose.scale = o.pose.scale;
    ItemsMapPrompt::opacity = o.opacity;
    horizontal = o.horizontal;
    spacing = o.spacing;
    button_gap = o.button_gap;
    button_scale = o.button_scale;
    text_scale = o.text_scale;
}

// Match Gear's native A handler (0x5a58f4): slot 4 and the saved-picture
// flag. Owning the box alone does not make an empty photo viewer selectable.
template <class Memory>
bool GearChooseAvailable(Memory& memory, U32 layout) {
    const auto page = memory.Read(GuestAddress::GearPagePointer);
    if (!page || !Pointer(*page, 0x198) || memory.Read(*page) != 0x63a270 ||
        memory.Read(*page + 0x14) != layout ||
        memory.Read(GuestAddress::CurrentPagePointer) != *page)
        return false;
    const auto state = memory.Read(*page + 0x194), flags = memory.Read(GuestAddress::QuestFlags);
    return state && (*state & 0xffff) == 0x0402 && flags && (*flags & 0x02000000u);
}

struct Hook {
    ItemsMapPrompt::Hook source;
    NotebookPrompt::Hook scratch;

    // Prepend the fade to the first brown background draw, below the panel artwork.
    template <class Memory>
    U32 VignetteRoot(Memory& memory, const NativeInventory::Hook& inventory, U32 sp, U32 content,
                     bool after_world = false) {
        const U32 owner = inventory.gear ? inventory.gear_page : inventory.inventory_owner;
        if (!owner || memory.Read(GuestAddress::CurrentPagePointer) != owner ||
            !inventory.CurrentPanel(memory) ||
            !(inventory.gear ? GearMenu::enabled.load() : NativeInventory::enabled.load()) ||
            !enabled || HudAdjustments::hide_menu_prompts || !vignette_enabled)
            return content;
        const float w =
            (Widescreen::Active() ? 240 * Widescreen::Aspect : 400.f) * vignette_width.load() / 100;
        const float h = vignette_height.load(), alpha = vignette_opacity.load();
        const U32 group = scratch.Child(memory, inventory.panel + 8, "all");
        const float visibility =
            std::bit_cast<float>(memory.Read(group + PaneField::Alpha).value_or(0));
        if (!(w > 0 && w <= 428 && h > 0 && h <= 240 && alpha > 0 && alpha <= 1 && visibility > 0 &&
              visibility <= 1))
            return content;
        const U32 texture = inventory.ShadowRampTexture(memory);
        const U32 all = scratch.Child(memory, inventory.background + 8, "all");
        const U32 plate = scratch.Child(memory, all, "common_bottom_bg_pane0");
        const U32 geo = memory.Read(plate + PaneField::Geometry).value_or(0);
        if (!texture || !plate || !Pointer(geo, RectField::Size) ||
            (memory.Read(geo + 4).value_or(0) & 65535) != 6)
            return content;
        constexpr U32 Size = 0x380, Node = 0x150, Rect = Node + PaneField::Size;
        if (sp < 0x102000 || (sp & 7))
            return content;
        const U32 base = sp - Size;
        std::array<U32, Size / 4> words{};
        const auto copy = [&](U32 at, U32 src, U32 bytes) {
            for (U32 i = 0; i < bytes; i += 4) {
                auto word = memory.Read(src + i);
                if (!word)
                    return false;
                words[(at + i) / 4] = *word;
            }
            return true;
        };
        if (!copy(0, content, PaneField::Size) || !copy(Node, plate, PaneField::Size) ||
            !copy(Rect, geo, RectField::Size))
            return content;
        const auto put = [&](U32 at, U32 value) { words[at / 4] = value; };
        const auto f = [&](U32 at, float value) { put(at, std::bit_cast<U32>(value)); };
        put(PaneField::Children, base + PaneField::Size);
        put(PaneField::ChildCount, 2);
        put(PaneField::ChildLayout, 0);
        put(PaneField::ChildGroup, 0xffff);
        put(PaneField::Geometry, 0);
        put(PaneField::Size, after_world ? base + Node : content);
        put(0x144, after_world ? content : base + Node);
        put(Node + PaneField::Children, 0);
        put(Node + PaneField::ChildCount, 0);
        put(Node + PaneField::ChildLayout, 0);
        put(Node + PaneField::ChildGroup, 0xffff);
        put(Node + PaneField::Geometry, base + Rect);
        put(Node + PaneField::Flags, 15);
        put(Node + 0xdc, words[(Node + 0xdc) / 4] & ~0xff00u);
        for (unsigned i = 0; i < 3; ++i)
            f(Node + PaneField::Red + 4 * i, 0);
        f(Node + PaneField::Alpha, visibility * alpha);
        put(Rect + 0xc, 0x10101);
        put(Rect + 0x10, texture);
        put(Rect + 0x38, 0);
        for (unsigned i = 0; i < 8; ++i)
            f(Node + PaneField::XX + 4 * i, 0);
        f(Node + PaneField::XY, -w / 240);
        f(Node + PaneField::TranslateX, 200 + w / 2);
        f(Node + PaneField::YX, h / 16);
        f(Node + PaneField::TranslateY, 240 - h);
        constexpr std::array<float, 9> geometry{0, 0, 0, 16, 240, .0625f, .96875f, -.0625f, 0};
        for (unsigned i = 0; i < geometry.size(); ++i)
            f(Rect + RectField::X + 4 * i, geometry[i]);
        for (unsigned i = 0; i < 16; ++i)
            f(Rect + 0x3c + 4 * i, 1);
        auto& frame = scratch.frames.back();
        for (U32 at = 0; at < Size; at += 4) {
            const auto original = memory.Read(base + at);
            if (!original) {
                frame.writes.clear();
                return content;
            }
            if (*original != words[at / 4])
                frame.writes.push_back({base + at, *original, words[at / 4]});
        }
        for (auto w : frame.writes)
            memory.Write(w.address, w.after);
        frame.sp = sp;
        return base;
    }

    template <class Memory>
    U32 Root(Memory& memory, NativeInventory::Hook& inventory, U32 layout, U32 sp, U32 content,
             NativeItemPresent::Hook* present = nullptr) {
        scratch.frames.emplace_back();
        auto& frame = scratch.frames.back();
        if (!present && inventory.routed_background && layout == inventory.routed_background &&
            inventory.pass == inventory.background_pass && inventory.background_draw == 1)
            return VignetteRoot(memory, inventory, sp, content);
        if (!present && !inventory.routed_background && inventory.pass == 0 &&
            layout == memory.Read(0x6b7ba0) && LayoutNamed(memory, layout, "UpCommonBG"))
            return VignetteRoot(memory, inventory, sp, content, true);
        const bool gear = LayoutNamed(memory, layout, "MenuCollect");
        if (present) {
            if (!present->Enabled() || present->pass != 3 || layout != present->panel ||
                !NativeItemPresent::PresentLayout(memory, layout) ||
                std::find(present->routed.begin(), present->routed.end(), layout) ==
                    present->routed.end())
                return content;
        } else {
            if (HudAdjustments::hide_menu_prompts || !enabled ||
                !(gear ? GearMenu::enabled.load() : NativeInventory::enabled.load()) ||
                inventory.pass != 3 || layout != inventory.panel ||
                !(gear || LayoutNamed(memory, layout, "MenuItem") ||
                  LayoutNamed(memory, layout, "MenuMask")) ||
                std::find(inventory.routed.begin(), inventory.routed.end(), layout) ==
                    inventory.routed.end())
                return content;
        }
        auto& prompt = source.prompt;
        prompt.icon = prompt.text = 0;
        prompt.texture = prompt.Parts(memory);
        const bool clicks = StickControls::enabled.load();
        std::string alphabet = present ? "ChooseCancel" : "Change tabChooseReturnEquip to II+/";
        for (const auto label : Labels)
            alphabet += PromptText::Get(memory, label);
        alphabet += PromptText::Get(memory, "Cancel");
        source.Templates(memory, inventory, layout, alphabet);
        if (!prompt.text && source.description_panel == layout &&
            LayoutNamed(memory, source.description, "MessageWindow"))
            source.Templates(memory, inventory, source.description, alphabet);
        if (!prompt.icon || !prompt.text || !prompt.texture)
            return content;
        auto all = scratch.Child(memory, layout + 8, "all");
        auto alpha = memory.Read((all ? all : layout + 8) + PaneField::Alpha);
        auto ig = memory.Read(prompt.icon + PaneField::Geometry),
             tg = memory.Read(prompt.text + PaneField::Geometry);
        if (!alpha || !ig || !tg)
            return content;
        auto font = memory.Read(*tg + TextField::Font);
        if (!font)
            return content;
        const auto& group = present ? (present->mask_menu ? NativeItemPresent::mask_help_pose
                                                          : NativeItemPresent::help_pose)
                                    : pose;
        // Available pause actions follow the menu fade at full strength. Giving
        // an item uses its separate Choose/Cancel legend and shared prompt opacity.
        const float native_alpha = std::bit_cast<float>(*alpha);
        const float a = present ? native_alpha * ItemsMapPrompt::Opacity()
                                : inventory.closing_prompt_opacity.value_or(native_alpha);
        const float scale = group.scale.load(),
                    x = group.x.load() + (present ? present->transition_x : 0), y = group.y.load();
        if (!std::isfinite(a) || a <= 0 || a > 1 || !std::isfinite(scale) || scale <= 0 ||
            !std::isfinite(x) || !std::isfinite(y))
            return content;
        const bool across = !present && horizontal.load();
        float gap = present ? (present->mask_menu ? NativeItemPresent::mask_help_spacing.load()
                                                  : NativeItemPresent::help_spacing.load())
                            : spacing.load(),
              inner = present ? 4 : button_gap.load(), bs = present ? 1 : button_scale.load(),
              ts = present ? 1 : text_scale.load();
        if (!std::isfinite(gap) || !std::isfinite(inner) || !std::isfinite(bs) || bs <= 0 ||
            !std::isfinite(ts) || ts <= 0)
            return content;
        const float row_height = std::max(16 * bs, 12 * ts);
        constexpr U32 Size = 0x8000;
        if (sp < 0x110000 || (sp & 7))
            return content;
        const U32 base = sp - Size;
        for (U32 at = base; at < sp; at += 4)
            if (!memory.Read(at))
                return content;
        std::vector<U32> words(Size / 4);
        const auto put = [&](U32 at, U32 v) { words[at / 4] = v; };
        const auto f = [&](U32 at, float v) { put(at, std::bit_cast<U32>(v)); };
        const auto copy = [&](U32 at, U32 from, U32 size) {
            for (U32 j = 0; j < size; j += 4) {
                auto v = memory.Read(from + j);
                if (!v)
                    return false;
                put(at + j, *v);
            }
            return true;
        };
        if (!copy(0, content, PaneField::Size))
            return content;
        put(PaneField::Children, base + PaneField::Size);
        put(PaneField::ChildLayout, 0);
        put(PaneField::ChildGroup, 0xffff);
        put(PaneField::Geometry, 0);
        unsigned children = 0;
        U32 next = 0x200;
        float row_alpha = a;
        const auto node = [&](U32 at, U32 geo, float px, float py, float s, bool shadow) {
            put(at + PaneField::Children, 0);
            put(at + PaneField::ChildCount, 0);
            put(at + PaneField::ChildLayout, 0);
            put(at + PaneField::ChildGroup, 0xffff);
            put(at + PaneField::Geometry, base + geo);
            put(at + PaneField::Flags, 15);
            put(at + 0xdc, words[(at + 0xdc) / 4] & ~0xff00u);
            for (unsigned j = 0; j < 8; ++j)
                f(at + PaneField::XX + j * 4, (j == 0 || j == 5) ? s : 0);
            f(at + PaneField::TranslateX, px);
            f(at + PaneField::TranslateY, py);
            for (unsigned j = 0; j < 6; ++j)
                f(at + PaneField::UvTransform + j * 4, (j == 0 || j == 4) ? 1 : 0);
            for (unsigned j = 0; j < 3; ++j)
                f(at + PaneField::Red + j * 4, shadow ? 0 : 1);
            f(at + PaneField::Alpha, row_alpha * (shadow ? .8f : 1.f));
            put(PaneField::Size + 4 * children++, base + at);
        };
        const bool gear_choose = gear && GearChooseAvailable(memory, layout);
        float cursor_x = across ? 0.f : x, cursor_y = y;
        std::array<unsigned, 6> row_starts{};
        for (unsigned row = 0; row < (present ? 2u : 5u); ++row) {
            row_starts[row] = children;
            // Only the selectable pictograph has a Gear Choose action.
            row_alpha = a * ((gear && ((row == 1 && !gear_choose) || row >= 3)) ? .5f : 1.f);
            const float s = scale, py = cursor_y;
            float px = cursor_x;
            const auto icon = [&](unsigned u, unsigned v = 0) -> bool {
                const U32 at = next;
                next += 0x380;
                if (next > Size)
                    return false;
                for (unsigned shadow = 0; shadow < 2; ++shadow) {
                    const U32 n = at + shadow * 0x1c0, g = n + PaneField::Size;
                    if (!copy(n, prompt.icon, PaneField::Size) || !copy(g, *ig, RectField::Size))
                        return false;
                    node(n, g, px + shadow * s * bs,
                         py + (row_height - 16 * bs) * s / 2 + shadow * s * bs, s * bs, shadow);
                    put(g + 4, (words[(g + 4) / 4] & 0xffff0000u) | 6);
                    put(g + 0xc, 0x10101);
                    put(g + 0x10, prompt.texture);
                    for (U32 off : {0x14u, 0x18u, 0x1cu})
                        f(g + off, 0);
                    f(g + 0x20, 16);
                    f(g + 0x24, 16);
                    f(g + 0x28, float(u) / 256);
                    f(g + 0x2c, float(v) / 128);
                    f(g + 0x30, 16.f / 256);
                    f(g + 0x34, 16.f / 128);
                    put(g + 0x38, 0);
                    for (unsigned j = 0; j < 16; ++j)
                        f(g + 0x3c + j * 4, 1);
                }
                px += (16 * bs + inner) * s;
                return true;
            };
            const auto text = [&](std::string_view label) -> bool {
                std::vector<NotebookFont::Glyph> glyphs;
                float pen = 0, height = 0;
                for (char32_t c : PromptText::Codes(PromptText::Get(memory, label))) {
                    auto g = NotebookFont::Lookup(memory, *font, c, pen);
                    if (!g)
                        return false;
                    glyphs.push_back(*g);
                    pen += g->advance;
                    height = std::bit_cast<float>(g->words[9]);
                }
                if (height <= 0 || !std::isfinite(height) || glyphs.size() > 24)
                    return false;
                const float fs = 12 * ts / height;
                const U32 at = next;
                next += 0xb00;
                if (next > Size)
                    return false;
                const U32 records = at + 0x900;
                // Glyph records follow the two0x450-byte pane+geometry copies.
                // Reserve a larger tail for labels up to24 glyphs.
                next = std::max(next, records + U32(glyphs.size()) * TextField::GlyphBytes);
                next = (next + 7) & ~7u;
                if (next > Size)
                    return false;
                for (unsigned j = 0; j < glyphs.size(); ++j)
                    for (unsigned k = 0; k < 15; ++k)
                        put(records + j * TextField::GlyphBytes + k * 4, glyphs[j].words[k]);
                for (unsigned shadow = 0; shadow < 2; ++shadow) {
                    const U32 n = at + shadow * 0x450, g = n + PaneField::Size;
                    if (!copy(n, prompt.text, PaneField::Size) || !copy(g, *tg, TextField::Size))
                        return false;
                    node(n, g, px + shadow * s * ts,
                         py + (row_height - 12 * ts) * s / 2 + shadow * s * ts, s * fs, shadow);
                    f(g + 0x34, 0);
                    f(g + 0x38, 0);
                    put(g + 0x118, words[(g + 0x118) / 4] & ~0xff00u);
                    put(g + TextField::Glyphs, base + records);
                    for (U32 off :
                         {TextField::GlyphCount, TextField::MiddleCount, TextField::VisibleGlyphs})
                        put(g + off, glyphs.size());
                }
                px += (pen * fs + inner) * s;
                return true;
            };
            if (present) {
                if (!icon(row == 0 ? 112 : 128))
                    return content;
            } else if (row == 0) {
                if (!icon(176) || !text("/") || !icon(192))
                    return content;
            } else if (row < 3) {
                if (!icon(row == 1 ? 112 : 128))
                    return content;
            } else if (clicks) {
                if (!icon(row == 3 ? 176 : 192, 80))
                    return content;
            } else if (!icon(192, 80) || !text("+") || !icon(row == 3 ? 144 : 160))
                return content;
            if (!text(present ? (row == 0 ? "Choose" : "Cancel") : Labels[row]))
                return content;
            if (across)
                cursor_x = px + (gap - inner) * s;
            else
                cursor_y += (row_height + gap) * s;
        }
        if (across) {
            const float half_screen = Widescreen::Active() ? 120.f * Widescreen::Aspect : 200.f;
            const float right = 200.f + half_screen;
            float left = 200.f - half_screen;
            // Center against the panel at rest throughout the pause transition.
            if (gear || NativeInventory::background_enabled.load()) {
                const auto& panel = NativeInventory::background_pose;
                const float panel_right =
                    panel.x.load() + 320.f * std::max(panel.scale.load(), .0001f);
                if (std::isfinite(panel_right))
                    left = std::max(left, panel_right);
            }
            if (left >= right)
                return content;

            // The pen ends one inter-action gap beyond the last label. Include its
            // shadow, then spend spacing before shrinking the entire legend to fit.
            const float span = cursor_x - gap * scale + ts * scale;
            const float margin = std::min(4.f, (right - left) * .05f);
            const float available = right - left - 2 * margin;
            const float min_gap = std::clamp(inner, 0.f, std::max(0.f, gap));
            const float trim =
                std::clamp((span - available) / 4, 0.f, std::max(0.f, (gap - min_gap) * scale));
            const float tight_span = span - 4 * trim;
            if (!(tight_span > 0))
                return content;
            const float fit = std::min(1.f, available / tight_span);
            const float start = left + margin + (available - tight_span * fit) / 2;
            row_starts.back() = children;
            for (unsigned row = 0; row < 5; ++row)
                for (unsigned i = row_starts[row]; i < row_starts[row + 1]; ++i) {
                    const U32 at = words[PaneField::Size / 4 + i] - base;
                    const auto value = [&](U32 offset) {
                        return std::bit_cast<float>(words[(at + offset) / 4]);
                    };
                    f(at + PaneField::TranslateX,
                      start + (value(PaneField::TranslateX) - row * trim) * fit);
                    f(at + PaneField::TranslateY, y + (value(PaneField::TranslateY) - y) * fit);
                    f(at + PaneField::XX, value(PaneField::XX) * fit);
                    f(at + PaneField::YY, value(PaneField::YY) * fit);
                }
        }
        frame.prompt_panes.assign(words.begin() + PaneField::Size / 4,
                                  words.begin() + PaneField::Size / 4 + children);
        put(PaneField::Size + 4 * children++, content);
        if (present) {
            // The last child draws behind the native panel and both prompt rows.
            const U32 texture = prompt.Parts(memory, 6);
            const U32 corner = next, geo = corner + PaneField::Size;
            if (texture && geo + RectField::Size <= Size &&
                copy(corner, prompt.icon, PaneField::Size) && copy(geo, *ig, RectField::Size)) {
                const float left = Widescreen::Active() ? 200.f - 120.f * Widescreen::Aspect : 0.f;
                node(corner, geo, left + present->transition_x, 240.f - OcarinaVignette::Height,
                     1.f, false);
                put(geo + 4, (words[(geo + 4) / 4] & 0xffff0000u) | 6);
                OcarinaVignette::SetGeometry(geo, texture, OcarinaVignette::LeftUV, put, f);
            }
        }
        put(PaneField::ChildCount, children);
        for (U32 i = 0; i < words.size(); ++i)
            frame.writes.push_back({base + 4 * i, *memory.Read(base + 4 * i), words[i]});
        for (auto w : frame.writes)
            memory.Write(w.address, w.after);
        frame.sp = sp;
        return base;
    }
};
}
