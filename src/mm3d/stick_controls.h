// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <atomic>
#include <cstdint>
#include "mm3d/guest_addresses.h"
#include "mm3d/minimap_shortcut.h"
#include "mm3d/third_person_aim.h"

namespace MM3D::StickControls {

using U32 = std::uint32_t;
inline std::atomic<bool> enabled{false}, shoulder_fire{false};
inline std::atomic<bool> controller_deadzones_only{false};
inline std::atomic<U32> revision{}, host_buttons{}, host_pressed{};
constexpr U32 Left = 1, Right = 2, RButton = 0x100, ZL = 0x4000, ZR = 0x8000;

inline void Configure(bool on) {
    if (enabled.exchange(on) != on) {
        host_pressed = 0;
        ++revision;
    }
}

// Stored HUD layouts describe physical positions. Swap only the two item
// groups at draw/edit time, leaving installed offsets and all presets intact.
inline unsigned ItemLayoutIndex(unsigned index, unsigned first) {
    return enabled.load() && (index == first || index == first + 1) ? first + 1 - (index - first)
                                                                    : index;
}

// Latch short physical clicks between guest frames. These are host-only inputs,
// never additional bits in the emulated 3DS HID/IR shared memory.
inline void Publish(U32 buttons) {
    buttons &= Left | Right;
    const U32 old = host_buttons.exchange(buttons);
    host_pressed.fetch_or(buttons & ~old);
}

constexpr U32 PadPC = 0x7cfbc0, PadWord = 0xe1c520b0, PadSVC = 0xfffc86;
constexpr U32 MapPC = MinimapShortcut::RoutePC, MapWord = MinimapShortcut::RouteWord,
              MapSVC = 0xfffc87;
constexpr U32 FirePC = 0x7cfbf0, FireWord = 0xe1d530b0, FireSVC = 0xfffc88;
constexpr U32 FinTargetPC = 0x204b98, FinTargetWord = 0xe59809cc, FinTargetSVC = 0xfffc8a;
constexpr U32 FinCatchPC = 0x22c26c, FinCatchWord = 0xe5900258, FinCatchSVC = 0xfffc8b;
constexpr U32 FinHoldPC = 0x240c5c, FinHoldWord = 0xe3a00000, FinHoldSVC = 0xfffc8c;
constexpr U32 CancelFins = 0x240c90;
constexpr U32 CatchReadyCall = 0x23dc70;
constexpr U32 State = 0x72a000, Scratch = 0x7f80fc;
// The pad reader filters both analog pairs before the game normalizes them.
// Intercept only this pair of calls, leaving the actual HID samples, digital
// direction flags, and calibration data untouched.
constexpr U32 DeadzonePC = 0x121ef8, DeadzoneWord = 0xe2842006, DeadzoneSVC = 0xfffc89;
constexpr U32 AfterFilters = 0x121f2c;

inline U32 Instruction(U32 pc, U32 word) {
    if (pc == DeadzonePC && word == DeadzoneWord)
        return 0xef000000 | DeadzoneSVC;
    if (pc == PadPC && word == PadWord)
        return 0xef000000 | PadSVC;
    if (pc == FinTargetPC && word == FinTargetWord)
        return 0xef000000 | FinTargetSVC;
    if (pc == FinCatchPC && word == FinCatchWord)
        return 0xef000000 | FinCatchSVC;
    if (pc == FinHoldPC && word == FinHoldWord)
        return 0xef000000 | FinHoldSVC;
    if (pc == FirePC && word == FireWord)
        return 0xef000000 | FireSVC;
    if (pc == MapPC && word == MapWord)
        return 0xef000000 | MapSVC;
    return word;
}

constexpr std::array<std::array<U32, 2>, 28> FinCode{{{FinTargetPC, FinTargetWord},
                                                      {0x204b9c, 0xe1d000bc},
                                                      {0x204ba0, 0xe3100c02},
                                                      {0x204ba4, 0x0a000054},
                                                      {0x204bd8, 0xe3821902},
                                                      {0x204bdc, 0xe3500000},
                                                      {0x204be0, 0xe5851db0},
                                                      {0x204be4, 0x0a000004},
                                                      {0x204c18, 0xe3812802},
                                                      {0x204cf8, 0xe1c703b6},
                                                      {FinHoldPC, FinHoldWord},
                                                      {FinHoldPC + 4, 0xe2845a11},
                                                      {CancelFins, 0xe59f111c},
                                                      {0x240c94, 0xe59f211c},
                                                      {0x240ca4, 0xebfec2c1},
                                                      {0x240db4, 0x11e2c},
                                                      {0x240db8, 0x224928},
                                                      {0x240d78, 0xe590025c},
                                                      {0x240d80, 0x1a000007},
                                                      {0x240dcc, ThirdPersonAim::ThrowFins},
                                                      {0x241308, ThirdPersonAim::FinsInFlight},
                                                      {0x2314d0, ThirdPersonAim::CatchFins},
                                                      {CatchReadyCall, 0xebffb96f},
                                                      {0x22c268, 0xe59f0148},
                                                      {FinCatchPC, FinCatchWord},
                                                      {0x22c274, 0x1a000008},
                                                      {0x22c3b8, 0x68d59c},
                                                      {0x22c3c8, ThirdPersonAim::RaiseFins}}};

template <class Memory>
bool FinCodeMatches(Memory& memory) {
    for (auto [at, word] : FinCode)
        if (memory.Read(at) != word)
            return false;
    return true;
}

template <class Memory>
bool CodeMatches(Memory& memory, U32 pc) {
    if ((pc == FinTargetPC || pc == FinCatchPC || pc == FinHoldPC) && !FinCodeMatches(memory))
        return false;
    if (pc == DeadzonePC) {
        constexpr std::array<U32, 14> filters{
            DeadzoneWord, 0xe2841004, 0xe58d0000, 0xe1d430f4, 0xe2850008, 0xeb006bea, 0xe1d400f2,
            0xe2842002,   0xe1a01004, 0xe58d0000, 0xe1d430f0, 0xe285002c, 0xeb006be3, 0xe59d0024};
        for (unsigned i = 0; i < filters.size(); ++i)
            if (memory.Read(DeadzonePC + 4 * i) != filters[i])
                return false;
        return memory.Read(0x116720) == 0xeb006075 && memory.Read(0x116748) == 0xeb00606d &&
               memory.Read(0x12e904) == 0xee001a10;
    }
    for (auto [start, size, expected] : std::array<std::array<U32, 3>, 2>{
             {{0x7cfba8, 0x1dc, 0xc9103e56}, {0x878430, 0x14, 0xdf590f7c}}}) {
        U32 hash = 2166136261u;
        for (U32 off = 0; off < size; off += 4) {
            const auto word = memory.Read(start + off);
            if (!word)
                return false;
            for (unsigned i = 0; i < 4; ++i)
                hash = (hash ^ ((*word >> (8 * i)) & 255)) * 16777619u;
        }
        if (hash != expected)
            return false;
    }
    if (memory.Read(0x7d1604) != 0xe59f0000u || memory.Read(0x7d1608) != 0xe12fff1eu ||
        memory.Read(0x7d160c) != 0x729000u)
        return false;
    return pc != MapPC || MinimapShortcut::CodeMatches(memory);
}

// The normalizer at 0x12e904 divides each axis by outer minus inner.
// Scale the full input into that range instead of discarding its center.
template <class Memory>
std::optional<U32> LinearStick(Memory& memory, U32 calibration, U32 axes) {
    const auto mode = memory.Read(calibration + 12).value_or(~0u) & 255;
    if (mode > 1)
        return {};
    const auto inner_word = memory.Read(calibration);
    const auto outer_word = memory.Read(calibration + (mode ? 8 : 4));
    if (!inner_word || !outer_word)
        return {};
    const int inner_radius = std::int16_t(*inner_word >> (mode ? 16 : 0));
    const int outer_radius = std::int16_t(*outer_word >> (mode ? 0 : 16));
    if (inner_radius < 0 || outer_radius <= inner_radius || outer_radius > 145)
        return {};
    const float x = std::int16_t(axes), y = std::int16_t(axes >> 16);
    const float scale =
        (outer_radius - inner_radius) / std::max(float(outer_radius), std::hypot(x, y));
    const auto pack_axis = [scale](float value) {
        return U32(std::uint16_t(std::lround(value * scale)));
    };
    return pack_axis(x) | (pack_axis(y) << 16);
}

template <class Memory, class Registers>
void ApplyDeadzones(Memory& memory, Registers& regs) {
    regs[2] = regs[4] + 6; // displaced ADD r2,r4,#6
    if (!controller_deadzones_only || regs[4] != State || !regs[5] ||
        memory.Read(State + 0xd8) != regs[5])
        return;
    const auto raw_left = memory.Read(State), raw_right = memory.Read(State + 4);
    if (!raw_left || !raw_right)
        return;
    const auto left_axes = LinearStick(memory, regs[5] + 44, *raw_left);
    const auto right_axes = LinearStick(memory, regs[5] + 8, *raw_right);
    if (!left_axes || !right_axes)
        return;
    memory.Write(State, *left_axes);
    memory.Write(State + 4, *right_axes);
    regs[15] = AfterFilters;
}

// A firing input can be a physical item button or one of the two touchscreen slots.
struct FireButton {
    U32 pad{}, touch{};
    bool operator==(const FireButton&) const = default;

