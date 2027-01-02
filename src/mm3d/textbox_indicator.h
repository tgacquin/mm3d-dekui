// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/guest_addresses.h"
#include "mm3d/guest_layout.h"
#include "mm3d/region.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <optional>
#include "mm3d/ui_layout.h"

namespace MM3D::TextboxIndicator {

using U32 = std::uint32_t;

struct Options {
    bool stable = false, spring = true;
    float stable_y = 0, scale = 1.1f, small = .63f, big = 1.23f, speed = 1.f;
    float japanese_y_offset = 0.f;
};

inline std::mutex options_mutex;
inline Options options;

inline void Set(const Options& value) {
    std::scoped_lock lock(options_mutex);
    options = value;
}

inline Options Get() {
    std::scoped_lock lock(options_mutex);
    return options;
}

inline float Ease(float x) {
    x = std::clamp(x, 0.f, 1.f);
    return x * x * (3.f - 2.f * x);
}

inline std::array<float, 2> Spring(float t, const Options& s) {
    if (t < .25f) {
        const float v = std::lerp(1.f, s.small, Ease(t / .25f));
        return {v, v};
    }
    if (t < .65f) {
        const float u = Ease((t - .25f) / .4f);
        return {std::lerp(s.small, 1.f, u), std::lerp(s.small, s.big, u)};
    }
    return {1.f, std::lerp(s.big, 1.f, Ease((t - .65f) / .35f))};
}

// LayoutBase's local render parameters, from position through the dirty/default
// flags. No pointers, animation players, parent transforms or input state.
using Pane = std::array<U32, 20>;

template <class Memory>
bool ReadPane(Memory& memory, U32 node, Pane& p) {
    for (unsigned i = 0; i < p.size(); ++i) {
        const auto value = memory.Read(node + 0x8c + 4 * i);
        if (!value)
            return false;
        p[i] = *value;
    }
    return true;
}

template <class Memory>
void WriteChanges(Memory& memory, U32 node, const Pane& from, const Pane& to) {
    for (unsigned i = 0; i < to.size(); ++i)
        if (from[i] != to[i])
            memory.Write(node + 0x8c + 4 * i, to[i]);
}

struct Draw {
    U32 node = 0, face = 0;
    Pane original{}, adjusted{}, original_face{}, adjusted_face{};

    template <class Memory>
    void Restore(Memory& memory) const {
        if (face)
            WriteChanges(memory, face, adjusted_face, original_face);
        if (node)
            WriteChanges(memory, node, adjusted, original);
    }
};

// The renderer checks local visibility again after the layout calculation.
struct RenderEdits {
    struct Word {
        U32 address, value;
    };

    std::array<Word, 3> words{};
    unsigned count = 0;

    template <class Memory>
    void SetWord(Memory& memory, U32 at, U32 old, U32 value) {
        if (old != value) {
            words[count++] = {at, old};
            memory.Write(at, value);
        }
    }

    template <class Memory>
    void Restore(Memory& memory) const {
        for (unsigned i = count; i > 0; --i)
            memory.Write(words[i - 1].address, words[i - 1].value);
    }
};

struct State {
    static constexpr std::int64_t Fade = 80000;
    U32 layout = 0, node = 0, face = 0, play = 0, scene = 0, message = 0, page = 0;
    std::int64_t last = 0, ready_since = -1, press = -1, duration = 180000;
    bool armed = false, retained = false, consumed = false;
    float alpha = 1;
    Pane waiting{}, waiting_face{}, outgoing{}, outgoing_face{};

    void Press(U32 window, std::int64_t now, const Options& s) {
        if (window != layout || !armed || !s.spring || now < last || now - last > 200000)
            return;
        outgoing = waiting;
        outgoing_face = waiting_face;
        press = now;
        duration = std::lround(180000.f / std::clamp(s.speed, .25f, 3.f));
        armed = false;
        consumed = true;
        ready_since = -1;
    }

