// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/native_inventory.h"
#include "mm3d/native_minimap.h"
#include <mutex>
#include "mm3d/ui_layout.h"

namespace MM3D::MinimapParchment {

using NativeInventory::U32;

struct Options {
    bool enabled = false;
    float opacity = .8f, brightness = 1.f, fade = .25f;
    float x = 0, y = 0, scale = 1;
};

inline std::mutex options_mutex;
inline Options options;

inline void Apply(const Options& value) {
    std::lock_guard lock(options_mutex);
    options = value;
}

struct Hook {
    std::optional<NativeMinimap::Placement> map;
    Options frame;
    U32 pass = ~0u, saved_sp = 0;
    std::vector<U32> saved;

    // Layout pass 4 precedes both top eyes. Pass 1 draws before the map/radar
    // batch. Keep the original lower-screen submission and append one top copy.
    template <class Memory>
    void Pass(Memory& memory, NativeInventory::Hook& reader, U32 manager, U32 screen,
              std::optional<NativeMinimap::Placement>& pending) {
        pass = screen;
        if (screen != 4)
            return;
        map.reset();
        const auto current = std::exchange(pending, std::nullopt);
        if (!current)
            return;
        {
            std::lock_guard lock(options_mutex);
            frame = options;
        }
        if (!frame.enabled || frame.opacity <= 0 || !NativeInventory::Pointer(manager, 0x20))
            return;
        const auto layout = current->background;
        if (!NativeInventory::LayoutNamed(memory, layout, "BackGround"))
            return;
        auto lower = memory.Read(manager + 24), top = memory.Read(manager + 12);
        NativeInventory::Hook::Buckets from, to;
        if (!lower || !top || *lower == *top || !reader.ReadQueue(memory, *lower, from) ||
            !reader.ReadQueue(memory, *top, to))
            return;
        unsigned occurrences = 0;
        for (const auto& bucket : from)
            occurrences += std::count(bucket.begin(), bucket.end(), layout);
        if (occurrences != 1)
            return;
        for (const auto& bucket : to)
            if (std::ranges::find(bucket, layout) != bucket.end())
                return;
        const U32 n = static_cast<U32>(to.back().size());
        const U32 slot = DrawQueue::Entry(*top, DrawQueue::LastPriority, n);
        if (n >= 32 || !memory.Read(slot))
            return;
        memory.Write(slot, layout);
        memory.Write(DrawQueue::Count(*top, DrawQueue::LastPriority), n + 1);
        memory.Write(*top + DrawQueue::Total, *memory.Read(*top + DrawQueue::Total) + 1);
        map = current;
    }

    bool Owns(U32 layout) const {
        return pass == 1 && map && layout == map->background;
    }