    explicit operator bool() const {
        return pad || touch;
    }
};

template <class Memory>
U32 Gameplay(Memory& memory) {
    const U32 ui = memory.Read(GuestAddress::UiContextPointer).value_or(0),
              main = memory.Read(GuestAddress::GameplayPagePointer).value_or(0);
    if (!ui || !main || memory.Read(GuestAddress::CurrentPagePointer) != main ||
        memory.Read(GuestAddress::NextPagePointer) != 0)
        return 0;
    const U32 game = memory.Read(ui + 0x16c).value_or(0);
    return game && (memory.Read(game + 0x13c).value_or(0) & 0xffff) == 0x402 ? game : 0;
}

template <class Memory>
FireButton AimButton(Memory& memory, U32 game, bool finishing_shot) {
    if (!game || (memory.Read(game + 0xa78).value_or(~0u) >> 16) != 0)
        return {};
    const U32 camera = game + 0x408;
    const U32 player = memory.Read(game + 0x20dc).value_or(0);
    if (!player || memory.Read(camera + 0xa0) != game || memory.Read(camera + 0xa4) != player)
        return {};
    const U32 mode = memory.Read(camera + 0x158).value_or(~0u) & 0xffff;
    if (mode == 6)
        return {1, 0}; // SUBJECT: the Pictograph Box shutter is A.
    const bool aiming = mode == 3 || mode == 4 || mode == 12 || mode == 13;
    const bool following = mode == 0 || mode == 31 || mode == 9 || mode == 10 || mode == 14;
    if (!aiming && !following)
        return {};
    // Player::item_btn_slot and current_action live at 0x1fa and 0x1fb.
    const U32 item_word = memory.Read(player + 0x1f8).value_or(~0u);
    const U32 item_action = item_word >> 24;
    constexpr U32 bow_action = 9, hookshot_action = 13, bubble_action = 0x12;
    constexpr U32 hookshot_item = 0xf;
    if (aiming && (item_action == bubble_action || mode == 3))
        return {2, 0}; // Deku bubble uses B.
    if (item_action < bow_action || item_action > hookshot_action)
        return {}; // Bow, elemental arrows and Hookshot.
    if (following) {
        // A new press in third person belongs to the shield unless Link has a
        // target. Let a shot started in aim finish on its original button.
        if (!finishing_shot && (!(memory.Read(player + 0x11db0).value_or(0) & 0x8000) ||
                                !memory.Read(player + 0xdfc).value_or(0)))
            return {};
        const U32 held_item = memory.Read(player + 0x1fc).value_or(~0u) & 255;
        if (item_action == hookshot_action ? held_item != hookshot_item
                                           : held_item < 1 || held_item > 4)
            return {};
    }

    constexpr std::array<FireButton, 5> item_buttons{
        {{2, 0}, {0x800, 0}, {0x400, 0}, {0, 1}, {0, 2}}};
    const U32 item_slot = (item_word >> 16) & 255;
    if (item_slot == 0)
        return item_buttons[0]; // B is also assigned by scripted games.
    // The native item getter at 0x2190fc reads the assignments for Y, X, I and II
    // from four consecutive bytes. Check them before replaying a stored button.
    constexpr U32 equips = GuestAddress::EquippedItems;
    const auto first_word = memory.Read(equips), second_word = memory.Read(equips + 4);
    if (!first_word || !second_word)
        return {};
    const std::array<U32, 5> equipped_items{0xff, *first_word >> 24, *second_word & 255,
                                            (*second_word >> 8) & 255, (*second_word >> 16) & 255};
    const U32 weapon_id = item_action == hookshot_action ? hookshot_item : item_action - 8;
    if (item_slot < equipped_items.size() && equipped_items[item_slot] == weapon_id)
        return item_buttons[item_slot];
    for (unsigned i = 1; i < equipped_items.size(); ++i)
        if (equipped_items[i] == weapon_id)
            return item_buttons[i];
    // Preserve the bow slot while the equipped arrow type changes.
    if (item_action != hookshot_action) {
        if (item_slot < equipped_items.size() && equipped_items[item_slot] >= 1 &&
            equipped_items[item_slot] <= 4)
            return item_buttons[item_slot];
        for (unsigned i = 1; i < equipped_items.size(); ++i)
            if (equipped_items[i] >= 1 && equipped_items[i] <= 4)
                return item_buttons[i];
    }
    return {};
}

struct ShoulderInput {
    U32 consumed{};
    FireButton previous{};
    U32 last_native_touch{};

