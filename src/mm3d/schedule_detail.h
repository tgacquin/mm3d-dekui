// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/native_inventory.h"
#include "mm3d/ui_layout.h"

namespace MM3D::ScheduleDetail {

using namespace NativeInventory;
using Write = NativeInventory::Hook::Write;

// Clip axis-aligned native textured panes through their world and UV matrices.
// Geometry is supplied by Pane::BuildMatrix (original 0x15AD0C/0x15AE18).
// No shared pane resource is edited, including panes crossing midnight.
template <class Memory>
bool Clip(Memory& memory, U32 node, float left, float right, std::vector<Write>& writes) {
    auto geometry = memory.Read(node + PaneField::Geometry);
    if (!geometry)
        return false;
    if (!*geometry)
        return true;
    auto type = memory.Read(*geometry + 4);
    if (!type)
        return false;
    if ((*type & 65535) < 4 || (*type & 65535) > 7)
        return (*type & 65535) < 3;
    const auto f = [&](U32 at) -> std::optional<float> {
        auto b = memory.Read(at);
        if (!b)
            return {};
        float v = std::bit_cast<float>(*b);
        if (!std::isfinite(v))
            return {};
        return v;
    };
    auto px = f(*geometry + RectField::X), width = f(*geometry + RectField::Width),
         xx = f(node + PaneField::XX), xy = f(node + PaneField::XY), yx = f(node + PaneField::YX),
         tx = f(node + PaneField::TranslateX);
    if (!px || !width || !xx || !xy || !yx || !tx || *xx <= 0 || *width <= 0 ||
        std::abs(*xy) > .0001f || std::abs(*yx) > .0001f)
        return false;
    const float x = *tx + *xx * *px, w = *xx * *width;
    const float lo = std::max(left, x), hi = std::min(right, x + w);
    NativeInventory::Hook helper;
    if (hi <= lo) {
        auto flags = memory.Read(node + PaneField::Flags);
        return flags &&
               helper.Stage(memory, writes, node + PaneField::Flags, *flags & ~PaneField::Visible);
    }
    if (lo == x && hi == x + w)
        return true;
    const float start = (lo - x) / w, ratio = (hi - lo) / w;
    if (!helper.Stage(memory, writes, node + PaneField::XX, std::bit_cast<U32>(*xx * ratio)) ||
        !helper.Stage(memory, writes, node + PaneField::TranslateX,
                      std::bit_cast<U32>(lo - *xx * ratio * *px)))
        return false;
    auto u = f(*geometry + 0x28), uw = f(*geometry + 0x30);
    if (!u || !uw)
        return false;
    for (U32 row : {PaneField::UvTransform, PaneField::UvSecondRow}) {
        auto basis = f(node + row), offset = f(node + row + 8);
        if (!basis || !offset)
            return false;
        if (!helper.Stage(memory, writes, node + row, std::bit_cast<U32>(*basis * ratio)) ||
            !helper.Stage(memory, writes, node + row + 8,
                          std::bit_cast<U32>(*offset + *basis * (*u * (1 - ratio) + start * *uw))))
            return false;
    }
    return true;
}

template <class Memory>
bool Prepare(Memory& memory, U32 panel, U32 owner, NativeInventory::Hook& helper,
             std::vector<Write>& out) {
    if (!owner)
        return true;
    auto expected = memory.Read(owner + 0x44), selection = memory.Read(owner + 0x10);
    if (!expected || *expected != panel || !selection)
        return true;
    const unsigned column = *selection & 255;
    if (column > 5)
        return false;
    auto attachment = memory.Read(panel + 0x23c);
    if (!attachment || !Named(memory, *attachment, "sche_base_anim_null"))
        return false;
    // Parent is discovered from the guarded MenuSchedule tree, not assumed
    // from native parent-pointer internals.
    auto root_children = memory.Read(panel + 8 + 0x14);
    if (!root_children)
        return false;
    auto all = memory.Read(*root_children);
    if (!all || !Named(memory, *all, "all"))
        return false;
    auto children = memory.Read(*all + PaneField::Children),
         count = memory.Read(*all + PaneField::ChildCount);
    if (!children || !count || *count != 15)
        return false;
    U32 strip = 0, marker = 0;
    std::vector<U32> fairies;
    for (unsigned i = 0; i < *count; ++i) {
        auto node = memory.Read(*children + 4 * i);
        if (!node)
            return false;
        if (Named(memory, *node, "sche_base_anim"))
            strip = *node;
        if (Named(memory, *node, "current_time01"))
            marker = *node;
        if (Named(memory, *node, "elf_seal_free") || Named(memory, *node, "elf_seal_fix"))
            fairies.push_back(*node);
    }
    if (!strip)
        return false;
    if (column == 0) {
        // Native portrait mode parks the timeline beyond the 320px screen.
        // Relocation exposes its edge on the wider top screen: hide explicitly.
        auto hidden = fairies;
        hidden.push_back(strip);
        hidden.push_back(marker);
        for (auto node : hidden)
            if (node) {
                auto flags = memory.Read(node + PaneField::Flags);
                if (!flags ||
                    !helper.Stage(memory, out, node + PaneField::Flags, *flags & ~PaneField::Visible))
                    return false;
            }
        return true;
    }

    auto x = memory.Read(strip + PaneField::TranslateX), scale = memory.Read(strip + PaneField::XX),
         origin = memory.Read(*all + PaneField::TranslateX);
    if (!x || !scale || !origin)
        return false;
    const float sx = std::bit_cast<float>(*scale), base = std::bit_cast<float>(*origin);
    if (!std::isfinite(sx) || sx <= 0 || !std::isfinite(base))
        return false;
    const unsigned day = (column - 1) / 2;
    const float dx = base - std::bit_cast<float>(*x) - 292.f * day * sx;
    std::vector<U32> nodes;
    std::vector<Write> transform;
    if (!helper.Transform(memory, strip, transform, nodes, {1, 0, 0, 1, dx, 0}))
        return false;
    // The red time marker is a sibling of the timeline, not its descendant.
    // Give it the same day normalization and clip it to the selected day.
    if (marker && !helper.Transform(memory, marker, transform, nodes, {1, 0, 0, 1, dx, 0}))
        return false;
    // Fairy seals are sibling embedded layouts, so the strip traversal does
    // not reach them. Keep their anchor in the same selected-day coordinates.
    std::vector<U32> fairy_nodes;
    for (auto fairy : fairies)
        if (!helper.Transform(memory, fairy, transform, fairy_nodes, {1, 0, 0, 1, dx, 0}))
            return false;
    // Apply temporarily to calculate clipping in the normalized coordinate space.
    for (auto w : transform)
        memory.Write(w.address, w.after);
    std::vector<Write> clip;
    bool valid = true;
    for (auto fairy : fairies) {
        // The named node is an attachment at X=0. Tatl's actual position is
        // on its embedded layout root; testing the attachment hides every day.
        auto embedded = memory.Read(fairy + 0x20);
        if (!embedded || (*embedded && !Pointer(*embedded, 0x148))) {
            valid = false;
            break;
        }
        const U32 anchor_node = *embedded ? *embedded + 8 : fairy;
        auto x = memory.Read(anchor_node + PaneField::TranslateX),
             flags = memory.Read(fairy + PaneField::Flags);
        if (!x || !flags || !std::isfinite(std::bit_cast<float>(*x))) {
            valid = false;
            break;
        }
        const float anchor = std::bit_cast<float>(*x);
        if (anchor < base + 15.f * sx || anchor >= base + 305.f * sx)
            if (!helper.Stage(memory, clip, fairy + PaneField::Flags, *flags & ~PaneField::Visible)) {
                valid = false;
                break;
            }
    }
    for (auto node : nodes)
        if (!Clip(memory, node, base + 15.f * sx, base + 305.f * sx, clip)) {
            valid = false;
            break;
        }
    for (auto i = transform.rbegin(); i != transform.rend(); ++i)
        memory.Write(i->address, i->before);
    if (!valid)
        return false;
    out = std::move(transform);
    out.insert(out.end(), clip.begin(), clip.end());
    return true;
}
}
