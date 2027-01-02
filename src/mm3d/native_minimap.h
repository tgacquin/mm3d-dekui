// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/guest_addresses.h"
#include "mm3d/guest_layout.h"
#include "mm3d/hud_adjustments.h"
#include "mm3d/dialogue_scale.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace MM3D::NativeMinimap {

using U32 = std::uint32_t;
// Supplied Restoration + HD HUD v110. See MINIMAP-HANDOFF.md for binary evidence.
constexpr U32 Before = 0x59b344, After = 0x59b34c;
constexpr U32 BeforeSVC = 0xfffffc, AfterSVC = 0xfffffd;
constexpr U32 Manager = 0x71b000, Capacity = 0x180;
inline std::atomic<float> right_margin{8.f}, bottom_margin{8.f};
inline std::atomic<unsigned> moved_quads{0};
inline std::atomic<unsigned> status{0}; // 0 awaiting hook, 1 inactive, 2 moved, 3 rejected

inline U32 Instruction(U32 pc, U32 word) {
    if (pc == Before && word == 0xe320f000)
        return 0xef000000 | BeforeSVC;
    if (pc == After && word == 0xe5940038)
        return 0xef000000 | AfterSVC;
    return word;
}

template <class Memory>
bool CodeMatches(Memory& memory) {
    for (auto [at, value] :
         std::array<std::pair<U32, U32>, 8>{{{Before, 0xe320f000},
                                             {0x59b348, 0xebf41fc7},
                                             {After, 0xe5940038},
                                             {0x175c30, Manager},
                                             {0x1884a4, 0x727970},
                                             {0x36e294, GuestAddress::MinimapState},
                                             {0x2a3290, 0x6891ec},
                                             {0x36e6dc, 0xebfb3bba}}}) {
        if (memory.Read(at) != std::optional<U32>(value))
            return false;
    }
    return true;
}

constexpr U32 Count(unsigned q) {
    return Manager + 0x14 + q * 4;
}

constexpr U32 Pointer(unsigned q, unsigned i) {
    return Manager + 0x578 + q * 0x600 + i * 4;
}

constexpr U32 Priority(unsigned q, unsigned i) {
    return Manager + 0x3578 + q * 0x600 + i * 4;
}

// Restoration advances item_button_g and action_button_g together, including
// the extra button-only fade at 0x7d41cc. Read the group before individual
// button availability, so an empty or disabled slot cannot dim other HUD art.
template <class Memory>
float ButtonGroupOpacity(Memory& memory) {
    if (memory.Read(0x7cff70) != 0x7f8100u || memory.Read(0x7d3e38) != 0xe58501f0u)
        return 1.f;
    const U32 pane = memory.Read(0x7f82f4).value_or(0);
    if (pane < 0x100000 || pane > 0x3ffffec0 || (pane & 3) ||
        !DialogueScale::Name(memory, memory.Read(pane + 0x10).value_or(0), "item_button_g"))
        return 1.f;
    const auto alpha = memory.Read(pane + 0x80), flags = memory.Read(pane + 0x84);
    if (!alpha || !flags)
        return 1.f;
    const float a = std::bit_cast<float>(*alpha);
    if (!(a >= 0 && a <= 1))
        return 1.f;
    return (*flags & 1) ? a : 0.f;
}

// Restoration Hud2 starts at 0x7f8104; heart_group is at +0x1fc.
// Verified by the heart_g lookup/store at 0x7d3e68..0x7d3e90.
// Widget::pos is +0x3c: color alpha +0x80, visibility flags +0x84.
template <class Memory>
float HeartsOpacity(Memory& memory) {
    if (memory.Read(0x7cff70) != std::optional<U32>(0x7f8100) ||
        memory.Read(0x7d3e90) != std::optional<U32>(0xe58501fc))
        return 1.f;
    auto widget = memory.Read(0x7f8300);
    const auto valid = [](U32 p) { return p >= 0x100000 && p < 0x3fffff00 && !(p & 3); };
    if (!widget || !valid(*widget))
        return 1.f;
    auto name = memory.Read(*widget + 0x10);
    if (!name || *name < 0x100000 || *name >= 0x3ffffff8 ||
        memory.Read(*name) != std::optional<U32>(0x72616568) ||
        memory.Read(*name + 4) != std::optional<U32>(0x00675f74))
        return 1.f;
    float opacity = 1.f;
    // Include ancestor visibility/opacity so screen transition fades are respected too.
    for (unsigned depth = 0; depth < 32; ++depth) {
        auto alpha = memory.Read(*widget + 0x80), flags = memory.Read(*widget + 0x84),
             parent = memory.Read(*widget + 8);
        if (!alpha || !flags || !parent)
            return 1.f;
        const float a = std::bit_cast<float>(*alpha);
        if (!std::isfinite(a) || a < 0.f || a > 1.f)
            return 1.f;
        if (!(*flags & 1))
            return 0.f;
        // These sibling groups already share any parent/screen fade.
        opacity *= depth == 0 ? std::min(a, ButtonGroupOpacity(memory)) : a;
        if (!*parent)
            return opacity;
        if (!valid(*parent) || *parent == *widget)
            return 1.f;
        widget = parent;
    }
    return 1.f;
}

