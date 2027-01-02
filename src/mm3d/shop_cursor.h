// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <optional>
#include <utility>
#include "mm3d/guest_addresses.h"
#include "mm3d/guest_layout.h"
#include "mm3d/ui_layout.h"

namespace MM3D::ShopCursor {

using U32 = std::uint32_t;
using U64 = std::uint64_t;
using Vec = std::array<float, 3>;
constexpr U32 Draw = 0x3b7460, FirstSVC = 0xfffbc0;

// The four keeper implementations share one bracket drawer, but keep their
// shelves and selected slot at different offsets. Multiple outfits share a shelf.
struct Shelf {
    U32 action, keeper, browse, second_browse, slots, count, selected, models, anchor, axes_pc,
        y_pc, play_reg;
};

constexpr std::array<Shelf, 4> Shelves{{
    {0x474, 0x32ec94, 0x3dc1e0, 0x40c0b4, 0x4e0, 8, 0x52e, 0xd04, 0xd1c, 0x3feb94, 0x3febac, 5},
    {0x284, 0x3b4d74, 0x468024, 0, 0xbf4, 3, 0xc2e, 0xcdc, 0xcf4, 0x45c470, 0x45c488, 5},
    {0x2dc, 0x31ff7c, 0x425594, 0, 0xaa0, 4, 0xa89, 0xb60, 0xb78, 0x398cec, 0x398cf8, 8},
    {0x1f8, 0x2bb4c4, 0x3b5d3c, 0, 0xf84, 3, 0xf90, 0x1074, 0x108c, 0x3aa05c, 0x3aa070, 7},
}};

constexpr std::array<std::pair<U32, unsigned>, 7> DrawCalls{{
    {0x52aa40, 0},
    {0x52d11c, 0},
    {0x245ef8, 1},
    {0x2477c8, 1},
    {0x545f64, 1},
    {0x398a3c, 2},
    {0x3a9efc, 3},
}};

inline U32 Instruction(U32 pc, U32 word) {
    if (pc == 0x3b763c && word == 0xe7970104)
        return 0xef000000 | (FirstSVC + 9);
    if (pc == Draw && word == 0xe3530000)
        return 0xef000000 | FirstSVC;
    for (unsigned i = 0; i < Shelves.size(); ++i) {
        const auto& s = Shelves[i];
        for (unsigned y = 0; y < 2; ++y)
            if (pc == (y ? s.y_pc : s.axes_pc) && word == (0xed900a1a | (s.play_reg << 16) | y))
                return 0xef000000 | (FirstSVC + 1 + 2 * i + y);
    }
    return word;
}

template <class Memory>
bool Matches(Memory& memory) {
    if (memory.Read(Draw + 4) != 0x012fff1e || memory.Read(0x3b763c) != 0xe7970104 ||
        memory.Read(0x3b7640) != 0xebf91d18 || memory.Read(0x3b7654) != 0xe3540004)
        return false;
    for (const auto& call : DrawCalls) {
        const auto pc = call.first;
        if (memory.Read(pc) != (0xeb000000 | (((Draw - pc - 8) >> 2) & 0xffffff)))
            return false;
    }
    for (const auto& s : Shelves)
        if (memory.Read(s.axes_pc) != (0xed900a1a | (s.play_reg << 16)) ||
            memory.Read(s.y_pc) != (0xed900a1b | (s.play_reg << 16)))
            return false;
    return true;
}

inline bool Pointer(U32 p) {
    return p >= 0x08000000 && p < 0x3fffe000 && !(p & 3);
}

template <class Memory>
std::optional<Vec> Vector(Memory& memory, U32 at) {
    Vec v;
    for (unsigned i = 0; i < 3; ++i) {
        const auto word = memory.Read(at + 4 * i);
        if (!word)
            return {};
        v[i] = std::bit_cast<float>(*word);
        if (!std::isfinite(v[i]))
            return {};
    }
    return v;
}

inline std::optional<Vec> TowardsEye(Vec point, const Vec& eye, float distance) {
    Vec d;
    for (unsigned i = 0; i < 3; ++i)
        d[i] = eye[i] - point[i];
    const float length = std::hypot(d[0], d[1], d[2]);
    if (!std::isfinite(length) || length <= distance)
        return {};
    for (unsigned i = 0; i < 3; ++i)
        point[i] += distance * (d[i] / length);
    return point;
}

struct Step {
    U64 frame{};
    U32 generation{};
    Vec center{}, previous{};
    U32 models{};
    float phase{1.f};
    std::array<std::optional<std::array<float, 12>>, 4> matrices{};
    std::optional<U64> submitted;
};

inline std::mutex step_mutex;
inline std::array<std::optional<Step>, 4> steps{};
inline std::atomic<U64> last_step{~U64{}};

inline bool Recent(U64 frame) {
    const auto last = last_step.load(std::memory_order_relaxed);
    return last != ~U64{} && (last >= frame || frame - last == 1) &&
           (frame >= last || last - frame <= 2);
}

template <class Memory>
void CaptureMatrix(Memory& memory, U32 models, U32 part, U32 address, U64 frame) {
    if (part >= 4 || last_step.load(std::memory_order_relaxed) != frame)
        return;
    std::scoped_lock lock(step_mutex);
    auto& step = steps[frame % steps.size()];
    if (!step || step->frame != frame || step->models != models)
        return;
    std::array<float, 12> matrix;
    for (unsigned i = 0; i < matrix.size(); ++i) {
        auto word = memory.Read(address + 4 * i);
        if (!word)
            return;
        matrix[i] = std::bit_cast<float>(*word);
        if (!std::isfinite(matrix[i]))
            return;
    }
    step->matrices[part] = matrix;
}

// h_cursor.cmb has one identity-bind bone. Its submitted matrix is the
// bracket's authored world matrix transformed by the current view.
template <class Matrix>
bool MatchesWorld(const Step& step, const Matrix& world) {
    for (const auto& m : step.matrices) {
        if (!m)
            continue;
        bool match = true;
        for (unsigned i = 0; i < 12; ++i) {
            const double expected = (*m)[i];
            match &= std::abs(world[i / 4][i % 4] - expected) <
                     (i % 4 == 3 ? .08 : .0005) + std::abs(expected) * .00003;
        }
        if (match)
            return true;
    }
    return false;
}

// A command list can reach the renderer on either side of the top-screen swap.
// Bind a change to the first matching submission so it cannot repeat next frame.
struct Displacement {
    Vec world;
    float phase;
};

template <class Matrix>
std::optional<Displacement> Resolve(U64 frame, U32 generation, const Matrix& world) {
    std::scoped_lock lock(step_mutex);
    for (unsigned age = 0; age <= 1 && age <= frame; ++age) {
        auto& step = steps[(frame - age) % steps.size()];
        if (!step || step->frame != frame - age || step->generation != generation ||
            (step->submitted && *step->submitted != frame) || !MatchesWorld(*step, world))
            continue;
        step->submitted = frame;
        Vec delta;
        for (unsigned i = 0; i < 3; ++i)
            delta[i] = step->previous[i] - step->center[i];
        return Displacement{delta, step->phase};
    }
    return {};
}

// Input and native callbacks use emulated ticks so pauses and host stalls
// cannot move a press to a different presentation phase.
struct Navigation {
    U32 actor{}, play{}, action{}, item{}, directions{}, pending{}, tap{}, digital{};
    unsigned kind{};
    U64 frame{}, tick{}, press_tick{}, sampled_press{}, previous_press{};
    Vec center{};

