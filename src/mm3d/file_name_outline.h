// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/hd_font.h"
#include "mm3d/region.h"
#include "mm3d/native_inventory.h"
#include "mm3d/ui_layout.h"

namespace MM3D::FileNameOutline {

using namespace NativeInventory;

// Material 13 and a mirrored cell identify a glyph from the padded RGBA
// outline atlas. Keep the advance fixed and expand the quad around its center.
template <class Memory>
bool PrepareGlyph(Memory& memory, std::array<U32, 15>& glyph) {
    auto layout = HDFont::Latin;
    if (Region::active_title.load(std::memory_order_relaxed) == Region::Japan) {
        if (glyph[3] == HDFont::JapaneseBody.width)
            layout = HDFont::JapaneseBody;
        else if (glyph[12] == std::bit_cast<U32>(HDFont::Furigana.CellU()))
            layout = HDFont::Furigana;
    }
    const float cell = layout.CellU();
    constexpr float expansion = float(HDFont::OutlineScale) / HDFont::Scale;
    const float u = std::bit_cast<float>(glyph[10]);
    if (!Pointer(glyph[0]) || glyph[1] != 0x6756 || glyph[2] != 0x6761 ||
        glyph[3] != layout.width || !(u >= 0 && u <= 1 - cell) ||
        glyph[12] != std::bit_cast<U32>(cell) || !memory.HasNameOutline(glyph[0]))
        return false;

    for (unsigned axis = 0; axis < 2; ++axis) {
        const float pos = std::bit_cast<float>(glyph[5 + axis]);
        const float size = std::bit_cast<float>(glyph[8 + axis]);
        if (!std::isfinite(pos) || !(size > 0 && size <= 128))
            return false;
        // A 23-high body cell has 11 texels above and 12 below in the 5x atlas.
        const unsigned dim = axis ? layout.cell_height : layout.cell_width;
        const unsigned pad = dim * (HDFont::OutlineScale - HDFont::Scale) / 2;
        glyph[5 + axis] = std::bit_cast<U32>(pos - size * (float(pad) / (dim * HDFont::Scale)));
        glyph[8 + axis] = std::bit_cast<U32>(size * expansion);
    }
    glyph[1] = 0x1906;
    glyph[10] = std::bit_cast<U32>(u + cell);
    glyph[12] = std::bit_cast<U32>(-cell);
    return true;
}

// EdgeText draws four offset black panes before the bound foreground text slot.
template <class Memory>
void Apply(Memory& memory, U32 label, const char* face_name, NativeInventory::Hook& helper,
           std::vector<NativeInventory::Hook::Write>& restore) {
    if (!label || !(memory.Read(label + PaneField::Flags).value_or(0) & PaneField::Visible))
        return;
    std::vector<NativeInventory::Hook::Write> edits;
    std::vector<U32> nodes;
    if (!helper.Transform(memory, label, edits, nodes, {1, 0, 0, 1, 0, 0}))
        return;
    edits.clear();
    constexpr std::array edges{"edge_lt", "edge_rt", "edge_rb", "edge_lb"};
    std::array<U32, 4> panes{};
    U32 face = 0;
    for (U32 node : nodes) {
        const U32 geo = memory.Read(node + PaneField::Geometry).value_or(0);
        if (!Pointer(geo, TextField::Size) || (memory.Read(geo + 4).value_or(0) & 0xffff) != 3)
            continue;
        if (Named(memory, node, face_name))
            face = node;
        for (unsigned i = 0; i < edges.size(); ++i)
            if (Named(memory, node, edges[i]))
                panes[i] = node;
    }
    if (!face || std::ranges::find(panes, 0u) != panes.end())
        return;
    const U32 face_geo = *memory.Read(face + 0x28);
    const U32 count = memory.Read(face_geo + TextField::GlyphCount).value_or(0);
    const U32 glyphs = memory.Read(face_geo + TextField::Glyphs).value_or(0);
    const auto visible = memory.Read(face_geo + TextField::VisibleGlyphs);
    if (!count || count > 64 || !visible || !*visible ||
        !Pointer(glyphs, count * TextField::GlyphBytes))
        return;
    const auto put = [&](U32 at, U32 value) {
        const auto old = memory.Read(at);
        if (old && *old != value)
            edits.push_back({at, *old, value});
        return old.has_value();
    };
    for (U32 i = 0; i < count; ++i) {
        const U32 address = glyphs + i * TextField::GlyphBytes;
        std::array<U32, 15> glyph{};
        for (unsigned j = 0; j < glyph.size(); ++j) {
            auto value = memory.Read(address + 4 * j);
            if (!value)
                return;
            glyph[j] = *value;
        }
        if (!PrepareGlyph(memory, glyph))
            return;
        for (unsigned j : {1u, 5u, 6u, 8u, 9u, 10u, 12u})
            if (!put(address + 4 * j, glyph[j]))
                return;
    }
    for (U32 node : panes) {
        auto flags = memory.Read(node + PaneField::Flags);
        if (!flags || !put(node + PaneField::Flags, *flags & ~PaneField::Visible))
            return;
    }

    auto flags = memory.Read(face_geo + 0x118);
    if (!flags || !put(face_geo + 0x118, *flags & ~0xff00u) || !put(face_geo + 0x34, 0) ||
        !put(face_geo + 0x38, 0))
        return;
    for (const auto& w : edits)
        memory.Write(w.address, w.after);
    restore.insert(restore.end(), edits.begin(), edits.end());
}
}
