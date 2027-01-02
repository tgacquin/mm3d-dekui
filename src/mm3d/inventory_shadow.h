// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/notebook_prompt.h"
#include "mm3d/native_item_present.h"
#include "mm3d/submenu_header.h"
#include "mm3d/ui_layout.h"

namespace MM3D::InventoryShadow {

using namespace NativeInventory;

struct Hook {
    NotebookPrompt::Hook scratch, pause_scratch;

    // Draw the panel and card shadows together using the native menu_top_parts00
    // alpha ramp. The two halves of a single plate have no shadow at their join.
    template <class Memory>
    U32 PauseRoot(Memory& memory, const NativeInventory::Hook& inv, U32 layout, U32 sp, U32 content,
                  const std::array<U32, 3>& cards) {
        pause_scratch.frames.emplace_back();
        const U32 root = layout + PaneField::RootOffset;
        const bool gear = inv.gear;
        if (!inv.routed_background || inv.routed_background != inv.background ||
            !(gear ? GearMenu::enabled.load() : enabled.load()) || inv.pass != 3 ||
            layout != inv.panel || !inv.CurrentPanel(memory) ||
            std::find(inv.routed.begin(), inv.routed.end(), layout) == inv.routed.end())
            return content;
        const U32 texture = inv.ShadowRampTexture(memory);
        if (!texture)
            return content;
        const U32 all = VisiblePath(memory, root, {"all"});
        std::array<PanelFace, 5> panels{};
        U32 source = 0;
        const auto add = [&](unsigned index, U32 pane) {
            const auto face = ReadPanelFace(memory, pane);
            if (!face.box.Visible())
                return;
            if (!source)
                source = pane;
            auto& panel = panels[index];
            if (!panel.box.Visible()) {
                panel = face;
                return;
            }
            auto& box = panel.box;
            box = {std::min(box.left, face.box.left), std::min(box.top, face.box.top),
                   std::max(box.right, face.box.right), std::max(box.bottom, face.box.bottom)};
            panel.opacity = std::min(panel.opacity, face.opacity);
        };
        U32 gear_strip = 0, gear_plate = 0;
        if (gear) {
            gear_strip = VisiblePath(memory, all, {"right_base_g"});
            gear_plate = VisiblePath(memory, gear_strip, {"right_base_pane"});
            add(0, VisiblePath(memory, all, {"left_base_g", "left_base_pane"}));
            add(1, gear_plate);
        } else {
            const bool masks = LayoutNamed(memory, layout, "MenuMask");
            const U32 grid = VisiblePath(memory, all, {masks ? "mask_panel_g" : "item_panel_g"});
            add(0, VisiblePath(memory, grid, {masks ? "mask_panel_pane00" : "item_panel_pane00"}));
            add(0, VisiblePath(memory, grid, {masks ? "mask_panel_pane01" : "item_panel_pane01"}));
            const U32 attach = VisiblePath(memory, all, {"right_item_set_l"});
            const U32 strip = attach ? memory.Read(attach + PaneField::ChildLayout).value_or(0) : 0;
            if (inv.frame_bar && LayoutNamed(memory, strip, "ItemIconSet2")) {
                const U32 group = VisiblePath(memory, strip + 8, {"all"});
                add(1, VisiblePath(memory, group, {"panel_base_r0"}));
                add(1, VisiblePath(memory, group, {"panel_base_r1"}));
            }
        }
        for (unsigned i = 0; i < cards.size(); ++i)
            add(2 + i, cards[i]);

        struct Piece {
            PanelRect box;
            float u, du, dv, alpha;
        };

        std::vector<Piece> pieces;
        for (unsigned i = 0; i < panels.size(); ++i) {
            const auto& panel = panels[i];
            const auto b = panel.box;
            if (!b.Visible())
                continue;
            const float depth = 8.f * panel.scale;
            const float xs[]{b.left - depth, b.left, b.right, b.right + depth};
            const float ys[]{b.top - depth, b.top, b.bottom, b.bottom + depth};
            const bool bottom_only = i == 1 && !gear;
            const bool horizontal_gear = i == 1 && gear && inv.gear_horizontal;
            for (int row = bottom_only ? 2 : horizontal_gear ? 1 : 0; row < 3; ++row)
                for (int col = 0; col < 3; ++col) {
                    if ((row == 1 && col == 1) || (bottom_only && col != 1))
                        continue;
                    const PanelRect edge{xs[col], ys[row], xs[col + 1], ys[row + 1]};
                    for (const auto& tile : inv.drawn_brown_tiles) {
                        const auto clip = edge.Intersect(tile.box);
                        if (!clip.Visible())
                            continue;
                        const auto emit = [&](PanelRect r) {
                            if (!r.Visible())
                                return;
                            // Texels 2..14 fade from 60% to transparent. The next
                            // 12 texels are clear, letting both axes fade a corner.
                            const float rate = 12.f / (256.f * depth);
                            const float dx = col == 0   ? b.left - r.left
                                             : col == 2 ? r.left - b.right
                                                        : 0.f;
                            const float dy = row == 0   ? b.top - r.top
                                             : row == 2 ? r.top - b.bottom
                                                        : 0.f;
                            pieces.push_back({r, 2.5f / 256.f + (dx + dy) * rate,
                                              (col - 1) * (r.right - r.left) * rate,
                                              (row - 1) * (r.bottom - r.top) * rate,
                                              .75f * std::min(panel.opacity, tile.opacity)});
                        };

                        // Each shadow stops at every other panel or card, including
                        // translucent faces and editor layouts where cards overlap.
                        const auto uncovered = [&](auto&& self, PanelRect r,
                                                   unsigned next) -> void {
                            if (!r.Visible())
                                return;
                            for (; next < panels.size(); ++next) {
                                if (next == i)
                                    continue;
                                const auto overlap = r.Intersect(panels[next].box);
                                if (!overlap.Visible())
                                    continue;
                                self(self, {r.left, r.top, r.right, overlap.top}, next + 1);
                                self(self, {r.left, overlap.bottom, r.right, r.bottom}, next + 1);
                                self(self, {r.left, overlap.top, overlap.left, overlap.bottom},
                                     next + 1);
                                self(self, {overlap.right, overlap.top, r.right, overlap.bottom},
                                     next + 1);
                                return;
                            }
                            emit(r);
                        };
                        uncovered(uncovered, clip, 0);
                    }
                }
        }
        // Gear has no spare shadow pane. Put its fade in the strip's own
        // child list, between the backing and the four icons (drawn in reverse).
        const U32 outer_count = static_cast<U32>(pieces.size());
        U32 strip_list = 0;
        if (gear && inv.gear_horizontal && gear_plate &&
            memory.Read(gear_strip + PaneField::ChildCount) == 5) {
            const U32 children = memory.Read(gear_strip + PaneField::Children).value_or(0);
            const auto fade = SubmenuHeader::ReadBarShadow(memory, inv, panels[1]);
            if (fade && Pointer(children, 20) && memory.Read(children + 16) == gear_plate) {
                strip_list = children;
                pieces.push_back({fade->box, fade->u, 0, fade->span, fade->alpha});
            }
        }
        if (pieces.empty() || pieces.size() > 254)
            return content;
        // All pieces share a unit textured rectangle. Each widget carries only
        // its own position and UV transform, including the clipped ramp origin.
        const U32 count = static_cast<U32>(pieces.size());
        constexpr U32 geometry = PaneField::Size, list = 0x1c0;
        const U32 strip = list + 4 * (outer_count + 1);
        const U32 first = (strip + (strip_list ? 6 * 4 : 0) + 15) & ~15u;
        const U32 size = first + count * PaneField::Size;
        if (sp < 0x100000 + size || (sp & 7))
            return content;
        const U32 base = sp - size;
        std::vector<U32> words(size / 4);
        const auto put = [&](U32 at, U32 v) { words[at / 4] = v; };
        const auto number = [&](U32 at, float v) { put(at, std::bit_cast<U32>(v)); };
        const auto copy = [&](U32 to, U32 from, U32 bytes) {
            for (U32 j = 0; j < bytes; j += 4) {
                auto v = memory.Read(from + j);
                if (!v)
                    return false;
                put(to + j, *v);
            }
            return true;
        };
        if (!copy(0, root, PaneField::Size) ||
            !copy(geometry, memory.Read(source + PaneField::Geometry).value_or(0), RectField::Size) ||
            !copy(first, source, PaneField::Size))
            return content;
        put(PaneField::Children, base + list);
        put(PaneField::ChildCount, outer_count + 1);
        put(PaneField::ChildLayout, 0);
        put(PaneField::ChildGroup, 0xffff);
        put(PaneField::Geometry, 0);
        put(list, content); // Native traversal draws child zero last, above every shadow.
        put(geometry + 0xc, 0x10101);
        put(geometry + 0x10, texture);
        put(geometry + 0x38, 0);
        constexpr std::array<float, 9> unit{0, 0, 0, 1, 1, 0, 0, 1, 1};
        for (unsigned j = 0; j < unit.size(); ++j)
            number(geometry + RectField::X + j * 4, unit[j]);
        for (unsigned j = 0; j < 16; ++j)
            number(geometry + 0x3c + j * 4, 1);
        put(first + PaneField::Children, 0);
        put(first + PaneField::ChildCount, 0);
        put(first + PaneField::ChildLayout, 0);
        put(first + PaneField::ChildGroup, 0xffff);
        put(first + PaneField::Geometry, base + geometry);
        put(first + PaneField::Flags, 15);
        put(first + 0xdc, words[(first + 0xdc) / 4] & ~0xff00u);
        for (unsigned j = 0; j < 12; ++j)
            number(first + PaneField::XX + 4 * j, j == 10 ? 1.f : 0.f);
        for (unsigned j = 0; j < 6; ++j)
            number(first + PaneField::UvTransform + 4 * j, j == 5 ? 124.5f / 128.f : 0.f);
        for (unsigned j = 0; j < 3; ++j)
            number(first + PaneField::Red + 4 * j, 0);
        for (unsigned i = 0; i < count; ++i) {
            const auto& piece = pieces[i];
            const auto r = piece.box;
            const U32 node = first + i * PaneField::Size;
            if (i)
                std::copy_n(words.begin() + first / 4, PaneField::Size / 4, words.begin() + node / 4);
            if (i < outer_count)
                put(list + 4 * (i + 1), base + node);
            number(node + PaneField::XX, r.right - r.left);
            number(node + PaneField::TranslateX, r.left);
            number(node + PaneField::YY, r.bottom - r.top);
            number(node + PaneField::TranslateY, r.top);
            number(node + PaneField::UvTransform, piece.du);
            number(node + 0x114, piece.dv);
            number(node + 0x118, piece.u);
            number(node + PaneField::Alpha, piece.alpha);
        }
        if (strip_list) {
            if (!copy(strip, strip_list, 4 * 4))
                return content;
            put(strip + 16, base + first + outer_count * PaneField::Size);
            put(strip + 20, gear_plate);
        }
        auto& frame = pause_scratch.frames.back();
        for (U32 j = 0; j < size; j += 4) {
            auto before = memory.Read(base + j);
            if (!before) {
                frame.writes.clear();
                return content;
            }
            if (*before != words[j / 4])
                frame.writes.push_back({base + j, *before, words[j / 4]});
        }
        if (strip_list) {
            frame.writes.push_back({gear_strip + PaneField::Children, strip_list, base + strip});
            frame.writes.push_back({gear_strip + PaneField::ChildCount, 5, 6});
        }
        for (auto w : frame.writes)
            memory.Write(w.address, w.after);
        frame.sp = sp;
        return base;
    }