    // The original item button and the firing shoulder form one held action. Emit a
    // press/release only on the first press/last release across those sources.
    void Route(FireButton target, U32 captured, U32& held, U32& fresh, U32& released, U32& touch) {
        consumed = captured & held;
        const bool down = target && consumed && (target == previous || (fresh & consumed));
        const bool was_down = target && previous == target;
        const U32 native_touch = touch;
        if (down || was_down) {
            const bool native_held = (held & target.pad) || (touch & target.touch);
            const bool native_press = (fresh & target.pad) || (touch & (target.touch << 8));
            const bool native_was_held = (native_held && !native_press) ||
                                         (released & target.pad) ||
                                         (last_native_touch & target.touch);
            if (down) {
                held |= target.pad;
                touch |= target.touch;
                released &= ~target.pad;
                if (!was_down && !native_was_held) {
                    fresh |= target.pad;
                    touch |= target.touch << 8;
                }
            } else if (!native_held) {
                released |= target.pad;
            }
            if (was_down) {
                fresh &= ~target.pad;
                touch &= ~(target.touch << 8);
            }
        }
        held &= ~captured;
        fresh &= ~captured;
        released &= ~captured;
        previous = down ? target : FireButton{};
        last_native_touch = target ? native_touch & 255 : 0;
    }
};

// The fin action checks whether B is held at 0x240d78. Hold it through
// the first release, then send one release on the next physical fire press.
struct FinInput {
    static constexpr U32 B = 2, Target = 0x200;
    U32 player{}, consumed{};
    bool target_held{};
    enum class Phase { Ready, Firing, Returning, Cancelling };
    Phase phase = Phase::Ready;