struct Entry {
    U32 object, priority;
};

struct Placement {
    U32 background;
    float x, y, scale, opacity;
};

struct Hook {
    std::optional<Placement> placement;
    bool armed = false;
    bool suppress_draw = false;
    U32 owner = 0;
    U32 notice_game = 0;
    std::optional<std::array<U32, 2>> player_xy;
    std::optional<std::array<U32, 5>> radar_identity;
    float notice_opacity = 1.f;

    void UpdateNoticeFade(U32 game, float step) {
        if (game != notice_game)
            notice_opacity = 1.f;
        notice_game = game;
        notice_opacity = std::clamp(notice_opacity + step, 0.f, 1.f);
    }

    std::vector<Entry> before;
    std::vector<std::pair<U32, U32>> zoom_restore;

    template <class Memory>
    void RestoreZoom(Memory& memory) {
        player_xy.reset();
        for (auto [at, bits] : zoom_restore)
            memory.Write(at, bits);
        zoom_restore.clear();
    }

    template <class Memory>
    void SmallGameplayMap(Memory& memory, U32 game) {
        // Native map mode3 uses overview resource, overview scale+20, and
        // header's signed center at+C/+E (original1AE848). The geometry builder
        // also reads cached rotation at +28 independently of the mode byte.
        // Clear it for this draw, then restore the Maps screen's state.
        if (memory.Read(0x36e2a0) != std::optional<U32>(GuestAddress::SettingsBase))
            return;
        constexpr U32 state = GuestAddress::MinimapState,
                      mode_word = GuestAddress::MotionAndMapMode;
        auto mode = memory.Read(mode_word), header = memory.Read(state),
             small = memory.Read(state + 0x20);
        if (!mode || !header || !small || (*mode >> 24) < 1 || (*mode >> 24) > 3 ||
            *header < 0x100000 || *header >= 0x3fffffe0 || (*header & 3))
            return;
        auto center = memory.Read(*header + 0xc);
        if (!center)
            return;
        const float scale = std::bit_cast<float>(*small);
        if (!std::isfinite(scale) || scale <= 0 || scale > 10000)
            return;
        // The player marker bypasses WorldToMap and reads cached +50/+52.
        // Rebuild those coordinates using the same overview transform, rather
        // than reusing the zoomed-mode anchor (160,180). Original 1AE848/1C0154.
        const auto valid = [](U32 p, U32 size) {
            return p >= 0x100000 && !(p & 3) && p < 0x40000000 - size;
        };
        if (!valid(game, 0xf0d8))
            return;
        auto actor = memory.Read(game + PlayField::Player), rooms = memory.Read(*header),
             count = memory.Read(*header + 4);
        auto floor = memory.Read(state + 0x54), yoffset = memory.Read(state + 0x5c),
             map_scale = memory.Read(*header + 0x10);
        auto special = memory.Read(game + 0xf0d4),
             marker = memory.Read(GuestAddress::MinimapMarkerStyle);
        if (!actor || !valid(*actor, 0x30) || !rooms || !count || !floor || !yoffset ||
            !map_scale || !special || !marker)
            return;
        const int room = static_cast<std::int8_t>(*floor & 255);
        if (room < 0 || unsigned(room) >= (*count & 255) || !valid(*rooms, 0x728 * (room + 1)))
            return;
        const auto record = *rooms + 0x728 * room;
        auto flags = memory.Read(record), fixed = memory.Read(record + 4),
             px = memory.Read(*actor + 0x24), pz = memory.Read(*actor + 0x2c);
        if (!flags || !fixed || !px || !pz)
            return;
        float x = std::bit_cast<float>(*px), z = std::bit_cast<float>(*pz);
        if (*flags & 8) {
            x = float(static_cast<std::int16_t>(*flags >> 16));
            z = float(static_cast<std::int16_t>(*fixed & 0xffff));
        } else if ((*special >> 16) & 255) {
            x *= 10.f;
            z *= 10.f;
        }
        const float factor = std::bit_cast<float>(*map_scale) * scale;
        const float mx = 160.f + (x - float(static_cast<std::int16_t>(*center & 0xffff))) * factor;
        const float my = 120.f + (z - float(static_cast<std::int16_t>(*center >> 16))) * factor +
                         float(static_cast<std::int8_t>((*yoffset >> 16) & 255));
        if (!std::isfinite(mx) || !std::isfinite(my) || mx < -32768.f || mx > 32767.f ||
            my < -32768.f || my > 32767.f)
            return;
        const U32 anchor = U32(static_cast<std::uint16_t>(static_cast<std::int16_t>(mx))) |
                           (U32(static_cast<std::uint16_t>(static_cast<std::int16_t>(my))) << 16);
        const std::array<std::pair<U32, U32>, 7> changes{
            {{state + 0x50, anchor},
             {GuestAddress::MinimapMarkerStyle, *marker & 0x00ffffff},
             {mode_word, (*mode & 0x00ffffff) | 0x03000000},
             {state + 0x1c, *small},
             {state + 0x28, std::bit_cast<U32>(0.f)},
             {state + 0x2c, std::bit_cast<U32>(float(static_cast<std::int16_t>(*center & 0xffff)))},
             {state + 0x30, std::bit_cast<U32>(float(static_cast<std::int16_t>(*center >> 16)))}}};
        for (auto [at, bits] : changes) {
            auto old = memory.Read(at);
            if (!old) {
                zoom_restore.clear();
                return;
            }
            zoom_restore.push_back({at, *old});
        }
        for (auto [at, bits] : changes)
            memory.Write(at, bits);
        player_xy = std::array{std::bit_cast<U32>(mx), std::bit_cast<U32>(my)};
    }