    template <class Memory>
    U32 GiveRoot(Memory& memory, NativeInventory::Hook& inventory, U32 layout, U32 sp,
                 NativeItemPresent::Hook* present) {
        scratch.frames.emplace_back();
        auto& frame = scratch.frames.back();
        const U32 root = layout + PaneField::RootOffset;
        if (!present || !present->Enabled() || present->pass != 3 || layout != present->panel ||
            std::find(present->routed.begin(), present->routed.end(), layout) ==
                present->routed.end())
            return root;
        const bool giving_masks = LayoutNamed(memory, layout, "MenuMaskPresen");
        if (!giving_masks && !LayoutNamed(memory, layout, "MenuItemPresen"))
            return root;
        std::vector<NativeInventory::Hook::Write> unused;
        std::vector<U32> nodes;
        if (!inventory.Transform(memory, root, unused, nodes, {1, 0, 0, 1, 0, 0}))
            return root;
        const std::array<const char*, 3> names =
            giving_masks ? std::array<const char*, 3>{"mask_panel_pane00", "mask_panel_pane01",
                                                      "mask_panel_pane02"}
                         : std::array<const char*, 3>{"item_panel_pane00", "item_panel_pane01",
                                                      "right_base_pane"};
        constexpr unsigned count = 3;
        std::array<U32, 3> panes{};
        for (auto node : nodes)
            for (unsigned i = 0; i < count; ++i)
                if (Named(memory, node, names[i])) {
                    if (panes[i])
                        return root;
                    panes[i] = node;
                }

        // Use the current world rectangles after the menu's live transforms.
        // Gear / Select Item right strips can be rotated ninety degrees.
        struct Bounds {
            float left, right, bottom, scale, top;
        };

        std::array<Bounds, 3> bounds{};
        const auto read = [&](U32 at) -> std::optional<float> {
            auto v = memory.Read(at);
            if (!v)
                return {};
            float n = std::bit_cast<float>(*v);
            return std::isfinite(n) ? std::optional<float>(n) : std::nullopt;
        };
        for (unsigned i = 0; i < count; ++i) {
            const auto pane = panes[i];
            if (!pane)
                return root;
            auto geometry = memory.Read(pane + PaneField::Geometry);
            if (!geometry || !Pointer(*geometry, RectField::Size))
                return root;
            auto x = read(pane + PaneField::TranslateX), y = read(pane + PaneField::TranslateY),
                 xx = read(pane + PaneField::XX), xy = read(pane + PaneField::XY),
                 yx = read(pane + PaneField::YX), yy = read(pane + PaneField::YY),
                 gx = read(*geometry + RectField::X), gy = read(*geometry + RectField::Y),
                 w = read(*geometry + RectField::Width), h = read(*geometry + RectField::Height);
            if (!x || !y || !xx || !xy || !yx || !yy || !gx || !gy || !w || !h || *w <= 0 ||
                *h <= 0)
                return root;
            const bool straight = *xy == 0 && *yx == 0 && *xx != 0 && *yy != 0;
            const bool rotated = *xx == 0 && *yy == 0 && *xy != 0 && *yx != 0;
            if (!straight && !rotated)
                return root;
            const float x0 = *x + *xx * *gx + *xy * *gy, x1 = x0 + *xx * *w + *xy * *h,
                        y0 = *y + *yx * *gx + *yy * *gy, y1 = y0 + *yx * *w + *yy * *h;
            bounds[i] = {std::min(x0, x1), std::max(x0, x1), std::max(y0, y1),
                         straight ? std::abs(*yy) : std::abs(*yx), std::min(y0, y1)};
        }
        {
            // Items have two physical panels; masks have one made of three
            // texture pieces. Shade only the exterior of each complete panel.
            constexpr U32 Size = 0xc400;
            if (sp < 0x11a000 || (sp & 7))
                return root;
            const U32 base = sp - Size;
            for (U32 at = base - Size; at < sp; at += 4)
                if (!memory.Read(at))
                    return root;
            std::array<U32, Size / 4> words{};
            const auto put = [&](U32 at, U32 v) { words[at / 4] = v; };
            const auto f = [&](U32 at, float v) { put(at, std::bit_cast<U32>(v)); };
            const auto copy = [&](U32 to, U32 from, U32 n) {
                for (U32 j = 0; j < n; j += 4) {
                    auto v = memory.Read(from + j);
                    if (!v)
                        return false;
                    put(to + j, *v);
                }
                return true;
            };
            if (!copy(0, root, PaneField::Size))
                return root;
            put(PaneField::Children, base + PaneField::Size);
            put(PaneField::ChildLayout, 0);
            put(PaneField::ChildGroup, 0xffff);
            put(PaneField::Geometry, 0);
            unsigned emitted = 0;
            for (unsigned panel = 0; panel < (giving_masks ? 1u : 2u); ++panel) {
                const unsigned part = panel ? 2 : 0;
                const U32 source = panes[part];
                auto box = bounds[part];
                if (!panel)
                    for (unsigned i = 1; i < (giving_masks ? 3u : 2u); ++i) {
                        box.left = std::min(box.left, bounds[i].left);
                        box.right = std::max(box.right, bounds[i].right);
                        box.top = std::min(box.top, bounds[i].top);
                        box.bottom = std::max(box.bottom, bounds[i].bottom);
                    }
                auto geometry = memory.Read(source + PaneField::Geometry),
                     alpha = memory.Read(source + PaneField::Alpha),
                     flags = memory.Read(source + PaneField::Flags);
                if (!geometry || !alpha || !flags ||
                    (memory.Read(*geometry + 4).value_or(0) & 65535) != 6)
                    return root;
                const float opacity = std::bit_cast<float>(*alpha);
                if (!std::isfinite(opacity) || opacity < 0 || opacity > 1)
                    return root;
                if (!(*flags & 1) || opacity == 0)
                    continue;
                // The wide mask grid needs a broader, bottom-weighted shadow
                // to separate it from the world, even at small editor scales.
                const float step = box.scale * (giving_masks ? 2.5f : 1.f);
                const float top_step = step * (giving_masks ? .7f : 1.f);
                const float bottom_step = step * (giving_masks ? 1.4f : 1.f);
                const auto emit = [&](float x, float y, float w, float h, float a) {
                    if (emitted >= 96)
                        return false;
                    const U32 node = 0x300 + emitted * 0x200, geo = node + PaneField::Size;
                    if (!copy(node, source, PaneField::Size) || !copy(geo, *geometry, RectField::Size))
                        return false;
                    put(PaneField::Size + emitted++ * 4, base + node);
                    put(node + PaneField::Geometry, base + geo);
                    put(node + PaneField::Children, 0);
                    put(node + PaneField::ChildCount, 0);
                    put(node + PaneField::ChildLayout, 0);
                    put(node + PaneField::ChildGroup, 0xffff);
                    for (unsigned c = 0; c < 3; ++c)
                        f(node + PaneField::Red + c * 4, 0);
                    f(node + PaneField::Alpha, opacity * a);
                    f(node + PaneField::XX, 1);
                    f(node + PaneField::XY, 0);
                    f(node + PaneField::YX, 0);
                    f(node + PaneField::YY, 1);
                    f(node + PaneField::TranslateX, x);
                    f(node + PaneField::TranslateY, y);
                    f(geo + RectField::X, 0);
                    f(geo + RectField::Y, 0);
                    f(geo + RectField::Width, w);
                    f(geo + RectField::Height, h);
                    return true;
                };
                const auto fade = [&](float distance) {
                    const float t = std::max(0.f, 1.f - distance / 3.f);
                    return (giving_masks ? .6f : .38f) * t * t;
                };
                if (giving_masks) {
                    // The old three broad bands and corner cells became
                    // visible blocks at high output resolution. Use a finely
                    // sampled continuous falloff, with disjoint exterior rings.
                    // Each ring owns its corners exactly once: translucent
                    // overlaps must not darken or shimmer at their joins.
                    constexpr unsigned bands = 24;
                    for (unsigned band = 0; band < bands; ++band) {
                        const float inner = 3.f * band / bands, outer = 3.f * (band + 1) / bands;
                        const float l0 = box.left - inner * step, r0 = box.right + inner * step,
                                    t0 = box.top - inner * top_step,
                                    b0 = box.bottom + inner * bottom_step;
                        const float l1 = box.left - outer * step, r1 = box.right + outer * step,
                                    t1 = box.top - outer * top_step,
                                    b1 = box.bottom + outer * bottom_step;
                        const float a = fade((inner + outer) * .5f);
                        if (!emit(l1, t0, l0 - l1, b0 - t0, a) ||
                            !emit(r0, t0, r1 - r0, b0 - t0, a) ||
                            !emit(l1, t1, r1 - l1, t0 - t1, a) ||
                            !emit(l1, b0, r1 - l1, b1 - b0, a))
                            return root;
                    }
                    continue;
                }
                for (unsigned band = 0; band < 3; ++band) {
                    const float d = band * step, a = fade(band + .5f);
                    if (!emit(box.left - step - d, box.top, step, box.bottom - box.top, a) ||
                        !emit(box.right + d, box.top, step, box.bottom - box.top, a) ||
                        !emit(box.left, box.top - (band + 1) * top_step, box.right - box.left,
                              top_step, a) ||
                        !emit(box.left, box.bottom + band * bottom_step, box.right - box.left,
                              bottom_step, a))
                        return root;
                }

                // Radial falloff around each corner joins adjacent edges;
                // distant corner cells fade to zero instead of a square cutoff.
                for (unsigned cy = 0; cy < 3; ++cy)
                    for (unsigned cx = 0; cx < 3; ++cx) {
                        const float a = fade(std::hypot(cx + .5f, cy + .5f));
                        if (a <= 0)
                            continue;
                        for (bool right : {false, true})
                            for (bool bottom : {false, true})
                                if (!emit(right ? box.right + cx * step
                                                : box.left - (cx + 1) * step,
                                          bottom ? box.bottom + cy * bottom_step
                                                 : box.top - (cy + 1) * top_step,
                                          step, bottom ? bottom_step : top_step, a))
                                    return root;
                    }
            }
            if (!emitted)
                return root;
            put(PaneField::Size + emitted * 4, root);
            put(PaneField::ChildCount, emitted + 1);
            for (U32 i = 0; i < words.size(); ++i)
                frame.writes.push_back({base + 4 * i, *memory.Read(base + 4 * i), words[i]});
            for (auto w : frame.writes)
                memory.Write(w.address, w.after);
            frame.sp = sp;
            return base;
        }
    }
};
}