    template <class Registers>
    void HoldInput(Registers& regs) {
        regs[0] = 0; // displaced MOV r0,#0
        if (phase != Phase::Cancelling || regs[4] != player || !ThirdPersonAim::enabled)
            return;
        // Use the native "lower fins" branch, which clears the action timer
        // and returns to idle. Simply dropping B here would throw them.
        regs[15] = CancelFins;
        player = 0;
        phase = Phase::Ready;
    }

    template <class Memory, class Registers>
    void CatchInput(Memory& memory, Registers& regs) {
        regs[0] = memory.Read(regs[0] + 0x258).value_or(0); // displaced LDR r0,[r0,#0x258]
        // Only the catch calls this check after both fins have returned.
        // Let the game raise them normally without sending a global B press.
        if (phase != Phase::Returning || regs[14] != CatchReadyCall + 4 || regs[4] != player ||
            !ThirdPersonAim::enabled || memory.Read(player + 0xdfc) != 0u ||
            memory.Read(player + 0x11e20) != ThirdPersonAim::CatchFins ||
            ThirdPersonAim::EligibleAction(memory, regs[5], player) !=
                ThirdPersonAim::AimState::ReturningFins)
            return;
        regs[0] = 1;
        phase = Phase::Ready;
    }

    template <class Memory, class Registers>
    void TargetInput(Memory& memory, Registers& regs) const {
        regs[0] = memory.Read(regs[8] + 0x9cc).value_or(0); // displaced LDR r0,[r8,#0x9cc]
        if (!player || phase == Phase::Returning || phase == Phase::Cancelling ||
            player != regs[4] || !ThirdPersonAim::enabled ||
            (regs[2] & 0x20000) || memory.Read(player + 0xdfc) != 0u)
            return;
        // Enter native parallel aim without a new L press that could grab
        // an enemy. The first-person handler checks this stance at 0x1ee258
        // and runs its own camera exit at 0x1ee32c.
        regs[0] = 0;
        regs[15] = 0x204bd8;
    }