    template <class Memory>
    void Render(Memory& memory, RenderEdits& edits, U32 window, std::int64_t now) const {
        if (window != layout || !layout || (!retained && alpha == 1) || now < last ||
            now - last > 200000 || !Get().spring ||
            memory.Read(GuestAddress::MessageWindowPointer) != window ||
            memory.Read(window + 0x310) != face || memory.Read(face + 8) != node ||
            memory.Read(window + MessageField::Game) != play ||
            (memory.Read(play + PlayField::SceneWord).value_or(~0u) & 65535) != scene)
            return;
        const auto parent_flags = memory.Read(node + PaneField::Flags),
                   flags = memory.Read(face + PaneField::Flags),
                   opacity = memory.Read(face + PaneField::Alpha);
        if (!parent_flags || !flags || !opacity)
            return;
        if (retained) {
            edits.SetWord(memory, node + PaneField::Flags, *parent_flags, *parent_flags | 1u);
            edits.SetWord(memory, face + PaneField::Flags, *flags, *flags | 1u);
        }
        const float native = std::bit_cast<float>(*opacity);
        if (std::isfinite(native))
            edits.SetWord(memory, face + PaneField::Alpha, *opacity,
                          std::bit_cast<U32>(native * alpha));
    }

    template <class Memory>
    void Prepare(Memory& memory, Draw& draw, U32 window, U32 icon, U32 artwork, std::int64_t now,
                 float x, float y, U32 plate = 0, float native_plate_x = 1.f) {
        if (!ReadPane(memory, icon, draw.original))
            return;
        draw.node = icon;
        draw.adjusted = draw.original;
        const auto s = Get();
        std::array<float, 2> stretch{1, 1};
        if (!s.spring) {
            *this = {};
        } else if (memory.Read(GuestAddress::MessageWindowPointer) == window) {
            const U32 game = memory.Read(window + MessageField::Game).value_or(0);
            const auto room = game ? memory.Read(game + PlayField::SceneWord) : std::optional<U32>{};
            const U32 phase = memory.Read(window + MessageField::Phase).value_or(0);
            const auto id = memory.Read(window + MessageField::Id),
                       index = memory.Read(window + MessageField::PageIndex);
            // Both pairs start keyWait on the native waitIcon. The second pair
            // lets the dialogue script decide when to continue.
            const bool waiting_phase = phase == 4 || phase == 5 || phase == 7 || phase == 8;
            const bool changed = id && index && (*id != message || *index != page);
            const bool handoff = (phase == 1 || phase == 2 || phase == 19) && window == layout &&
                                 (press >= 0 || (armed && changed));
            // An accepted advance may also start the native dismissal track.
            // Its parent continues to control the lifetime and opacity of the box.
            const bool dismissing = phase >= 13 && phase <= 16;
            const bool clicked = dismissing && armed && game &&
                                 (memory.Read(game + PlayField::PressedButtons).value_or(0) & 3);
            const bool closing_tail =
                dismissing && (clicked || (press >= 0 && now < press + duration + Fade));
            if (!artwork || memory.Read(window + 0x310) != artwork ||
                memory.Read(artwork + 8) != icon || !room || !id || !index ||
                (!handoff && !closing_tail && phase != 3 && !waiting_phase) ||
                !ReadPane(memory, artwork, draw.original_face)) {
                *this = {};
            } else {
                if (window != layout || node != icon || face != artwork || game != play ||
                    (*room & 65535) != scene || now < last || now - last > 200000) {
                    *this = {};
                    layout = window;
                    node = icon;
                    face = artwork;
                    play = game;
                    scene = *room & 65535;
                }
                const bool ready =
                    waiting_phase && (draw.original[18] & 1) && (draw.original_face[18] & 1);
                // A chained message can replace the page between two layout calculations.
                if (phase == 3 || changed || clicked)
                    Press(window, now, s);
                // Layout may run again on the old page between the input callback
                // and the page callback. One physical advance gets one spring.
                if (!waiting_phase || changed)
                    consumed = false;
                last = now;
                message = *id;
                page = *index;
                if (ready) {
                    if (ready_since < 0)
                        ready_since = now;
                    waiting = draw.original;
                    waiting_face = draw.original_face;
                    armed = !consumed;
                } else {
                    ready_since = -1;
                    // The native track can hide the pane before the callback
                    // advances this page. Keep its last visible pose armed.
                    if (!waiting_phase || changed)
                        armed = false;
                }
                const auto fade_end = press + duration + Fade;
                retained = press >= 0 && now < fade_end;
                if (retained) {
                    const auto elapsed = now - press;
                    stretch = Spring(float(elapsed) / duration, s);
                    alpha = 1 - Ease(float(elapsed - duration) / Fade);
                    draw.adjusted = outgoing;
                    draw.face = artwork;
                    draw.adjusted_face = outgoing_face;
                    // Recalculate the cached matrix, UV and tint even if the native
                    // hidden pose was already clean on this tick.
                    draw.adjusted[18] |= 0x07ffff00;
                    draw.adjusted_face[18] |= 0x07ffff00;
                    WriteChanges(memory, artwork, draw.original_face, draw.adjusted_face);
                } else {
                    const auto start = press < 0 ? ready_since : std::max(ready_since, fade_end);
                    alpha = ready ? Ease(float(now - start) / Fade) : 0;
                    if (!ready || alpha == 1)
                        press = -1;
                }
            }
        }

        // keyWait animates the local Y from 3 to 5 and back.
        auto& p = draw.adjusted;
        const float py = s.stable ? 3.f + s.stable_y : std::bit_cast<float>(p[1]);
        const auto set = [&](unsigned i, float value, U32 flag, float neutral) {
            if (!std::isfinite(value))
                return;
            p[i] = std::bit_cast<U32>(value);
            p[18] |= flag;
            p[19] = (p[19] & ~flag) | (value == neutral ? flag : 0);
        };
        std::array<float, 2> position{std::bit_cast<float>(p[0]) + x, py + y};
        if (Region::active_title.load(std::memory_order_relaxed) == Region::Japan)
            position[1] += s.japanese_y_offset;
        // Only the plate receives the textbox open/close scale track. The
        // waitIcon lives under its sibling front, so express the plate pivot
        // in front coordinates before applying that track to the stable pose.
        if (s.stable && plate) {
            const U32 front = memory.Read(icon + 8).value_or(0);
            const auto parent = memory.Read(plate + 8);
            if (front && parent && *parent && memory.Read(front + 8) == parent) {
                for (unsigned axis = 0; axis < 2; ++axis) {
                    const U32 offset = 4 * axis;
                    const auto plate_pos = memory.Read(plate + 0x8c + offset),
                               front_pos = memory.Read(front + 0x8c + offset);
                    const auto front_scale = memory.Read(front + 0x98 + offset),
                               plate_scale = memory.Read(plate + 0x98 + offset);
                    if (!plate_pos || !front_pos || !front_scale || !plate_scale)
                        continue;
                    const float parent_scale = std::bit_cast<float>(*front_scale);
                    const float factor = axis ? std::bit_cast<float>(*plate_scale) : native_plate_x;
                    if (factor == 1 || parent_scale == 0 || !std::isfinite(factor))
                        continue;
                    const float pivot =
                        (std::bit_cast<float>(*plate_pos) - std::bit_cast<float>(*front_pos)) /
                        parent_scale;
                    if (!std::isfinite(pivot))
                        continue;
                    position[axis] = pivot + (position[axis] - pivot) * factor;
                    stretch[axis] *= factor;
                }
            }
        }
        set(0, position[0], 0x100, 0);
        set(1, position[1], 0x200, 0);
        set(3, std::bit_cast<float>(p[3]) * s.scale * stretch[0], 0x800, 1);
        set(4, std::bit_cast<float>(p[4]) * s.scale * stretch[1], 0x1000, 1);
        WriteChanges(memory, icon, draw.original, p);
    }
};
}