    // Use a private tree for this draw. Each feather tile samples a disjoint
    // part of map_base with the same UV transform and texture as the source.
    template <class Memory>
    U32 Root(Memory& memory, U32 layout, U32 sp) {
        if (!Owns(layout) || saved_sp)
            return 0;
        const U32 pane =
            NativeInventory::VisiblePath(memory, layout + 8, {"backGround", "map_base"});
        const U32 geometry = pane ? memory.Read(pane + PaneField::Geometry).value_or(0) : 0;
        if (!NativeInventory::Pointer(geometry, RectField::Size) ||
            (memory.Read(geometry + 4).value_or(0) & 65535) != 6 ||
            !NativeInventory::Pointer(memory.Read(geometry + 0x10).value_or(0)))
            return 0;
        constexpr U32 NodeBytes = PaneField::Size, GeoBytes = 0x7c, First = 0x168, Stride = 0x1c0;
        const float feather = std::clamp(frame.fade, 0.f, 1.f);
        const unsigned sides = feather > 0 ? 3 : 1;
        const U32 bytes = First + Stride * sides * sides;
        if ((sp & 7) || !NativeInventory::Pointer(sp) || sp < 0x101000 + bytes)
            return 0;
        const U32 base = sp - bytes;
        // Validate both the transient tree and headroom for the native emitter.
        for (U32 at = (base - 0x1000) & ~0xfffu; at < sp; at += 0x1000)
            if (!memory.Read(at))
                return 0;
        if (!memory.Read(sp - 4))
            return 0;
        std::array<U32, NodeBytes / 4> sprite;
        std::array<U32, GeoBytes / 4> geo;
        std::array<U32, (First + 9 * Stride) / 4> data{};
        memory.ReadBlock(layout + 8, data.data(), NodeBytes);
        memory.ReadBlock(pane, sprite.data(), NodeBytes);
        memory.ReadBlock(geometry, geo.data(), GeoBytes);
        const auto number = [&](unsigned offset) { return std::bit_cast<float>(geo[offset / 4]); };
        const float width = number(0x20), height = number(0x24);
        const float sx = map->scale * frame.scale;
        if (!(width > 0 && height > 0 && sx > 0) || !std::isfinite(width + height + sx))
            return 0;
        // The central 160x160 of the native 320x240 map_base is exposed
        // between the lower-screen HUD and tabs. Sample that square while
        // retaining the existing top-screen height and center.
        const float side = std::min(width, height) * sx;
        const float x = map->x + 160.f * map->scale + frame.x - side / 2;
        const float y = map->y + 120.f * map->scale + frame.y - side / 2;
        const float uWidth = number(0x30) * (160.f / 320.f);
        const float vHeight = number(0x34) * (160.f / 240.f);
        const float uStart = number(0x28) + (number(0x30) - uWidth) / 2;
        const float vStart = number(0x2c) + (number(0x34) - vHeight) / 2;
        const float opacity = std::clamp(map->opacity * frame.opacity, 0.f, 1.f);
        const float edge = .5f * feather;
        const std::array<float, 4> cuts{0, edge, 1 - edge, 1};
        data[0x14 / 4] = base + NodeBytes;
        data[0x18 / 4] = sides * sides;
        data[0x20 / 4] = data[0x28 / 4] = 0;
        data[0x24 / 4] = 0xffff;
        data[PaneField::Flags / 4] = 15;
        data[PaneField::Alpha / 4] = std::bit_cast<U32>(1.f);
        for (unsigned row = 0; row < sides; ++row)
            for (unsigned col = 0; col < sides; ++col) {
                const unsigned i = row * sides + col, at = First + Stride * i;
                auto* node = data.data() + at / 4;
                auto* g = node + NodeBytes / 4;
                std::ranges::copy(sprite, node);
                std::ranges::copy(geo, g);
                data[NodeBytes / 4 + i] = base + at;
                node[0x14 / 4] = node[0x18 / 4] = node[0x20 / 4] = 0;
                node[0x24 / 4] = 0xffff;
                node[0x28 / 4] = base + at + NodeBytes;
                node[PaneField::Flags / 4] = 15;
                node[0xdc / 4] &= ~0xff00u;
                node[PaneField::Alpha / 4] = std::bit_cast<U32>(opacity);
                const float l = cuts[col], t = cuts[row], r = sides == 1 ? 1 : cuts[col + 1],
                            b = sides == 1 ? 1 : cuts[row + 1];
                for (unsigned j = 0; j < 12; ++j)
                    node[PaneField::XX / 4 + j] =
                        std::bit_cast<U32>(j == 0 || j == 5 || j == 10 ? 1.f : 0.f);
                const auto put = [&](unsigned off, float value) {
                    g[off / 4] = std::bit_cast<U32>(value);
                };
                put(0x14, x + l * side);
                put(0x18, y + t * side);
                put(0x20, (r - l) * side);
                put(0x24, (b - t) * side);
                put(0x28, uStart + l * uWidth);
                put(0x2c, vStart + t * vHeight);
                put(0x30, (r - l) * uWidth);
                put(0x34, (b - t) * vHeight);
                // The sprite emitter at 14512C selects four independent RGBA
                // constants when both uniform-color flags are clear.
                g[0xc / 4] &= ~0x00ffff00u;
                for (unsigned corner = 0; corner < 4; ++corner) {
                    const unsigned color = 0x3c + corner * 16;
                    for (unsigned rgb = 0; rgb < 3; ++rgb)
                        put(color + 4 * rgb,
                            std::clamp(number(color + 4 * rgb) * frame.brightness, 0.f, 1.f));
                    // LayoutShader selects constants 0..3 from the unit-quad X and Y bits.
                    const unsigned vx = col + (corner & 1), vy = row + (corner >> 1);
                    if (sides > 1 && (vx == 0 || vy == 0 || vx == 3 || vy == 3))
                        put(color + 12, 0);
                }
            }
        saved.resize(bytes / 4);
        memory.ReadBlock(base, saved.data(), bytes);
        memory.WriteBlock(base, data.data(), bytes);
        saved_sp = sp;
        return base;
    }

    template <class Memory>
    U32 End(Memory& memory) {
        const U32 sp = std::exchange(saved_sp, 0u);
        if (sp)
            memory.WriteBlock(sp - static_cast<U32>(saved.size() * 4), saved.data(),
                              saved.size() * 4);
        return sp;
    }
};
}