    template <class Memory>
    bool Route(Memory& memory, U32 game, U32& held, U32& fresh, U32& released) {
        using ThirdPersonAim::AimState;
        const U32 consumed_buttons = consumed;
        consumed &= held;
        held &= ~consumed_buttons;
        fresh &= ~consumed_buttons;
        released &= ~consumed_buttons;
        if (!player && !(released & B))
            return consumed_buttons != 0;

        const U32 current_player = game ? memory.Read(game + 0x20dc).value_or(0) : 0;
        const auto action = ThirdPersonAim::enabled && current_player
                                ? ThirdPersonAim::EligibleAction(memory, game, current_player)
                                : AimState::None;
        const bool raising_or_holding =
            action == AimState::RaisingFins || action == AimState::HoldingFins;
        const bool locked_on = current_player && memory.Read(current_player + 0xdfc) != 0u;
        // HID has already mapped L/ZL to logical Target. B alone can latch
        // aim, but once the player holds target its release must reach the game.
        const bool target_down = (held & Target) != 0;
        const bool target_up = !target_down && (target_held || (released & Target));
        target_held = target_down;
        if (player && player == current_player && target_up) {
            if (phase == Phase::Ready && raising_or_holding)
                phase = Phase::Cancelling;
            else if (phase == Phase::Firing) {
                // A committed shot still flies, but cannot rearm on a later press.
                player = 0;
                phase = Phase::Ready;
                return consumed_buttons != 0;
            }
        }
        if (phase == Phase::Cancelling && player == current_player && raising_or_holding)
            return consumed_buttons != 0;
        // Check the real target button before we add our own target flag.
        // Holding it through the catch keeps the fins ready for another shot.
        if (player && player == current_player && action == AimState::ReturningFins &&
            (phase == Phase::Firing || phase == Phase::Returning) && !locked_on && target_down) {
            phase = Phase::Returning;
            return consumed_buttons != 0;
        }
        if (player && (player != current_player || phase == Phase::Returning ||
                       (!raising_or_holding && action != AimState::ThrowingFins))) {
            player = 0;
            phase = Phase::Ready;
        }
        if (!player) {
            if (!raising_or_holding || locked_on || !(released & B) || !FinCodeMatches(memory))
                return consumed_buttons != 0;
            player = current_player;
            if (!target_down && (released & Target)) {
                phase = Phase::Cancelling;
                return consumed_buttons != 0;
            }
        } else if (raising_or_holding && phase == Phase::Ready) {
            const U32 fire_press = fresh & (B | (shoulder_fire ? RButton : 0u));
            if (fire_press) {
                consumed |= fire_press & held;
                held &= ~fire_press;
                fresh &= ~fire_press;
                phase = Phase::Firing;
                released |= B;
            }
        }

        // A manual lock acquired after the first release must not throw
        // the fins. Let the real target button control that lock.
        if (!locked_on) {
            held |= Target;
            released &= ~Target;
        }
        if (phase == Phase::Ready && raising_or_holding) {
            held |= B;
            released &= ~B;
        }
        return true;
    }
};

struct Hook {
    U32 generation = ~0u, blocked{}, blocked_clicks{}, previous_clicks{};
    bool map_pending{};
    ShoulderInput fire;
    FinInput fins;

