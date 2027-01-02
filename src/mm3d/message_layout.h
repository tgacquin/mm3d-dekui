// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/message_interpolation.h"
#include "mm3d/native_inventory.h"
#include "mm3d/ui_layout.h"

namespace MM3D::MessageLayout {

using namespace NativeInventory;
using MessageInterpolation::Panel;

// Capture after native layout calculation and all host placement adjustments,
// immediately before Widget rendering. No animation clock or guest data changes.
template <class Memory>
std::vector<Panel> ReadBranches(Memory& memory, U32 layout, const std::vector<U32>& roots, U32 tag,
                                unsigned max_nodes = 64, unsigned max_panels = 16,
                                bool* valid = nullptr) {
    if (valid)
        *valid = false;
    std::vector<Panel> panels;
    std::vector<U32> seen;
    const auto number = [&](U32 at) -> std::optional<float> {
        const auto bits = memory.Read(at);
        if (!bits)
            return {};
        const float f = std::bit_cast<float>(*bits);
        return std::isfinite(f) ? std::optional<float>{f} : std::nullopt;
    };
    const auto visit = [&](auto&& self, U32 node, unsigned depth) -> bool {
        if (!Pointer(node, PaneField::Size) || depth > 32 || seen.size() >= max_nodes ||
            std::find(seen.begin(), seen.end(), node) != seen.end())
            return false;
        seen.push_back(node);
        const auto flags = memory.Read(node + PaneField::Flags);
        const auto alpha = number(node + PaneField::Alpha);
        if (!flags || !alpha)
            return false;
        if (!(*flags & 1) || *alpha <= 0)
            return true;
        const auto geometry = memory.Read(node + PaneField::Geometry);
        if (!geometry)
            return false;
        if (*geometry) {
            const auto kind = memory.Read(*geometry + 4);
            if (!kind)
                return false;
            // Textured pane's shared base geometry. This includes the plate,
            // waitIcon and branchArrow. Text geometry is read separately.
            if ((*kind & 65535) == 6) {
                Panel p;
                p.source = {layout, node, *geometry, tag};
                std::array<float, 5> box{};
                for (unsigned i = 0; i < 5; ++i) {
                    auto v = number(*geometry + RectField::X + 4 * i);
                    if (!v)
                        return false;
                    box[i] = *v;
                }
                if (box[3] <= 0 || box[4] <= 0 || box[3] > 2048 || box[4] > 2048)
                    return false;
                // Native pane renderer multiplies its world matrix by its
                // rectangle. PICA uploads each row in reversed component order.
                for (unsigned r = 0; r < 3; ++r) {
                    std::array<float, 4> row{};
                    for (unsigned c = 0; c < 4; ++c) {
                        auto v = number(node + PaneField::XX + 16 * r + 4 * c);
                        if (!v)
                            return false;
                        row[c] = *v;
                    }
                    p.transform[r] = {row[3] + row[0] * box[0] + row[1] * box[1] + row[2] * box[2],
                                      row[2], row[1] * box[4], row[0] * box[3]};
                }
                std::array<float, 4> cell{};
                for (unsigned i = 0; i < 4; ++i) {
                    auto v = number(*geometry + 0x28 + 4 * i);
                    if (!v)
                        return false;
                    cell[i] = *v;
                }
                for (unsigned r = 0; r < 2; ++r) {
                    std::array<float, 3> row{};
                    for (unsigned c = 0; c < 3; ++c) {
                        auto v = number(node + PaneField::UvTransform + 12 * r + 4 * c);
                        if (!v)
                            return false;
                        row[c] = *v;
                    }
                    p.uv[r] = {0, row[0] * cell[0] + row[1] * cell[1] + row[2], row[1] * cell[3],
                               row[0] * cell[2]};
                }
                for (const auto& r : p.transform)
                    for (float v : r)
                        if (!std::isfinite(v))
                            return false;
                for (const auto& r : p.uv)
                    for (float v : r)
                        if (!std::isfinite(v))
                            return false;
                if (panels.size() == max_panels)
                    return false;
                panels.push_back(p);
            }
        }
        const auto embedded = memory.Read(node + PaneField::ChildLayout),
                   group = memory.Read(node + 0x24);
        if (!embedded || !group)
            return false;
        if (*embedded)
            return Pointer(*embedded, 0x148) && self(self, *embedded + 8, depth + 1);
        // Indirect layout groups follow the same branch as the native renderer.
        if ((*group & 65535) != 65535) {
            const auto owner = memory.Read(node + 4);
            if (!owner || !Pointer(*owner, 0x14c))
                return false;
            const auto count = memory.Read(*owner + 0x148), list = memory.Read(*owner + 0x144);
            if (!count || *count > 1024 || (*group & 65535) >= *count || !list ||
                !Pointer(*list, *count * 4))
                return false;
            const auto target = memory.Read(*list + (*group & 65535) * 4);
            return target &&
                   (!*target || (Pointer(*target, 0x144) && self(self, *target + 4, depth + 1)));
        }
        const auto count = memory.Read(node + PaneField::ChildCount),
                   list = memory.Read(node + PaneField::Children);
        if (!count || *count > 64 || !list || (*count && !Pointer(*list, *count * 4)))
            return false;
        for (unsigned i = 0; i < *count; ++i) {
            const auto child = memory.Read(*list + 4 * i);
            if (!child || (*child && !self(self, *child, depth + 1)))
                return false;
        }
        return true;
    };
    for (U32 root : roots) {
        if (std::find(seen.begin(), seen.end(), root) != seen.end())
            continue;
        if (!visit(visit, root, 0))
            return {};
    }
    if (valid)
        *valid = true;
    return panels;
}

// The native MessageWindow copies its reveal count to the text geometry immediately
// before drawing. Read the same visible glyph records for matching submitted batches.
template <class Memory>
std::shared_ptr<const DialogueReveal::Page> ReadPage(Memory& memory, U32 layout) {
    const U32 engine = layout + 0x368;
    const auto state = memory.Read(engine + 0x50), fast = memory.Read(engine + 0x58);
    if (!state || (*state & 0xffff00ff) != 1 || !fast || (*fast & 255))
        return {};
    const auto geo = memory.Read(layout + MessageField::TextGeometry),
               index = memory.Read(layout + MessageField::PageIndex);
    if (!geo || !Pointer(*geo, TextField::Size) || !index ||
        (memory.Read(*geo + 4).value_or(0) & 65535) != 3)
        return {};
    const auto records = memory.Read(*geo + TextField::Glyphs),
               total = memory.Read(*geo + TextField::GlyphCount);
    const auto visible = memory.Read(*geo + TextField::VisibleGlyphs),
               time = memory.Read(engine + 0x18);
    if (!records || !total || *total > 512 || !visible || *visible > *total ||
        !Pointer(*records, *total * TextField::GlyphBytes) || !time ||
        memory.Read(engine + 0x28) != visible)
        return {};
    const float clock = std::bit_cast<float>(*time) * 30.f;
    if (!std::isfinite(clock) || clock < 0)
        return {};
    auto page = std::make_shared<DialogueReveal::Page>();
    page->index = *index;
    page->geometry = *geo;
    page->records = *records;
    page->total = *total;
    page->clock = clock;
    page->visible.reserve(*visible);
    for (unsigned i = 0; i < *visible; ++i) {
        DialogueReveal::Cell cell{};
        for (unsigned j = 0; j < cell.size(); ++j) {
            const auto word = memory.Read(*records + TextField::GlyphBytes * i + 40 + 4 * j);
            if (!word)
                return {};
            cell[j] = std::bit_cast<float>(*word);
            if (!(cell[j] >= 0 && cell[j] <= 1))
                return {};
        }
        if (!cell[2] || !cell[3])
            return {};
        page->visible.push_back(cell);
    }
    return page;
}

template <class Memory>
std::vector<Panel> Read(Memory& memory, U32 layout, bool indicators = true,
                        std::shared_ptr<const DialogueReveal::Page>* page = nullptr) {
    if (!LayoutNamed(memory, layout, "MessageWindow"))
        return {};
    DialogueScale::Hook finder;
    std::array<U32, 64> searched{};
    unsigned used = 0;
    // The native composition puts plate directly under all. Avoid exhausting
    // the general search limit on the localized text/front branches before it.
    const auto child = [&](U32 parent, const char* name) -> U32 {
        const auto count = memory.Read(parent + 0x18), list = memory.Read(parent + 0x14);
        if (!count || *count > 64 || !list || !Pointer(*list, *count * 4))
            return 0;
        for (unsigned i = 0; i < *count; ++i) {
            const auto node = memory.Read(*list + 4 * i);
            if (node && Named(memory, *node, name))
                return *node;
        }
        return 0;
    };
    const U32 all = child(layout + 8, "all");
    U32 plate = all ? child(all, "plate") : 0;
    if (!plate)
        plate = finder.Find(memory, layout + 8, "plate", searched, used);
    const auto message = memory.Read(layout + MessageField::Id);
    if (!plate || !message)
        return {};
    bool valid = false;
    auto panels = ReadBranches(memory, layout, {plate}, *message, 64, 16, &valid);
    if (valid && page && !panels.empty())
        *page = ReadPage(memory, layout);
    if (!valid || !indicators)
        return panels;
    for (const char* name : {"waitIcon", "branchArrow"}) {
        searched.fill(0);
        used = 0;
        const U32 icon = finder.Find(memory, layout + 8, name, searched, used);
        if (!icon)
            continue;
        // The native up/down handlers place the arrow directly on the row
        // selected by MessageWindow+0x430. Start a new pose history at that row.
        const bool choice = std::string_view{name} == "branchArrow";
        const auto row =
            choice ? memory.Read(layout + MessageField::SelectedRow) : std::optional<U32>{0};
        if (!row)
            continue;
        for (auto p : ReadBranches(memory, layout, {icon}, *message)) {
            const auto existing = std::find_if(panels.begin(), panels.end(), [&](const auto& old) {
                return old.source[1] == p.source[1];
            });
            if (existing != panels.end())
                existing->source[4] = *row;
            else if (panels.size() < 16) {
                p.source[4] = *row;
                panels.push_back(p);
            }
        }
    }
    return panels;
}

// Only native selection-frame branches are eligible. Atlas sharing alone is
// insufficient: banners and other artwork may share the cursor texture.
template <class Memory>
std::vector<Panel> ReadCursors(Memory& memory, U32 layout) {
    if (LayoutNamed(memory, layout, "CursorItemCollect"))
        return ReadBranches(memory, layout, {layout + 8}, 0, 256, 64);
    if (!LayoutNamed(memory, layout, "FileSelect"))
        return {};
    DialogueScale::Hook finder;
    std::array<U32, 64> searched{};
    unsigned used = 0;
    const U32 cursor = finder.Find(memory, layout + 8, "cursor_g", searched, used);
    return cursor ? ReadBranches(memory, layout, {cursor}, 0, 256, 64) : std::vector<Panel>{};
}
}