    template <class Memory>
    static bool Queue(Memory& memory, unsigned q, std::vector<Entry>& out) {
        out.clear();
        const auto count = memory.Read(Count(q));
        if (!count || *count > Capacity)
            return false;
        for (U32 i = 0; i < *count; ++i) {
            auto p = memory.Read(Pointer(q, i)), rank = memory.Read(Priority(q, i));
            if (!p || !rank || !*p)
                return false;
            out.push_back({*p, *rank});
        }
        return true;
    }

    template <class Memory>
    void Begin(Memory& memory, U32 screen, bool enabled, U32 game = 0, bool suppress = false) {
        RestoreZoom(memory);
        armed = false;
        if (game != notice_game)
            UpdateNoticeFade(game, 0.f);
        suppress_draw = suppress || notice_opacity == 0.f;
        moved_quads.store(0);
        status.store(1);
        owner = screen;
        if (enabled && Queue(memory, 6, before)) {
            armed = true;
            SmallGameplayMap(memory, game);
        }
    }

    template <class Memory>
    void End(Memory& memory, U32 screen, bool enabled, float scale, float opacity,
             float right_edge) {
        RestoreZoom(memory);
        placement.reset();
        radar_identity.reset();
        const bool run = std::exchange(armed, false) && owner == screen && enabled;
        if (!run)
            return;
        status.store(3);
        if (!std::isfinite(scale) || !std::isfinite(opacity))
            return;
        scale = std::max(scale, .0001f);
        opacity = std::clamp(opacity, 0.f, 1.f);
        opacity *= HeartsOpacity(memory) * HudAdjustments::Opacity() * notice_opacity;
        const float right = right_margin.load();
        const float bottom_inset = bottom_margin.load() + HudAdjustments::Bottom();
        if (!std::isfinite(right) || !std::isfinite(bottom_inset))
            return;
        std::vector<Entry> bottom, top, selected, retained;
        if (!Queue(memory, 6, bottom) || !Queue(memory, 4, top))
            return;
        auto map0 = memory.Read(0x6890ec), map1 = memory.Read(0x6890f0),
             radar = memory.Read(GuestAddress::MinimapRadar);
        if (!map0 || !map1 || !radar)
            return;
        // The original call priority-sorts the queue; compare entries, not array indices.
        auto unmatched = before;
        for (const auto& e : bottom) {
            auto old = std::find_if(unmatched.begin(), unmatched.end(), [&](const Entry& v) {
                return v.object == e.object && v.priority == e.priority;
            });
            if (old != unmatched.end()) {
                unmatched.erase(old);
                retained.push_back(e);
                continue;
            }
            if (e.object != *map0 && e.object != *map1 && e.object != *radar)
                return;
            selected.push_back(e);
        }
        if (!unmatched.empty() || selected.empty() || selected.size() > 2 ||
            top.size() + selected.size() > Capacity)
            return;
        // Avoid preparing or transforming an object already referenced by another queue.
        for (const auto& e : selected) {
            for (unsigned q = 0; q < 8; ++q) {
                std::vector<Entry> entries;
                if (!Queue(memory, q, entries))
                    return;
                unsigned occurrences = 0;
                for (const auto& v : entries)
                    occurrences += v.object == e.object;
                if (occurrences != (q == 6 ? 1u : 0u))
                    return;
            }
        }
        if (HudAdjustments::hide_minimap || suppress_draw) {
            // A removed drawable never reaches the native prepare/draw routine
            // (retail 5E8B7C), which consumes its quad count at 5E8F84.
            // Discard those pending quads too, or the shared radar buffer keeps
            // small gameplay icons and appends them to the next full map draw.
            // Validate every selected object before changing either buffer/queue.
            for (const auto& e : selected) {
                if (e.object < 0x100000 || (e.object & 3) || e.object >= 0x3ffffc58)
                    return;
                const auto n = memory.Read(e.object + 0x2c8), cap = memory.Read(e.object + 0x2c4);
                if (!n || !cap || *n > *cap || *cap > 4096)
                    return;
            }
            for (const auto& e : selected)
                memory.Write(e.object + 0x2c8, 0);
            // Remove only this gameplay call's map/radar entries. Full map menus
            // use their own routing; unrelated lower-screen objects remain.
            for (unsigned i = 0; i < retained.size(); ++i) {
                memory.Write(Pointer(6, i), retained[i].object);
                memory.Write(Priority(6, i), retained[i].priority);
            }
            memory.Write(Count(6), static_cast<U32>(retained.size()));
            status.store(2);
            return;
        }

        // Stage all writes. A bad pointer/count leaves the original map untouched.
        std::vector<std::pair<U32, U32>> writes;
        unsigned total = 0;
        const auto valid = [](U32 p, U32 bytes) {
            return p >= 0x100000 && !(p & 3) && p < 0x40000000 && bytes <= 0x40000000 - p;
        };
        const auto change = [&](U32 at, float multiplier, float offset) {
            auto bits = memory.Read(at);
            if (!bits)
                return false;
            const float v = std::bit_cast<float>(*bits);
            const float result = v * multiplier + offset;
            if (!std::isfinite(v) || !std::isfinite(result))
                return false;
            writes.emplace_back(at, std::bit_cast<U32>(result));
            return true;
        };

        // Native quad preparation transforms the template corners at +2cc by
        // size and the per-quad rotation, then adds position. Position is not
        // necessarily a top-left corner (map/radar quads can be centered).
        // Use map geometry for the pivot; moving radar markers must not move it.
        const bool has_map = std::any_of(selected.begin(), selected.end(), [&](const Entry& e) {
            return e.object == *map0 || e.object == *map1;
        });
        float map_right = -1e9f, map_bottom = -1e9f;
        const auto number = [&](U32 at) -> std::optional<float> {
            auto bits = memory.Read(at);
            if (!bits)
                return {};
            const float v = std::bit_cast<float>(*bits);
            return std::isfinite(v) ? std::optional<float>(v) : std::nullopt;
        };
        for (const auto& e : selected) {
            if (e.object != *map0 && e.object != *map1)
                continue;
            if (!valid(e.object, 0x3a8))
                return;
            auto n = memory.Read(e.object + 0x2c8), pos = memory.Read(e.object + 0x2b8),
                 size = memory.Read(e.object + 0x2c0), rotation = memory.Read(e.object + 0x2bc);
            if (!n || !pos || !size || !rotation || !*n || *n > 4096 || !valid(*pos, *n * 12) ||
                !valid(*size, *n * 12) || !valid(*rotation, *n * 48))
                return;
            for (U32 i = 0; i < *n; ++i)
                for (U32 vertex = 0; vertex < 4; ++vertex) {
                    std::array<float, 3> point{};
                    for (U32 axis = 0; axis < 3; ++axis) {
                        auto v = number(e.object + 0x2cc + vertex * 12 + axis * 4),
                             s = number(*size + i * 12 + axis * 4);
                        if (!v || !s)
                            return;
                        point[axis] = *v * *s;
                    }
                    for (U32 axis = 0; axis < 2; ++axis) {
                        auto p = number(*pos + i * 12 + axis * 4);
                        if (!p)
                            return;
                        float edge = *p;
                        for (U32 component = 0; component < 3; ++component) {
                            auto r = number(*rotation + i * 48 + axis * 16 + component * 4);
                            if (!r)
                                return;
                            edge += *r * point[component];
                        }
                        if (!std::isfinite(edge))
                            return;
                        auto& maximum = axis ? map_bottom : map_right;
                        maximum = std::max(maximum, edge);
                    }
                }
        }
        const float local_scale = HudAdjustments::reference_overall.load() *
                                  HudAdjustments::LocalScale(HudAdjustments::Minimap);
        const float zoom = HudAdjustments::LayoutZoom();
        const float base_x = right_edge - right - 320.f * scale +
                             HudAdjustments::X(HudAdjustments::Minimap) +
                             HudAdjustments::HorizontalPadding(HudAdjustments::Minimap);
        const float base_y =
            240.f - bottom_inset - 240.f * scale + HudAdjustments::Y(HudAdjustments::Minimap);
        if (!has_map || map_right == -1e9f || map_bottom == -1e9f) {
            map_right = 240.f;
            map_bottom = 200.f;
        }
        const float pivot_weight = scale * (1 - local_scale);
        const float pivot_x = base_x + scale * map_right, pivot_y = base_y + scale * map_bottom;
        const auto zoom_x = [&](float x) { return x * zoom + pivot_x * (1 - zoom); };
        const auto zoom_y = [&](float y) { return y * zoom + pivot_y * (1 - zoom); };
        const float offset_x = zoom_x(base_x + map_right * pivot_weight);
        const float offset_y = zoom_y(base_y + map_bottom * pivot_weight);
        const float viewport_scale = scale;
        scale *= local_scale * zoom;
        for (const auto& e : selected) {
            if (!valid(e.object, 0x3a8))
                return;
            auto n = memory.Read(e.object + 0x2c8), cap = memory.Read(e.object + 0x2c4);
            auto pos = memory.Read(e.object + 0x2b8), size = memory.Read(e.object + 0x2c0),
                 color = memory.Read(e.object + 0x398);
            if (!n || !cap || !pos || !size || !color || *n > *cap || *n > 4096 ||
                !valid(*pos, *n * 12) || !valid(*size, *n * 12) ||
                (*color && !valid(*color, *n * 64)))
                return;
            for (U32 i = 0; i < *n; ++i) {
                if (!change(*pos + i * 12, scale, offset_x) ||
                    !change(*pos + i * 12 + 4, scale, offset_y) ||
                    !change(*size + i * 12, scale, 0) || !change(*size + i * 12 + 4, scale, 0))
                    return;
                if (*color)
                    for (U32 vertex = 0; vertex < 4; ++vertex)
                        if (!change(*color + i * 64 + vertex * 16 + 12, opacity, 0))
                            return;
            }
            total += *n;
        }
        for (const auto& e : selected)
            top.push_back(e);
        std::stable_sort(top.begin(), top.end(),
                         [](const Entry& a, const Entry& b) { return a.priority < b.priority; });
        // Ensure every destination is mapped before committing any geometry or queue edit.
        for (unsigned i = 0; i < top.size(); ++i)
            if (!memory.Read(Pointer(4, i)) || !memory.Read(Priority(4, i)))
                return;
        for (auto [at, value] : writes)
            memory.Write(at, value);
        const auto save = [&](unsigned q, const std::vector<Entry>& entries) {
            for (unsigned i = 0; i < entries.size(); ++i) {
                memory.Write(Pointer(q, i), entries[i].object);
                memory.Write(Priority(q, i), entries[i].priority);
            }
            memory.Write(Count(q), static_cast<U32>(entries.size()));
        };
        save(6, retained);
        save(4, top);
        if (has_map && total && opacity > 0 && valid(screen, 0x44)) {
            if (const auto layout = memory.Read(screen + 0x40); layout && valid(*layout, 0x16c))
                // Both HUD and minimap scaling pivot the paper around the fixed
                // viewport corner. Room geometry only anchors the artwork above it.
                placement = Placement{*layout, base_x + 240.f * (viewport_scale - scale),
                                      base_y + 200.f * (viewport_scale - scale), scale, opacity};
        }
        if (opacity > 0 && std::any_of(selected.begin(), selected.end(),
                                       [&](const Entry& e) { return e.object == *radar; })) {
            const auto scene = memory.Read(notice_game + PlayField::SceneWord),
                       resource = memory.Read(GuestAddress::MinimapState),
                       room = memory.Read(GuestAddress::MinimapRoom);
            if (notice_game && scene && resource && room)
                radar_identity =
                    std::array{notice_game, *scene & 0xffffu, *resource, *room & 0xffffu, *radar};
        }
        moved_quads.store(total);
        status.store(2);
    }
};
}