    template <class Memory, class Registers>
    void Pad(Memory& memory, Registers& regs) {
        // Displaced STRH r2,[r5]. Its neighbouring bytes belong to other data.
        const auto scratch = memory.Read(regs[5]);
        if (!scratch)
            return;
        const U32 native = (*scratch & 0xffff0000u) | (regs[2] & 0xffff);
        memory.Write(regs[5], native);
        map_pending = false;
        const U32 clicks = host_buttons.load(), pressed = host_pressed.exchange(0);
        if (regs[4] != State || regs[5] != Scratch)
            return;
        if (!enabled) {
            generation = ~0u;
            previous_clicks = clicks;
            return;
        }
        auto held = memory.Read(State + 8), fresh = memory.Read(State + 12),
             released = memory.Read(State + 16);
        if (!held || !fresh || !released)
            return;
        U32 touch = native & 0xffff;
        const U32 version = revision.load();
        bool seed = generation != version;
        if (seed) {
            generation = version;
            blocked = *held & (ZL | ZR);
            blocked_clicks = clicks;
            previous_clicks = 0;
        }
        blocked &= *held;
        blocked_clicks &= clicks;
        // A quick click released before the guest reads it still lasts one
        // guest frame. Holding a click creates no further press edges.
        const U32 effective = (clicks | (seed ? 0 : pressed)) & ~blocked_clicks;
        const U32 new_clicks =
            seed ? 0 : ((effective & ~previous_clicks) | (pressed & ~blocked_clicks));
        const U32 released_clicks = previous_clicks & ~effective;
        previous_clicks = effective;
        const auto action = [&](U32 down, U32 down_edge, U32 bit) {
            if (down)
                touch |= bit;
            if (down_edge)
                touch |= bit << 8;
        };
        action(*held & ZL & ~blocked, *fresh & ZL & ~blocked, 1); // Item I
        action(*held & ZR & ~blocked, *fresh & ZR & ~blocked, 2); // Item II
        action(effective & Right, new_clicks & Right, 4);         // native camera action
        memory.Write(Scratch, (native & 0xffff0000u) | touch);
        // Consume the physical item triggers so they cannot also modify A/D-pad
        // or activate the camera. Right click supplies the contextual ZL input.
        memory.Write(State + 8, (*held & ~(ZL | ZR)) | ((effective & Right) ? ZL : 0));
        memory.Write(State + 12, (*fresh & ~(ZL | ZR)) | ((new_clicks & Right) ? ZL : 0));
        memory.Write(State + 16, (*released & ~(ZL | ZR)) | ((released_clicks & Right) ? ZL : 0));
        map_pending = (new_clicks & Left) != 0;
        // Rejoin native copying and usability filtering. The unfiltered
        // scratch flags remain available to the item-assignment handlers.
        regs[15] = 0x7cfbf0;
    }

    template <class Memory, class Registers>
    void Fire(Memory& memory, Registers& regs) {
        const auto scratch = memory.Read(regs[5]);
        if (!scratch)
            return;
        U32 touch = *scratch & 0xffff;
        regs[3] = touch; // displaced LDRH r3,[r5]
        if (regs[4] != State || regs[5] != Scratch)
            return;
        const bool check_fins =
            fins.player || fins.consumed ||
            (ThirdPersonAim::enabled && (memory.Read(State + 16).value_or(0) & FinInput::B));
        const bool pending = fire.consumed || fire.previous || fire.last_native_touch;
        if (!check_fins && !shoulder_fire && !pending)
            return;
        const U32 game = Gameplay(memory);
        // Both layouts have resolved physical item presses by now. In particular,
        // a synthesized X/Y here cannot be reinterpreted as a ZR+X/Y item chord.
        const FireButton target =
            shoulder_fire ? AimButton(memory, game, bool(fire.previous)) : FireButton{};
        if (!check_fins && !target && !pending)
            return;
        auto held = memory.Read(State + 8), fresh = memory.Read(State + 12),
             released = memory.Read(State + 16);
        if (!held || !fresh || !released)
            return;
        const bool routed = check_fins && fins.Route(memory, game, *held, *fresh, *released);
        if (!routed && !target && !pending)
            return;
        // HID/IR have already applied the shoulder swap. Only logical R fires.
        const U32 captured = fire.consumed | (target ? *fresh & RButton : 0u);
        fire.Route(target, captured, *held, *fresh, *released, touch);
        memory.Write(State + 8, *held);
        memory.Write(State + 12, *fresh);
        memory.Write(State + 16, *released);
        memory.Write(Scratch, (*scratch & 0xffff0000u) | touch);
        regs[3] = touch;
    }

    template <class Memory, class Registers>
    void Map(Memory& memory, Registers& regs) {
        regs[15] = enabled ? 0x7d0708 : 0x7d06d4;
        const bool requested = map_pending;
        map_pending = false;
        if (!enabled || !requested)
            return;
        const U32 game = regs[4];
        const auto ui = memory.Read(GuestAddress::UiContextPointer),
                   main = memory.Read(GuestAddress::GameplayPagePointer),
                   current = memory.Read(GuestAddress::CurrentPagePointer);
        const auto state = memory.Read(game + 0x13c);
        if (!game || (game & 3) || !ui || !*ui || memory.Read(*ui + 0x16c) != game || !main ||
            !*main || current != main || memory.Read(GuestAddress::NextPagePointer) != 0 ||
            !state || (*state & 0xffff) != 0x0402)
            return;
        HudAdjustments::ToggleMinimap();
        regs[0] = MinimapShortcut::Sound;
        regs[14] = 0x7d0708;
        regs[15] = MinimapShortcut::PlaySound;
    }
};
}