    template <class Memory>
    bool Active(Memory& memory, U64 current) const {
        return actor && current >= frame && current - frame <= 1 &&
               memory.Read(actor + Shelves[kind].action) == action &&
               memory.Read(GuestAddress::CurrentPagePointer).value_or(0) != 0 &&
               memory.Read(GuestAddress::CurrentPagePointer) ==
                   memory.Read(GuestAddress::GameplayPagePointer) &&
               memory.Read(play + PlayField::MainCamera + CamField::Game) == play &&
               memory.Read(memory.Read(GuestAddress::UiContextPointer).value_or(0) + UiField::Game) ==
                   play;
    }

    template <class Memory, class Axis>
    void Poll(Memory& memory, U32& buttons, Axis& x, Axis& y, U64 current, U64 now) {
        if (!actor)
            return;
        if (!Active(memory, current) || now < tick) {
            *this = {};
            return;
        }
        const auto held = buttons & 0xf0;
        digital = held;
        const U32 movement = (held & 0x30 ? held & 0x30
                              : x > 65    ? 0x10
                              : x < -65   ? 0x20
                                          : 0) |
                             (held & 0xc0 ? held & 0xc0
                              : y > 65    ? 0x40
                              : y < -65   ? 0x80
                                          : 0);
        if (buttons & 0xf) {
            pending = 0;
            press_tick = 0;
        } else if (movement & ~directions) {
            pending = movement;
            press_tick = now;
        }
        directions = movement;
        // Send the keeper's textbox real Circle Pad directions as well. This
        // lets the shared choice handler consume up/down and suppresses form shortcuts.
        if (held & 0x30)
            x = 154 * (int(bool(held & 0x10)) - int(bool(held & 0x20)));
        if (held & 0xc0)
            y = 154 * (int(bool(held & 0x40)) - int(bool(held & 0x80)));
        if (held & 0x30)
            buttons = (buttons & ~0x30000000u) | (x > 0 ? 0x10000000u : x < 0 ? 0x20000000u : 0);
        if (held & 0xc0)
            buttons = (buttons & ~0xc0000000u) | (y > 0 ? 0x40000000u : y < 0 ? 0x80000000u : 0);
        buttons &= ~0xf0u;
    }

    template <class Memory>
    U32 Axis(Memory& memory, unsigned owner, bool y, U32 a, U32 game, U64 current) {
        auto native = memory.Read(game + (y ? 0x6c : 0x68)).value_or(0);
        if (owner != kind || a != actor || game != play || !Active(memory, current))
            return native;
        if (!y) {
            tap = pending;
            previous_press = sampled_press;
            sampled_press = tap ? press_tick : 0;
            pending = 0;
        }
        const U32 positive = y ? 0x40 : 0x10, negative = y ? 0x80 : 0x20;
        const auto pressed = tap & (positive | negative);
        // Bridge a tap released between polls or a fresh D-pad edge after
        // the native pad read. Subsequent ticks use the ordinary repeat accumulator.
        if (pressed &&
            ((digital & (positive | negative)) || !(directions & (positive | negative))) &&
            std::abs(std::bit_cast<float>(native)) <= 30.f)
            return std::bit_cast<U32>(
                60.f * (int(bool(pressed & positive)) - int(bool(pressed & negative))));
        return native;
    }

    template <class Memory, class Registers>
    void Drawn(Memory& memory, const Registers& regs, U64 current, U32 generation, U64 now) {
        const auto call = std::find_if(DrawCalls.begin(), DrawCalls.end(),
                                       [&](auto site) { return site.first + 4 == regs[14]; });
        if (call == DrawCalls.end())
            return;
        const auto& s = Shelves[call->second];
        const U32 a = regs[4], game = regs[0];
        if (!Pointer(a) || !Pointer(game) || regs[1] != a + s.models || regs[2] != a + s.anchor)
            return;
        const auto state = memory.Read(a + s.action).value_or(0);
        const bool browsing = regs[3] && state && (state == s.browse || state == s.second_browse);
        const bool keeper = !regs[3] && state == s.keeper;
        if (!browsing && !keeper) {
            if (actor == a)
                *this = {};
            return;
        }
        if (actor != a || play != game || action != state || current < frame ||
            current - frame > 1 || now < tick)
            *this = {};
        const U64 before = tick, prev_frame = frame;
        actor = a;
        play = game;
        action = state;
        kind = call->second;
        frame = current;
        tick = now;
        if (!browsing) {
            item = 0;
            return;
        }
        const U32 slot =
            (memory.Read(a + (s.selected & ~3u)).value_or(~0u) >> ((s.selected & 3) * 8)) & 255;
        const U32 selected = slot < s.count ? memory.Read(a + s.slots + 4 * slot).value_or(0) : 0;
        const auto eye = Vector(memory, game + 0x220),
                   pos = Pointer(selected) ? Vector(memory, selected + 0x3c) : std::nullopt;
        if (!pos || !eye) {
            item = 0;
            return;
        }
        const auto anchor = TowardsEye(*pos, *eye, 10.f);
        const auto drawn = anchor ? TowardsEye(*anchor, *eye, 7.f) : std::nullopt;
        if (!drawn) {
            item = 0;
            return;
        }
        if (item && selected != item && prev_frame + 1 == current) {
            // Each shelf positions the brackets BEFORE changing slots. Bring
            // just the draw anchor forward to the item the game actually accepted.
            for (unsigned i = 0; i < 3; ++i)
                memory.Write(a + s.anchor + i * 4, std::bit_cast<U32>((*anchor)[i]));
            Step change{current, generation, *drawn, center, regs[1]};
            // The Curiosity Shop dispatches its action before accumulating
            // this tick's axes. Its accepted direction came from the prior sample.
            const U64 press = kind == 2 ? previous_press : sampled_press;
            if (press && now > before && press <= now)
                change.phase = press <= before ? 0.f : float(press - before) / float(now - before);
            std::scoped_lock lock(step_mutex);
            steps[current % steps.size()] = change;
            last_step = current;
        }
        center = *drawn;
        item = selected;
    }
};

inline std::mutex input_mutex;
inline Navigation input;

inline void Reset() {
    std::scoped_lock lock(input_mutex, step_mutex);
    input = {};
    steps = {};
    last_step = ~U64{};
}
}
