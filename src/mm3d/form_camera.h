// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/camera_live.h"
#include "mm3d/guest_addresses.h"

namespace MM3D::FormCamera {

inline std::atomic<bool> diagnostics{false};
inline std::atomic<bool> use_c_stick_distance{false};
using CameraLive::U32;
// These are guest camera modes, separate from the player form and camera setting.
constexpr U32 KeepOnMode = 9, ParallelMode = 10, BattleMode = 14, SpinChargeMode = 17,
              PushPullMode = 24, FreeCameraMode = 31;

inline bool SupportedForm(U32 form) {
    return form == 1 || form == 2 || form == 4;
}

// Restoration v110 free-camera radius smoothing, before native collision.
constexpr U32 PC = 0x46fe6c, Word = 0xedd40a3c, SVC = 0xffffb2;
constexpr U32 EntryPC = 0x46fad8, EntryWord = 0xe1a04000, EntrySVC = 0xffffb1;
constexpr U32 RadiusPC = 0x46ff48, RadiusWord = 0xe1a0200d, RadiusSVC = 0xffffb0;
constexpr U32 LockPC = 0x7cf16c, LockWord = 0xe2413009, LockSVC = 0xffffaf;
// NORMAL1 and NORMAL3 store their scaled maximum immediately after their minimum.
constexpr U32 Normal1Store = 0x4480a0, Normal3Store = 0x3e4098, LimitWord = 0xed840a02;
constexpr U32 Normal1SVC = 0xfffb74, Normal3SVC = 0xfffb75;
constexpr U32 GameplaySetting = 1;
constexpr U32 GoronCurled = 0x1000; // Player state flags 3, also used by Player_GetHeight

inline U32 Instruction(U32 pc, U32 word) {
    if (pc == Normal1Store && word == LimitWord)
        return 0xef000000 | Normal1SVC;
    if (pc == Normal3Store && word == LimitWord)
        return 0xef000000 | Normal3SVC;
    if (pc == PC && word == Word)
        return 0xef000000 | SVC;
    if (pc == EntryPC && word == EntryWord)
        return 0xef000000 | EntrySVC;
    if (pc == RadiusPC && word == RadiusWord)
        return 0xef000000 | RadiusSVC;
    if (pc == LockPC && word == LockWord)
        return 0xef000000 | LockSVC;
    return word;
}

template <class Memory>
bool CodeMatches(Memory& memory) {
    constexpr std::array<U32, 8> code{0xeeb40ac9, 0xeef1fa10, 0xeef01a4b, 0xeeb01a6a,
                                      0x3eb00a49, Word,       0xeb02a14c, 0xed8d0a00};
    for (unsigned i = 0; i < code.size(); ++i)
        if (memory.Read(0x46fe58 + 4 * i) != code[i])
            return false;
    for (auto [at, word] : std::array<std::pair<U32, U32>, 22>{
             {{0x46fad4, 0xe92d4ff0},
              {EntryPC, EntryWord},
              {0x46fadc, 0xe2805074},
              // Framing uses native vertical input, the packed pitch/yaw, and the
              // free-camera height/offset which feed the subsequent aim helper.
              {0x46fc10, 0xed960a21},
              {0x46fc88, 0xe1cd00b4},
              {0x46faf8, 0xeeb09a40},
              {0x46fc70, 0xe1c401b6},
              {0x46fe34, 0xe1cd00b4},
              {0x46fef4, 0x45c71800},
              {0x46fdcc, 0xee699a00},
              {0x46ff34, 0xeeb00a69},
              {0x46ff44, 0xebf9371d},
              {0x2bdc34, 0xedd40a38},
              {0x2bdc40, 0xe28410f8},
              {0x5183bc, 0xee221a01},
              {0x5183d4, 0xae300a81}, // native radius step uses S2 as the rate
              {RadiusPC, RadiusWord},
              {0x46ff4c, 0xe1a0100a},
              {0x46ff50, 0xe28d0044},
              {0x46ff54, 0xebf50150},
              {LockPC, LockWord},
              {0x7cf188, 0xe12fff1e}}})
        if (memory.Read(at) != word)
            return false;
    return CameraLive::ChangeModeCodeMatches(memory) &&
           CameraLive::DialogueCameraCodeMatches(memory);
}

template <class Memory>
bool FollowStoreMatches(Memory& memory, U32 pc) {
    if (pc != Normal1Store && pc != Normal3Store)
        return false;
    const bool first = pc == Normal1Store;
    return memory.Read(pc) == LimitWord && memory.Read(pc - 20) == 0xedc40a01 &&
           memory.Read(pc - 16) == (first ? 0xe0d010f4u : 0xe1d010f8u) &&
           memory.Read(pc - 4) == 0xee200a80 &&
           memory.Read(pc + 4) == (first ? 0xedd40a01u : 0xe1d010fcu);
}

template <class Memory>
std::optional<U32> NormalParams(Memory& memory, U32 state) {
    if (state == 0 || state >= 0x5b)
        return {};
    const auto modes = memory.Read(GuestAddress::CameraSettingsTable + state * 12 + 8);
    if (!modes || !*modes)
        return {};
    const auto info = memory.Read(*modes), params = memory.Read(*modes + 4);
    // NORMAL1/NORMAL3: ten tagged parameters, radius limits at 1/2 and FOV at 7.
    if (!info || (*info != 0xa0002 && *info != 0xa0018) || !params || !*params)
        return {};
    return params;
}

struct Hook {
    U32 camera = 0, player = 0, form = 0;
    float radius = 0;
    bool saved = false, release_target = false;

    template <class Memory>
    std::optional<std::array<U32, 2>> Target(Memory& memory, U32 cam, bool include_deku = false,
                                             bool include_deity = false) {
        auto context = memory.Read(GuestAddress::UiContextPointer);
        if (!context || !*context)
            return {};
        auto game = memory.Read(*context + 0x16c);
        if (!game || !*game)
            return {};
        auto type = memory.Read(*game + 0x13c), indices = memory.Read(*game + 0xa78);
        if (!type || ((*type >> 8) & 255) != 4 || !indices || (*indices >> 16) > 3 ||
            cam != *game + 0x408 + (*indices >> 16) * 0x198 || memory.Read(cam + 0xa0) != game)
            return {};
        return Player(memory, *game, cam, include_deku, include_deity);
    }

    template <class Memory>
    static std::optional<std::array<U32, 2>> Player(Memory& memory, U32 game, U32 cam,
                                                    bool include_deku, bool include_deity = false) {
        auto actor = memory.Read(game + 0x20dc);
        if (!actor || !*actor || memory.Read(cam + 0xa4) != actor)
            return {};
        auto id = memory.Read(*actor), f = memory.Read(*actor + 0x1fc);
        if (!id || (*id & 0xffffff) != 0x020000 || !f ||
            (!SupportedForm(*f >> 24) && !(include_deku && (*f >> 24) == 3) &&
             !(include_deity && (*f >> 24) == 0)))
            return {};
        return std::array<U32, 2>{*actor, *f >> 24};
    }

    template <class Memory>
    U32 RequestedMode(Memory& memory, U32 camera_address, U32 requested_mode) {
        if (requested_mode != FreeCameraMode)
            return requested_mode;
        // Restoration CalcCamera adds FREECAMERA to the ocarina's ITEM1
        // subcamera. Keep its native NORMAL mode while the instrument is out.
        // This uses camera ownership/state, not pad filtering, so note input
        // and the main gameplay camera remain untouched.
        const auto context = memory.Read(GuestAddress::UiContextPointer);
        const auto game =
            context && *context ? memory.Read(*context + 0x16c) : std::optional<U32>{};
        if (game && *game && camera_address == *game + 0x408 + 0x198 &&
            memory.Read(camera_address + 0xa0) == game) {
            const auto type = memory.Read(*game + 0x13c),
                       camera_indices = memory.Read(*game + 0xa78),
                       state = memory.Read(camera_address + 0x154);
            if (type && ((*type >> 8) & 255) == 4 && camera_indices &&
                (*camera_indices >> 16) == 1 && state && (*state >> 16) == 0x13)
                return 0;
        }
        if (!game || camera_address != *game + 0x408)
            return requested_mode;
        const auto target = Target(memory, camera_address, true, true);
        if (!target)
            return requested_mode;
        const U32 previous_mode = memory.Read(camera_address + 0x158).value_or(~0u) & 65535;
        const auto player_flags = memory.Read((*target)[0] + 0x11db0).value_or(0);
        const auto player_target = memory.Read((*target)[0] + 0xdfc);
        // The native caller can also request FREECAMERA directly. Retain a
        // parallel lock only while the player still has the no-target flag.
        if ((previous_mode == ParallelMode || previous_mode == FreeCameraMode) &&
            (player_flags & 0x20000) && player_target == 0u)
            return ParallelMode;
        if (previous_mode != KeepOnMode && previous_mode != ParallelMode &&
            previous_mode != BattleMode && previous_mode != FreeCameraMode)
            return requested_mode;
        const auto camera_target = memory.Read(camera_address + 0xbc);
        if (!(player_flags & 0x8000) || !(memory.Read(camera_address + 0x170).value_or(0) & 8) ||
            !camera_target || !*camera_target || player_target != camera_target)
            return requested_mode;
        const auto actor = memory.Read(*camera_target);
        if (!actor)
            return requested_mode;
        const U32 category = (*actor >> 16) & 255;
        constexpr U32 enemy_category = 5, boss_category = 9;
        return category == enemy_category || category == boss_category ? BattleMode : KeepOnMode;
    }

    template <class Memory>
    void ChangeMode(Memory& memory, U32 camera_address, U32 requested_mode) {
        if (camera_address == camera && requested_mode != FreeCameraMode)
            *this = {};
        // Ordinary mode has already released lock-on, but Camera+170 bit3
        // can survive until the end of the next update. FREECAMERA reads it
        // earlier and otherwise aims at the old +BC target for one frame.
        if (const auto target = Target(memory, camera_address, true, true);
            requested_mode == FreeCameraMode && target) {
            const U32 previous_mode = memory.Read(camera_address + 0x158).value_or(~0u) & 65535;
            const auto player_flags = memory.Read((*target)[0] + 0x11db0);
            const auto player_target = memory.Read((*target)[0] + 0xdfc);
            // BATTLE and the bow's SUBJECT view can both hand a released
            // target to FREECAMERA without another NORMAL camera update.
            release_target =
                previous_mode == 0 ||
                (player_target == 0u &&
                 (previous_mode == 11 || ((previous_mode == KeepOnMode ||
                                           previous_mode == BattleMode || previous_mode == 12) &&
                                          player_flags && !(*player_flags & 0x8000))));
        }
    }

    template <class Memory, class Registers>
    void Entry(Memory& memory, Registers& regs, bool native_orbit = false) {
        const U32 camera_address = regs[0];
        regs[4] = camera_address; // displaced MOV
        const auto target = Target(memory, camera_address, true, true);
        auto mode = memory.Read(camera_address + 0x158),
             phase = memory.Read(camera_address + 0x170);
        if (!target || !mode || (*mode & 65535) != FreeCameraMode || !phase) {
            *this = {};
            return;
        }
        if (*phase & 8) {
            // FREECAMERA tests bit 3 and +BC before it computes its aim.
            // On entry an action camera can leave both populated after the
            // player has released targeting. Radius smoothing runs too late.
            const bool stale_gameplay_target =
                (*phase >> 16) == 0 &&
                memory.Read(camera_address + 0xa0) == camera_address - 0x408 &&
                memory.Read(camera_address + 0xbc).value_or(0) != 0 &&
                memory.Read((*target)[0] + 0xdfc) == 0u &&
                !(memory.Read((*target)[0] + 0x11db0).value_or(~0u) & 0x828000) &&
                NormalParams(memory, memory.Read(camera_address + 0x154).value_or(0) >> 16)
                    .has_value();
            if (release_target || stale_gameplay_target)
                memory.Write(camera_address + 0x170, *phase & ~8u);
        }
        release_target = false;
        // Deku shares stale lock-on flags. DekuFreeCamera sets its ground
        // and flower-flight distance targets before native smoothing.
        if ((*target)[1] == 3 || ((*target)[1] == 0 && !use_c_stick_distance.load())) {
            *this = {};
            return;
        }
        // A door/dialogue/first-person takeover inherits a temporary close orbit. Let native
        // FREECAMERA recover it instead of capturing it as a permanent radius.
        if (native_orbit) {
            *this = {};
            return;
        }
        if (saved && camera == camera_address && player == (*target)[0] && form == (*target)[1] &&
            (*phase >> 16) != 0)
            return;
        *this = {};
        // Use the orbit already visible at handler entry, before either native
        // free-camera branch changes its target/radius. +74 is the desired eye;
        // +5C is the wall-adjusted eye, which must not become the orbit baseline.
        const auto desired = DesiredRadius(memory, camera_address);
        if (!desired)
            return;
        const float distance = *desired;
        // A temporary camera can hand back a wall-shortened eye below 30.
        // Keep the measurement and its owner for arrival recovery. Ordinary
        // free camera still lets the native handler handle such close shots.
        camera = camera_address;
        player = (*target)[0];
        form = (*target)[1];
        radius = distance;
        saved = distance >= 30.f;
    }

    template <class Memory>
    static std::optional<float> DesiredRadius(Memory& memory, U32 cam) {
        float distance_squared = 0;
        for (unsigned axis = 0; axis < 3; ++axis) {
            auto desired_eye = memory.Read(cam + 0x74 + 4 * axis),
                 focus = memory.Read(cam + 0x50 + 4 * axis);
            if (!desired_eye || !focus)
                return {};
            const float axis_delta =
                std::bit_cast<float>(*desired_eye) - std::bit_cast<float>(*focus);
            if (!std::isfinite(axis_delta))
                return {};
            distance_squared += axis_delta * axis_delta;
        }
        const float distance = std::sqrt(distance_squared);
        if (!std::isfinite(distance) || distance > 1000)
            return {};
        return distance;
    }

    template <class Memory, class Registers>
    void Radius(Memory& memory, Registers& regs) {
        regs[2] = regs[13]; // displaced MOV r2,sp
        const auto target = Target(memory, regs[4], false, use_c_stick_distance.load());
        auto mode = memory.Read(regs[4] + 0x158);
        if (!target || !mode || (*mode & 65535) != FreeCameraMode || !saved || camera != regs[4] ||
            player != (*target)[0] || form != (*target)[1])
            return;
        // Both native radius branches meet here. Only replace the radius in
        // their temporary spherical vector, before eye reconstruction/collision.
        const auto old = memory.Read(regs[13]);
        if (!old || !std::isfinite(std::bit_cast<float>(*old)))
            return;
        memory.Write(regs[13], std::bit_cast<U32>(radius));
    }

    template <class Memory, class Registers>
    void LockMode(Memory& memory, Registers& regs) {
        // Let the native KEEPON and PARALLEL requests through before
        // Restoration can replace either with FREECAMERA on C-stick input.
        if ((regs[1] == KeepOnMode || regs[1] == ParallelMode) &&
            Target(memory, regs[0], true, true)) {
            regs[0] = 0;
            regs[15] = regs[14];
            return;
        }
        regs[3] = regs[1] - 9; // displaced SUB, without flag changes
    }

    template <class Memory, class FloatRegisters>
    void Distance(Memory& memory, U32 cam, FloatRegisters& floats) {
        // Diagnostic-only: exact replay of VLDR s1,[r4,#0xf0].
        if (auto bits = memory.Read(cam + 0xf0))
            floats[1] = *bits;
    }
};

template <class Memory>
std::optional<float> NormalFov(Memory& memory, U32 state) {
    const auto params = NormalParams(memory, state);
    if (!params)
        return {};
    const auto fov = memory.Read(*params + 7 * 4);
    if (!fov || (*fov >> 16) != 7)
        return {};
    const float value = float(*fov & 65535);
    if (value < 30 || value >= 60)
        return {};
    return value;
}

template <class Memory>
std::optional<float> NormalRadius(Memory& memory, U32 state, U32 actor, U32 f, bool minimum = false,
                                  bool use_curled_height = false) {
    const auto params = NormalParams(memory, state);
    if (!params)
        return {};
    const U32 tag = minimum ? 1 : 2;
    const auto bound = memory.Read(*params + tag * 4), flags1 = memory.Read(actor + 0x11db0),
               flags3 = memory.Read(actor + 0x11db8);
    if (!bound || (*bound >> 16) != tag || !flags1 || !flags3)
        return {};
    // Native Player_GetHeight (Restoration1F2E1C), then NORMAL1/3 scaling:
    // height * .01 * (.8 - (68 / height) * -.2).
    float height = f == 1   ? ((use_curled_height || (*flags3 & GoronCurled)) ? 34.f : 80.f)
                   : f == 2 ? 74.f
                   : f == 3 ? 36.f
                   : f == 4 ? 44.f
                   : f == 0 ? 124.f
                            : 0.f;
    if (height == 0 || (*flags1 & 0x800000))
        return {}; // mounted camera is separate
    const float scale = height * .01f * (.8f - (68.f / height) * -.2f);
    const float result = float(*bound & 65535) * scale;
    if (result < 30 || result > 1000)
        return {};
    return result;
}

// Change only the two working limits of a standard main follow camera.
// The native handler still eases the eye, applies collision and reads the
// other parameters (including pitch) from the selected area's row.
template <class Memory, class Registers, class FloatRegisters>
void StoreFollowLimits(Memory& memory, const Registers& regs, FloatRegisters& fp, bool normal1) {
    const U32 cam = regs[4];
    const U32 setting = memory.Read(cam + 0x154).value_or(0) >> 16;
    if (setting != GameplaySetting && (memory.Read(cam + 0x158).value_or(~0u) & 65535) == 0 &&
        memory.Read(cam + 0xa0) == cam - 0x408) {
        Hook validator;
        const auto owner = validator.Target(memory, cam);
        const auto params = NormalParams(memory, setting);
        // NORMAL3 can temporarily select a swimming/airborne parameter row
        // inside mode zero. Only replace the actual ordinary follow row.
        if (owner && params && regs[0] == *params + (normal1 ? 12u : 0u)) {
            const auto low = NormalRadius(memory, GameplaySetting, (*owner)[0], (*owner)[1], true);
            const auto high = NormalRadius(memory, GameplaySetting, (*owner)[0], (*owner)[1]);
            if (low && high && *low <= *high) {
                memory.Write(cam + 4, std::bit_cast<U32>(*low));
                fp[0] = std::bit_cast<U32>(*high);
            }
        }
    }
    memory.Write(cam + 8, fp[0]); // displaced VSTR S0,[R4,#8]; NORMAL1 also uses S0 next
}

// Finish an interrupted NORMAL lens transition at the actual FREECAMERA handler.
struct ArrivalLens {
    U32 camera = 0, player = 0, form = 0, setting = 0, last_bits = 0;
    float target = 0;
    bool active = false, close_return = false, wide_return = false;

    struct ActionExit {
        U32 camera, player, form, scene;
        float lens;
        bool spin;
    };

    std::optional<ActionExit> action_exit;

    template <class Memory>
    void Observe(Memory& memory, U32 cam, U32 requested) {
        if (camera == cam && requested != FreeCameraMode)
            *this = {};
        if (active || close_return || wide_return)
            return;
        const auto landing_mode = [](U32 mode) {
            return mode == 0 || mode == 1 || mode == 16 || mode == 21;
        };
        const U32 previous = memory.Read(cam + 0x158).value_or(~0u) & 65535;
        // Spin release can pass through parallel mode for several updates
        // before the game accepts the stick. Other parallel views own their FOV.
        const bool following = landing_mode(previous) ||
                               (action_exit && action_exit->spin && previous == ParallelMode);
        const bool spin = previous == SpinChargeMode || (following && action_exit && action_exit->spin);
        const bool follow_request = landing_mode(requested) || (spin && requested == ParallelMode);
        // Only track flower flight once the game starts its follow transition.
        // Direct flight -> free camera still belongs to DekuFreeCamera.
        const bool leaving_flight = previous == 5 && landing_mode(requested);
        const bool returning = follow_request || requested == FreeCameraMode;
        const bool leaving_block = previous == PushPullMode && returning;
        const bool leaving_spin = previous == SpinChargeMode && returning;
        const bool leaving_roll_or_swim = (previous == 2 || previous == 26) && returning;
        const bool leaving_action =
            leaving_block || leaving_spin || leaving_flight || leaving_roll_or_swim;
        if (requested != FreeCameraMode && !leaving_action && !action_exit)
            return;
        Hook validator;
        const bool include_deity = leaving_block || leaving_spin ||
                                   (action_exit && action_exit->form == 0 && following);
        const auto identity = validator.Target(memory, cam, true, include_deity);
        const auto game = memory.Read(cam + 0xa0), state = memory.Read(cam + 0x154),
                   bits = memory.Read(cam + 0x110);
        if (!identity || !game || cam != *game + 0x408 || !state || !bits) {
            action_exit.reset();
            return;
        }
        const auto normal = NormalFov(memory, *state >> 16);
        const auto enemy = memory.Read((*identity)[0] + 0xdfc);
        const float current = std::bit_cast<float>(*bits);
        if (!normal || !enemy || *enemy || !std::isfinite(current) || current < 30) {
            action_exit.reset();
            return;
        }
        // A wide action lens can reach the C-stick directly or after a few
        // follow updates, while the native FOV is still settling.
        bool landing = false;
        if (leaving_action || action_exit) {
            const auto scene = memory.Read(*game + 0x148);
            const U32 player_form = (*identity)[1];
            // FREECAMERA can be requested while the sword is still charging.
            const bool released = leaving_spin && (player_form == 4 || player_form == 0) &&
                                  !(memory.Read((*identity)[0] + 0x11db0).value_or(~0u) & 0x1000);
            const bool start = leaving_block || released || (player_form == 3 && leaving_flight) ||
                               (leaving_roll_or_swim &&
                                (player_form == 1 || (player_form == 2 && previous == 2)));
            const bool continuing = action_exit && scene && action_exit->camera == cam &&
                                    action_exit->player == (*identity)[0] &&
                                    action_exit->form == player_form &&
                                    action_exit->scene == (*scene & 65535) &&
                                    following && current <= action_exit->lens;
            landing = scene && current > *normal + .1f && current < 90.f && (start || continuing);
            if (landing && follow_request)
                action_exit = ActionExit{cam, (*identity)[0], player_form, *scene & 65535,
                                         current, spin};
            else
                action_exit.reset();
        }
        if (requested != FreeCameraMode)
            return;
        const bool returning_from_action =
            landing || previous == 2 || (previous == 21 && (*identity)[1] == 2);
        if (!returning_from_action && previous != 0 && previous != ParallelMode && previous != 11)
            return;
        // Only accept that wider range after witnessing the outgoing mode.
        if (returning_from_action) {
            if (current <= *normal + .1f || current >= 90.f)
                return;
            wide_return = true;
        } else {
            if (current >= *normal - .1f)
                return;
            close_return = true;
        }
        camera = cam;
        player = (*identity)[0];
        form = (*identity)[1];
    }

    template <class Memory>
    void Step(Memory& memory, U32 cam) {
        Hook validator;
        const auto identity = validator.Target(memory, cam, true, wide_return && form == 0);
        const auto mode = memory.Read(cam + 0x158), state = memory.Read(cam + 0x154),
                   bits = memory.Read(cam + 0x110), phase = memory.Read(cam + 0x170);
        if (!identity || !mode || (*mode & 65535) != FreeCameraMode || !state || !bits || !phase) {
            *this = {};
            return;
        }
        const auto normal = NormalFov(memory, *state >> 16);
        const auto maximum = NormalRadius(memory, *state >> 16, (*identity)[0], (*identity)[1]);
        if (!normal || !maximum) {
            *this = {};
            return;
        }
        if ((*identity)[1] == 3) {
            const auto flags = memory.Read((*identity)[0] + 0x11db8);
            if (!flags || (*flags & 0x2300)) {
                *this = {};
                return;
            }
        }
        const float current = std::bit_cast<float>(*bits);
        if (!std::isfinite(current) || current < ((active || close_return) ? 30.f : *normal) ||
            current > (wide_return ? 90.f : 60.01f) || (*phase & 8) ||
            memory.Read((*identity)[0] + 0xdfc).value_or(~0u) != 0 ||
            (memory.Read((*identity)[0] + 0x11db0).value_or(~0u) & 0x8000)) {
            *this = {};
            return;
        }
        if ((active || close_return || wide_return) &&
            (camera != cam || player != (*identity)[0] || form != (*identity)[1])) {
            *this = {};
            return;
        }

        // Keep following a new ordinary row only while native code has left
        // our last lens sample intact. A new scripted lens owns its own value.
        if (active && (last_bits != *bits || (setting == (*state >> 16) && target != *normal))) {
            *this = {};
            return;
        }
        if (!active) {
            // First native FREECAMERA update, not merely its earlier request.
            // Never turn an ordinary settled camera or flower flight into an arrival.
            if ((*phase >> 16) != 0 || (*phase & 8) || (!close_return && current <= *normal + .1f))
                return;
            float squared = 0;
            for (unsigned axis = 0; axis < 3; ++axis) {
                const auto eye = memory.Read(cam + 0x74 + axis * 4),
                           at = memory.Read(cam + 0x50 + axis * 4);
                if (!eye || !at)
                    return;
                const float d = std::bit_cast<float>(*eye) - std::bit_cast<float>(*at);
                if (!std::isfinite(d))
                    return;
                squared += d * d;
            }
            const float distance = std::sqrt(squared);
            if (!std::isfinite(distance) || distance < 30 || distance > 1000)
                return;
            camera = cam;
            player = (*identity)[0];
            form = (*identity)[1];
            active = true;
        }
        setting = *state >> 16;
        target = *normal;
        // The uninterrupted capture settles5% per game update. Reusing +E8
        // froze its startup value at.0158, making early takeover recover too slowly.
        const auto ease = [](float from, float to) {
            return std::abs(from - to) < .1f ? to : from + (to - from) * .05f;
        };
        const float next = ease(current, target);
        last_bits = std::bit_cast<U32>(next);
        memory.Write(cam + 0x110, last_bits);
    }
};

template <class Memory>
std::optional<int> NormalFollowPitch(Memory& memory, U32 setting) {
    const auto params = NormalParams(memory, setting);
    const auto pitch = params ? memory.Read(*params + 12) : std::optional<U32>{};
    if (!pitch || (*pitch >> 16) != 3)
        return {};
    // NORMAL1/3 store signed degrees. Clamp to FREECAMERA's standing range.
    const int degrees = std::clamp<int>(static_cast<std::int16_t>(*pitch), -30, 35);
    return static_cast<int>(std::lround(degrees * (65536.f / 360.f)));
}

template <class Memory>
void RecoverFollowPitch(Memory& memory, U32 game, U32 stack, std::optional<int>& target,
                        bool grounded = true) {
    if (!target)
        return;
    const auto input = memory.Read(game + 0x84);
    // Native truncates the filtered vertical stick axis before applying it.
    // Even in the air, manual pitch takes ownership for the rest of the return.
    if (!input || !(std::abs(std::bit_cast<float>(*input)) < 1.f)) {
        target.reset();
        return;
    }
    if (!grounded)
        return;
    const auto angles = memory.Read(stack + 4);
    if (!angles) {
        target.reset();
        return;
    }
    const int pitch = static_cast<std::int16_t>(*angles);
    const int delta = *target - pitch;
    const int next = std::abs(delta) <= 18 ? *target : pitch + std::lround(delta * .1f);
    memory.Write(stack + 4, (*angles & 0xffff0000u) | static_cast<std::uint16_t>(next));
    if (next == *target)
        target.reset();
}

template <class Memory, class FloatRegisters>
bool RecoverArrivalAim(Memory& memory, U32 camera, const FloatRegisters& fp) {
    // The native aim helper targets a player-relative (0, height+offset, 0).
    // A corner shot can leave offsets on all three axes and very slow
    // inherited rates. Supply the missing part of a 10% step, then let
    // native tracking, floor clamping and wall collision run as usual.
    const auto ease_offset = [&](U32 address, float goal, std::optional<U32> rate) {
        const auto bits = memory.Read(address);
        if (!bits || !rate)
            return false;
        const float current = std::bit_cast<float>(*bits), blend = std::bit_cast<float>(*rate);
        if (!std::isfinite(current) || !std::isfinite(goal) || !(blend >= 0.f && blend < .1f) ||
            std::abs(goal - current) < .1f)
            return false;
        const float next = current + (goal - current) * ((.1f - blend) / (1.f - blend));
        memory.Write(address, std::bit_cast<U32>(next));
        return true;
    };
    const auto horizontal = memory.Read(camera + 0xe4);
    const float height = std::bit_cast<float>(fp[18]) + std::bit_cast<float>(fp[19]);
    const bool x = ease_offset(camera + 0xf8, 0.f, horizontal);
    const bool y = ease_offset(camera + 0xfc, height, memory.Read(camera + 0xe0));
    const bool z = ease_offset(camera + 0x100, 0.f, horizontal);
    return x || y || z;
}

// Match a wide interaction shot to the main gameplay camera it interrupted.
inline bool Targeting(U32 mode) {
    return mode == KeepOnMode || mode == ParallelMode || mode == BattleMode;
}

inline bool HopFollow(U32 mode) {
    return mode == 0 || mode == 1 || mode == 16 || mode == 21;
}

struct PullbackReturnAim {
    U32 camera = 0, player = 0, form = 0, scene = 0;
    float gameplay_radius = 0;
    std::optional<float> gameplay_orbit; // desired distance before the native wall test
    bool pulled_back = false, awaiting_landing = false, target_view = false;
    std::optional<int> landing_pitch;

    void EndFraming() {
        pulled_back = false;
        awaiting_landing = false;
        landing_pitch.reset();
    }

    std::optional<float> GameplayOrbit(U32 cam, U32 actor, U32 player_form, U32 room) const {
        if (camera == cam && player == actor && form == player_form && scene == (room & 65535) &&
            !pulled_back)
            return gameplay_orbit;
        return {};
    }

    template <class Memory>
    void ObserveView(Memory& memory, U32 cam, const Hook& orbit = {},
                     std::optional<float> returning_to = {}) {
        const U32 game = memory.Read(cam + 0xa0).value_or(0);
        const U32 main = game + 0x408;
        const U32 index = memory.Read(game + 0xa78).value_or(~0u) >> 16;
        if (!game || index > 3) {
            *this = {};
            return;
        }
        if (cam != main + index * 0x198)
            return; // only the camera publishing the active view
        const auto owner = Hook::Player(memory, game, main, true);
        const auto room = memory.Read(game + 0x148);
        if (!owner || !room) {
            *this = {};
            return;
        }
        if (main != camera || (*owner)[0] != player || (*owner)[1] != form ||
            (*room & 65535) != scene) {
            *this = {};
            camera = main;
            player = (*owner)[0];
            form = (*owner)[1];
            scene = *room & 65535;
        }
        const U32 mode = memory.Read(cam + 0x158).value_or(~0u) & 65535;
        const U32 setting = memory.Read(cam + 0x154).value_or(~0u) >> 16;
        const bool ordinary =
            index == 0 && (mode == 0 || mode == FreeCameraMode) && NormalParams(memory, setting);
        // KEEPON/BATTLE can precede TALK. Retain the last gameplay distance
        // for comparison, but targeting by itself never arms a return.
        // The first NORMAL frame after losing a target can still publish
        // battle distance. Keep the pre-lock sample through that frame too.
        if (index == 0 && Targeting(mode)) {
            target_view = true;
            EndFraming();
            return;
        }
        if (index == 0 && target_view && HopFollow(mode) &&
            !(memory.Read(player + 0x94).value_or(1) & 1) && NormalParams(memory, setting)) {
            // The released hop still publishes temporary distances until landing.
            EndFraming();
            return;
        }
        target_view = false;
        if (index == 0 && mode == 0 && (memory.Read(cam + 0x170).value_or(0) & 8)) {
            EndFraming();
            return;
        }
        if (!ordinary && index == 0 && mode != 11 && mode != 0) {
            *this = {};
            return;
        }

        // Use the native eye-to-aim distance. A subcamera's stored orbit radius
        // can differ substantially from the actual view.
        float squared = 0;
        for (unsigned axis = 0; axis < 3; ++axis) {
            const auto eye = memory.Read(cam + 0x5c + 4 * axis),
                       at = memory.Read(cam + 0x50 + 4 * axis);
            if (!eye || !at) {
                *this = {};
                return;
            }
            const float delta = std::bit_cast<float>(*eye) - std::bit_cast<float>(*at);
            squared += delta * delta;
        }
        const float radius = std::sqrt(squared);
        if (!std::isfinite(radius) || radius < 1) {
            *this = {};
            return;
        }
        const bool wide = gameplay_radius >= 30 && radius >= 1.25f * gameplay_radius;
        if (!ordinary) {
            awaiting_landing = false;
            landing_pitch.reset();
            pulled_back |= wide;
        } else if (!pulled_back || (mode == 0 && !wide)) {
            // Once NORMAL has restored its framing, later stick input is unrelated.
            EndFraming();
            gameplay_radius = radius;
            if (SupportedForm(form)) {
                const bool saved = mode == FreeCameraMode && orbit.saved && orbit.camera == cam &&
                                   orbit.player == player && orbit.form == form;
                // A second interruption can arrive before the first pullback
                // finishes. Keep its destination as the gameplay reference.
                if (mode == FreeCameraMode && returning_to)
                    gameplay_orbit = returning_to;
                else
                    gameplay_orbit =
                        saved ? std::optional{orbit.radius} : Hook::DesiredRadius(memory, cam);
                if (gameplay_orbit && !(*gameplay_orbit >= 30.f && *gameplay_orbit <= 1000.f))
                    gameplay_orbit.reset();
            }
        }
    }

    template <class Memory, class FloatRegisters>
    void Framing(Memory& memory, U32 cam, const FloatRegisters& fp, bool already_recovering,
                 U32 stack) {
        if (!pulled_back || cam != camera)
            return;
        const U32 game = camera - 0x408;
        if ((memory.Read(game + 0xa78).value_or(~0u) >> 16) != 0)
            return; // dormant main
        const auto owner = Hook{}.Target(memory, cam, true);
        const U32 mode = memory.Read(cam + 0x158).value_or(~0u) & 65535;
        const U32 setting = memory.Read(cam + 0x154).value_or(~0u) >> 16;
        const auto ground = memory.Read(player + 0x94);
        if (already_recovering || !owner || (*owner)[0] != player || (*owner)[1] != form ||
            (memory.Read(game + 0x148).value_or(~0u) & 65535) != scene || mode != FreeCameraMode ||
            !NormalParams(memory, setting) || (memory.Read(cam + 0x170).value_or(~0u) & 8) ||
            memory.Read(player + 0xdfc) != 0u || !ground || (!(*ground & 1) && !awaiting_landing) ||
            (memory.Read(player + 0x11db0).value_or(~0u) & 0xa0a000) ||
            (form == 3 && (memory.Read(player + 0x11db8).value_or(~0u) & 0x2300))) {
            EndFraming();
            return;
        }
        RecoverFollowPitch(memory, game, stack, landing_pitch, *ground & 1);
        if (!(*ground & 1))
            return;
        awaiting_landing = false;
        pulled_back = RecoverArrivalAim(memory, cam, fp) || landing_pitch.has_value();
    }
};

// NORMAL can still be restoring a scripted eye when the player starts orbiting.
// Preserve in-range gameplay orbits. Recover an interrupted handoff toward
// the standard gameplay range before the game tests the eye against walls.
struct ArrivalOrbit {
    U32 camera = 0, player = 0, form = 0, setting = 0;
    bool pending = false, begin_framing = false, follow_aim = false, check_distance = false;
    bool waiting_for_uncurl = false;
    std::optional<U32> scene;
    bool area_arrival = false;
    std::optional<int> follow_pitch;
    std::optional<float> return_radius;

    template <class Memory>
    void Observe(Memory& memory, U32 cam, U32 requested) {
        const auto game = memory.Read(cam + 0xa0);
        if (!game || cam != *game + 0x408)
            return; // subcamera mode requests do not own this record
        const auto mode = memory.Read(cam + 0x158).value_or(~0u) & 65535;
        if (mode == FreeCameraMode && requested == FreeCameraMode)
            return;
        const auto state = memory.Read(cam + 0x154), phase = memory.Read(cam + 0x170);
        const auto index = memory.Read(*game + 0xa78).value_or(~0u) >> 16;
        const bool takeover = index == 0 && requested == FreeCameraMode && mode < FreeCameraMode;
        if ((mode != 0 && !takeover) || (requested != 0 && requested != FreeCameraMode) || !state ||
            !phase || index > 3) {
            *this = {};
            return;
        }
        Hook validator;
        const auto identity = validator.Target(memory, cam + index * 0x198);
        if (!identity || memory.Read(cam + 0xa4) != (*identity)[0]) {
            *this = {};
            return;
        }
        follow_pitch.reset();
        follow_aim = false;
        check_distance = takeover;
        waiting_for_uncurl = takeover && (*identity)[1] == 1 &&
                             (memory.Read((*identity)[0] + 0x11db8).value_or(0) & GoronCurled);
        const U32 next_setting = *state >> 16;
        const bool same_owner = camera == cam && player == (*identity)[0] && form == (*identity)[1];
        const auto room = memory.Read(*game + 0x148);
        const std::optional<U32> next_scene =
            room ? std::optional<U32>(*room & 65535) : std::nullopt;
        // The exit shot (setting 80) may lead back into the same scene.
        // Across a load, camera and player addresses can both be reused.
        const bool entered_area = (scene && next_scene && scene != next_scene) || setting == 80;
        area_arrival = index == 0 && mode == 0 &&
                       (entered_area || (same_owner && pending && area_arrival)) &&
                       NormalParams(memory, next_setting).has_value();
        scene = next_scene;
        if (!same_owner || setting != next_setting)
            return_radius.reset();
        if (index != 0) {
            // While a temporary camera owns the view, the dormant NORMAL main
            // camera still has its gameplay radius. Save it before the game
            // copies the outgoing shot into it. An established free orbit
            // already has its own retained distance and never arms this path.
            camera = cam;
            player = (*identity)[0];
            form = (*identity)[1];
            setting = next_setting;
            if (!return_radius) {
                if (const auto bits = memory.Read(cam + 0xf0)) {
                    const float distance = std::bit_cast<float>(*bits);
                    if (distance >= 30.f && distance <= 1000.f)
                        return_radius = Destination(memory, distance);
                }
            }
            pending = return_radius.has_value();
            begin_framing = pending;
            return;
        }

        // Phase 20 is the native transition into NORMAL. A setting switch can
        // also be visible before NORMAL has published that phase.
        const bool transition = (*phase >> 16) == 20 || (same_owner && setting != next_setting);
        pending = area_arrival || transition || (same_owner && pending);
        camera = cam;
        player = (*identity)[0];
        form = (*identity)[1];
        setting = next_setting;
        if (pending && !transition && (*phase >> 16) == 1) {
            const auto bits = memory.Read(cam + 0xf0);
            if (bits) {
                const float distance = std::bit_cast<float>(*bits);
                const auto bound = Destination(memory, distance);
                if (!bound || std::abs(distance - *bound) < .1f) {
                    pending = false;
                    area_arrival = false;
                    return_radius.reset();
                }
            }
        }
        begin_framing = pending;
    }

    template <class Memory>
    std::optional<float> Destination(Memory& memory, float distance) const {
        if (!NormalParams(memory, setting))
            return {};
        const auto low = NormalRadius(memory, GameplaySetting, player, form, true);
        const auto high = NormalRadius(memory, GameplaySetting, player, form);
        if (!low || !high || *low > *high || !std::isfinite(distance))
            return {};
        // During area entry NORMAL is still pulling out toward the walking
        // radius. Entering its valid range does not finish that pullback.
        if (area_arrival)
            return *high;
        return std::clamp(distance, *low, *high);
    }

    // Called once per native free-camera update. Hook::Radius applies this
    // desired distance before wall collision.
    template <class Memory>
    void Step(Memory& memory, Hook& orbit) {
        if (!pending && !check_distance && !waiting_for_uncurl && !follow_pitch && !follow_aim) {
            // Goron can curl and stand entirely within one free-camera session.
            // In that case there is no ChangeMode handoff to arm the return.
            if (!orbit.saved || orbit.form != 1 ||
                memory.Read(orbit.camera + 0xa0) != orbit.camera - 0x408 ||
                memory.Read(orbit.camera - 0x408 + 0xa78).value_or(~0u) >> 16)
                return;
            const auto flags = memory.Read(orbit.player + 0x11db8);
            const U32 row = memory.Read(orbit.camera + 0x154).value_or(0) >> 16;
            if (!flags || !NormalParams(memory, row))
                return;
            const auto cap = NormalRadius(memory, GameplaySetting, orbit.player, 1, false, true);
            if (!cap || orbit.radius > *cap + .001f)
                return;
            if (!(*flags & GoronCurled)) {
                // An already-standing orbit can also inherit the curled cap.
                // Match the saved pre-collision radius, never the visible eye.
                if (std::abs(orbit.radius - *cap) > .001f ||
                    !(memory.Read(orbit.player + 0x94).value_or(0) & 1))
                    return;
            }
            camera = orbit.camera;
            player = orbit.player;
            form = orbit.form;
            setting = row;
            waiting_for_uncurl = true;
        }
        if (return_radius && begin_framing) {
            // Some temporary cameras also run a free-camera update. Wait until
            // the main camera owns the view before consuming its saved radius.
            const auto game = memory.Read(camera + 0xa0);
            const U32 index = game ? memory.Read(*game + 0xa78).value_or(~0u) >> 16 : ~0u;
            if (index >= 1 && index <= 3)
                return;
        }
        const auto phase = memory.Read(camera + 0x170).value_or(~0u);
        // The setting at the mode request can already be obsolete when the
        // orbit handler runs. Camera, actor and form identify the owner.
        const auto live_setting = memory.Read(camera + 0x154).value_or(~0u) >> 16;
        const bool changed = live_setting != setting;
        if (orbit.camera != camera || orbit.player != player || orbit.form != form ||
            memory.Read(player + 0xdfc).value_or(~0u) != 0 ||
            (memory.Read(player + 0x11db0).value_or(~0u) & 0x8000) ||
            (changed && !NormalParams(memory, live_setting))) {
            *this = {};
            return;
        }
        // An outgoing action can own a target for one more camera tick.
        if (check_distance && (phase & 8))
            return;
        if (phase & 8) {
            *this = {};
            return;
        }
        setting = live_setting;
        // The C-stick may take over while Goron is curled. Recovery can
        // finish at the shorter radius several ticks before he stands up.
        const bool uncurled = waiting_for_uncurl &&
                              !(memory.Read(player + 0x11db8).value_or(GoronCurled) & GoronCurled);
        if (uncurled)
            waiting_for_uncurl = false;
        if (check_distance || uncurled) {
            check_distance = false;
            if (!pending || uncurled) {
                const auto bound = Destination(memory, orbit.radius);
                if (!bound || (!pending && std::abs(*bound - orbit.radius) < .1f))
                    return;
                // The curled orbit falls below the walking range. Its nearest
                // bound is the walking minimum, but normal follow settles at
                // the standing radius, including when a roll ends mid-recovery.
                return_radius = NormalRadius(memory, GameplaySetting, player, form);
                pending = return_radius.has_value();
            }
        }

        // Only a witnessed arrival starts automatic framing. A subsequent row
        // can retarget pitch while it is recovering, never after manual input.
        if (begin_framing || (changed && follow_pitch)) {
            follow_pitch = NormalFollowPitch(memory, setting);
            if (begin_framing && follow_pitch)
                follow_aim = true;
            begin_framing = false;
        }
        if (!pending)
            return;
        const auto bound = Destination(memory, return_radius.value_or(orbit.radius));
        if (!bound) {
            *this = {};
            return;
        }
        // A checked destination makes even a short inherited radius a valid
        // starting point. Recover before the native collision check each tick.
        orbit.saved = true;
        const float remaining = *bound - orbit.radius;
        if (std::abs(remaining) < .1f) {
            orbit.radius = *bound;
            pending = false;
            area_arrival = false;
            return_radius.reset();
            return;
        }
        orbit.radius += remaining * .1f;
    }

    // At the non-target radius site the game has already applied stick input
    // and clamped the spherical angles, but hasn't built the eye or tested walls.
    template <class Memory, class Registers, class FloatRegisters>
    void Framing(Memory& memory, const Registers& regs, const FloatRegisters& fp) {
        if ((!follow_pitch && !follow_aim) || regs[4] != camera)
            return;
        const auto flags = memory.Read(player + 0x11db0);
        constexpr U32 special_player_states =
            0x800000 | 0x202000; // mounted or alternate aim branch
        if (!flags || (*flags & special_player_states)) {
            follow_pitch.reset();
            follow_aim = false;
            return;
        }
        if (follow_pitch) {
            const auto game = memory.Read(camera + 0xa0);
            if (game)
                RecoverFollowPitch(memory, *game, regs[13], follow_pitch);
            else
                follow_pitch.reset();
        }
        if (follow_aim)
            follow_aim = RecoverArrivalAim(memory, camera, fp);
    }
};

// Observe DOORC, TALK, or first-person/item aiming before returning to NORMAL.
// Keep native distance for the resulting free-camera session; do not choose
// a guessed distance or start a second interpolation on top of the game.
struct EntryRecoveryOrbit {
    U32 camera = 0, player = 0, form = 0;
    enum class DestinationSource { Native, FormChange, Dialogue, Door, GameplayOrbit };
    DestinationSource source = DestinationSource::Native;
    bool pending = false, active = false;
    std::optional<U32> return_scene;
    std::optional<float> return_radius;

    static bool Aiming(U32 mode) {
        return mode == 6 || mode == 12 || mode == 13;
    }

    // During an interrupted aim the dormant main camera also receives NORMAL
    // updates. Only the main camera owning the view may finish that return.
    template <class Memory>
    bool WaitingForMain(Memory& memory, U32 cam) {
        if (!return_scene)
            return false;
        const U32 game = camera - 0x408;
        const auto room = memory.Read(game + 0x148);
        const U32 index = memory.Read(game + 0xa78).value_or(~0u) >> 16;
        if (!room || (*room & 65535) != *return_scene || index > 3) {
            *this = {};
            return false;
        }
        if (source == DestinationSource::GameplayOrbit && index != 0) {
            *this = {};
            return false;
        }
        if (!pending || (cam == camera && index == 0))
            return false; // Owned/Target validate the returning main
        if (memory.Read(cam + 0xa0) != game || cam < camera || cam > camera + 3 * 0x198 ||
            (cam - camera) % 0x198 != 0)
            return false;
        const auto owner = Hook::Player(memory, game, camera, false);
        const auto context = memory.Read(GuestAddress::UiContextPointer);
        if (!context || !*context || memory.Read(*context + 0x16c) != game || !owner ||
            (*owner)[0] != player || (*owner)[1] != form) {
            *this = {};
            return false;
        }
        return true;
    }

    template <class Memory>
    bool Owned(Memory& memory, U32 cam) {
        Hook validator;
        const auto identity = validator.Target(memory, cam);
        const auto game = memory.Read(cam + 0xa0);
        return identity && game && cam == *game + 0x408 && cam == camera &&
               (*identity)[0] == player && (*identity)[1] == form;
    }

    template <class Memory>
    void Observe(Memory& memory, U32 cam, U32 requested, const Hook& orbit,
                 const PullbackReturnAim& gameplay = {}) {
        if (WaitingForMain(memory, cam))
            return;
        Hook validator;
        const auto identity = validator.Target(memory, cam);
        const auto game = memory.Read(cam + 0xa0), state = memory.Read(cam + 0x154),
                   phase = memory.Read(cam + 0x170), mode = memory.Read(cam + 0x158);
        if (!identity || !game || cam != *game + 0x408 || !state || !phase || !mode) {
            *this = {};
            return;
        }
        const U32 previous = *mode & 65535;
        const bool aiming = Aiming(previous);
        const bool bow_after_lock =
            requested == 12 &&
            (previous == BattleMode || previous == KeepOnMode || (previous == 0 && (*phase & 8)));
        const bool entering_aim =
            ((previous == 0 || previous == FreeCameraMode) && Aiming(requested)) || bow_after_lock;
        if ((*state >> 16) ==
            8) { // DOORC can reject several mode requests before releasing the view.
            const auto room = memory.Read(*game + 0x148);
            if (source != DestinationSource::Door || camera != cam || player != (*identity)[0] ||
                form != (*identity)[1] || !room || return_scene != (*room & 65535)) {
                *this = {};
                camera = cam;
                player = (*identity)[0];
                form = (*identity)[1];
                source = DestinationSource::Door;
                if (room) {
                    return_scene = *room & 65535;
                    return_radius = gameplay.GameplayOrbit(cam, player, form, *room);
                }
            }
            pending = true;
            active = false;
            return;
        }

        // Item aim can interrupt an unfinished return. Transfer its destination
        // before retiring the outgoing view, while the main eye is still moving.
        if ((entering_aim || aiming) && (pending || active) && return_radius)
            source = DestinationSource::Native;
        if (source == DestinationSource::GameplayOrbit) {
            // A request can be rejected while the stick still owns the view.
            // Retire the return once another mode actually owns the camera.
            if (previous == FreeCameraMode && !entering_aim)
                return;
            if (entering_aim)
                source = DestinationSource::Native;
            else
                *this = {};
        }
        if ((source == DestinationSource::Door && (aiming || entering_aim || previous == 11)) ||
            ((source == DestinationSource::Dialogue || source == DestinationSource::FormChange) &&
             (requested != FreeCameraMode || aiming)))
            *this = {};
        if (return_scene || entering_aim || aiming) {
            if ((memory.Read((*identity)[0] + 0x11db0).value_or(~0u) & 0x8000) ||
                memory.Read((*identity)[0] + 0xdfc) != 0u) {
                *this = {};
                return;
            }
            if (camera != cam || player != (*identity)[0] || form != (*identity)[1])
                *this = {};
        }
        if (entering_aim) {
            const auto room = memory.Read(*game + 0x148);
            if (!room || !NormalParams(memory, *state >> 16)) {
                *this = {};
                return;
            }
            // A second aim during pullback still belongs to the original orbit.
            if (bow_after_lock) {
                // SUBJECT can follow BATTLE directly or through one NORMAL tick.
                // Neither outgoing eye is the gameplay orbit to restore on exit.
                return_radius = gameplay.GameplayOrbit(cam, (*identity)[0], (*identity)[1], *room);
                if (!return_radius)
                    return_radius =
                        NormalRadius(memory, GameplaySetting, (*identity)[0], (*identity)[1]);
            } else if (!return_radius) {
                const auto desired =
                    (previous == FreeCameraMode && orbit.saved && orbit.camera == cam &&
                     orbit.player == (*identity)[0] && orbit.form == (*identity)[1])
                        ? std::optional{orbit.radius}
                        : Hook::DesiredRadius(memory, cam);
                if (desired && *desired >= 30.f && *desired <= 1000.f)
                    return_radius = desired;
            }
            camera = cam;
            player = (*identity)[0];
            form = (*identity)[1];
            return_scene = *room & 65535;
            pending = false;
            active = false;
            return;
        }
        if (return_radius && !pending && !active && !aiming)
            *this = {}; // request was declined
        if ((previous == 11 || aiming) &&
            (requested == previous || requested == 0 || requested == FreeCameraMode ||
             (aiming && Aiming(requested)))) {
            // The hook runs before ChangeMode: TALK/FIRSTPERSON is still visible here,
            // even when the requested FREECAMERA handler runs later as31.
            camera = cam;
            player = (*identity)[0];
            form = (*identity)[1];
            pending = true;
            active = false;
            if (!aiming)
                return_radius.reset();
            return_scene.reset();
            if (aiming) {
                if (const auto room = memory.Read(*game + 0x148))
                    return_scene = *room & 65535;
            }
            return;
        }
        if (!Owned(memory, cam)) {
            *this = {};
            return;
        }
        if (pending) {
            if (requested == FreeCameraMode) {
                // The main handler confirms entry in Native(). A request alone
                // can still be followed by another subcamera update.
                if (!return_scene) {
                    pending = false;
                    active = true;
                }
            } else if (requested != 0)
                *this = {};
            else if ((*phase >> 16) == 1) {
                // Phase1 alone is insufficient: the lens and orbit can still
                // be recovering for several updates after a textbox closes.
                const auto lens = NormalFov(memory, *state >> 16);
                const auto radius = NormalRadius(memory, GameplaySetting, player, form);
                const auto lens_bits = memory.Read(cam + 0x110),
                           radius_bits = memory.Read(cam + 0xf0);
                if (lens && radius && lens_bits && radius_bits &&
                    std::abs(std::bit_cast<float>(*lens_bits) - *lens) < .1f &&
                    std::isfinite(std::bit_cast<float>(*radius_bits)) &&
                    std::bit_cast<float>(*radius_bits) >= *radius - .1f)
                    *this = {};
            }
        } else if (active && requested != FreeCameraMode)
            *this = {};
    }

    // Let the native pullback advance. If its stick-dependent destination
    // would stall or reverse the return, feed the saved goal to its own easing.
    template <class FloatRegisters>
    void ReturnDistance(U32 cam, FloatRegisters& fp) const {
        if (!active || !return_radius || cam != camera)
            return;
        const float previous = std::bit_cast<float>(fp[1]), target = std::bit_cast<float>(fp[0]);
        const float remaining = *return_radius - previous;
        if (std::isfinite(target) && std::isfinite(previous) &&
            (source != DestinationSource::Native ||
             (target - previous) * (remaining >= 0 ? 1.f : -1.f) < .1f))
            fp[0] = std::bit_cast<U32>(*return_radius);
    }

    template <class Memory, class Registers>
    void FinishReturn(Memory& memory, const Registers& regs, Hook& orbit) {
        if (!active || !return_radius || regs[4] != camera)
            return;
        const auto previous = memory.Read(camera + 0xf0), next = memory.Read(regs[13]);
        if (!previous || !next)
            return;
        const float goal = *return_radius;
        const float before = std::bit_cast<float>(*previous) - goal,
                    after = std::bit_cast<float>(*next) - goal;
        if (!std::isfinite(before) || !std::isfinite(after))
            return;
        if (before * after > 0 && std::abs(before) > .1f && std::abs(after) > .1f)
            return;
        // Hand the pre-collision radius back to the ordinary free camera.
        orbit.camera = camera;
        orbit.player = player;
        orbit.form = form;
        orbit.radius = goal;
        orbit.saved = true;
        *this = {};
    }

    template <class Memory>
    bool Native(Memory& memory, U32 cam) {
        if (WaitingForMain(memory, cam))
            return false;
        const auto mode = memory.Read(cam + 0x158);
        if (!Owned(memory, cam) || !mode || (*mode & 65535) != FreeCameraMode) {
            *this = {};
            return false;
        }
        if (return_radius && (!NormalParams(memory, memory.Read(cam + 0x154).value_or(0) >> 16) ||
                              memory.Read(player + 0xdfc) != 0u ||
                              (source != DestinationSource::GameplayOrbit &&
                               (memory.Read(player + 0x11db0).value_or(~0u) & 0x8000)))) {
            *this = {};
            return false;
        }
        if (source == DestinationSource::Dialogue &&
            (memory.Read(player + 0x11db0).value_or(~0u) & 0x800000)) {
            *this = {};
            return false;
        }
        if (source == DestinationSource::FormChange &&
            NormalRadius(memory, GameplaySetting, player, form) != return_radius) {
            *this = {};
            return false;
        }
        if (pending) {
            pending = false;
            active = true;
        }
        return active;
    }
};

// Fixed and room-entry views can use the main camera or a temporary slot.
template <class Memory>
bool FixedView(Memory& memory, U32 setting) {
    if (!setting || setting >= 0x5b)
        return false;
    const auto modes = memory.Read(GuestAddress::CameraSettingsTable + setting * 12 + 8);
    if (!modes || !*modes)
        return false;
    switch (memory.Read(*modes).value_or(0)) {
    case 0x40020:
    case 0x70021:
    case 0x10022: // FIXED1/2/3
    case 0x30029: // UNIQUE0 room-entry overview
        return true;
    default:
        return false;
    }
}

struct ScriptedViewReturn {
    U32 camera = 0, player = 0, form = 0, scene = 0, last_bits = 0;
    bool pending = false, active = false, fixed = false, form_changed = false, talk = false;
    std::optional<float> talk_orbit;

    // Observe which camera actually publishes the view, including scripted
    // cameras that never request a free-camera mode change.
    template <class Memory>
    void ObserveView(Memory& memory, U32 cam, const PullbackReturnAim& aim = {}) {
        const auto game = memory.Read(cam + 0xa0);
        if (!game || !*game) {
            *this = {};
            return;
        }
        const U32 main = *game + 0x408;
        const U32 index = memory.Read(*game + 0xa78).value_or(~0u) >> 16;
        if (index > 3) {
            *this = {};
            return;
        }
        if (cam != main + index * 0x198)
            return;
        const U32 mode = memory.Read(cam + 0x158).value_or(~0u) & 65535;
        const U32 setting = memory.Read(cam + 0x154).value_or(~0u) >> 16;
        const bool fixed_view = mode == 0 && FixedView(memory, setting);
        // TALK can push in or pull back. The saved gameplay orbit is from
        // before TALK took ownership, even if the visible eye was against a wall.
        // pulled_back independently controls aim recovery for wide shots.
        const bool dialogue = index == 0 && mode == 11 && (aim.gameplay_orbit || aim.pulled_back);
        if (index == 0 && !fixed_view && !dialogue) {
            if (camera == main && mode == FreeCameraMode)
                return;
            // NORMAL may publish several frames before the stick takes over.
            // Expire the handoff once NORMAL has restored the view on its own.
            if (camera == main && pending && mode == 0 &&
                Hook::Player(memory, *game, main, true) == std::array<U32, 2>{player, form} &&
                (memory.Read(*game + 0x148).value_or(~0u) & 65535) == scene &&
                memory.Read(player + 0xdfc) == 0u &&
                (talk || (!(memory.Read(player + 0x11db0).value_or(~0u) & 0x8000) &&
                          !(memory.Read(cam + 0x170).value_or(~0u) & 8)))) {
                const auto fov = NormalFov(memory, setting);
                const auto high = NormalRadius(memory, GameplaySetting, player, form);
                const auto lens = memory.Read(cam + 0x110), radius = memory.Read(cam + 0xf0);
                // A temporary camera can return through several NORMAL updates
                // before stick input. Keep its lens handoff while NORMAL is
                // settling toward the gameplay FOV, without taking over its orbit.
                if (!fixed && !form_changed && !talk && fov && lens) {
                    const float current = std::bit_cast<float>(*lens);
                    const float error = current - *fov;
                    const float previous_error = std::bit_cast<float>(last_bits) - *fov;
                    if (std::isfinite(current) && current > 0.f && current < 170.f &&
                        std::abs(error) > .1f &&
                        (!last_bits || (error * previous_error > 0.f &&
                                        std::abs(error) <= std::abs(previous_error)))) {
                        last_bits = *lens;
                        return;
                    }
                }
                if (talk && ((talk_orbit && aim.pulled_back) ||
                             (fov && lens && std::abs(std::bit_cast<float>(*lens) - *fov) > .1f)))
                    return;
                if (talk_orbit && NormalParams(memory, setting)) {
                    const auto desired = Hook::DesiredRadius(memory, cam);
                    const auto low = NormalRadius(memory, GameplaySetting, player, form, true);
                    const bool transitioning = (memory.Read(cam + 0x170).value_or(0) >> 16) == 20;
                    if (transitioning ||
                        (desired && low && high && std::abs(*desired - *talk_orbit) > .1f &&
                         (*desired < *low - .1f || *desired > *high + .1f)))
                        return;
                }
                if (form_changed && radius && high && NormalParams(memory, setting)) {
                    const auto low = NormalRadius(memory, GameplaySetting, player, form, true);
                    const float distance = std::bit_cast<float>(*radius);
                    if (low && (distance < *low - .1f || distance > *high + .1f))
                        return;
                }
                if (fov && high && lens && radius && fixed &&
                    (std::abs(std::bit_cast<float>(*lens) - *fov) > .1f ||
                     std::bit_cast<float>(*radius) > *high + .1f))
                    return;
            }
            *this = {};
            return;
        }
        const auto ctx = memory.Read(GuestAddress::UiContextPointer);
        const auto identity = Hook::Player(memory, *game, main, true);
        const auto room = memory.Read(*game + 0x148);
        if (!ctx || !*ctx || memory.Read(*ctx + 0x16c) != game ||
            memory.Read(main + 0xa0) != game ||
            ((memory.Read(*game + 0x13c).value_or(0) >> 8) & 255) != 4 || !identity || !room) {
            *this = {};
            return;
        }
        // The transformation subcamera can publish the old orbit for several
        // frames after the player's form changes. Track that change across
        // publications, before the main camera can inherit it as a new orbit.
        form_changed = index != 0 && pending && camera == main && player == (*identity)[0] &&
                       scene == (*room & 65535) && (form_changed || form != (*identity)[1]);
        camera = main;
        player = (*identity)[0];
        form = (*identity)[1];
        scene = *room & 65535;
        pending = true;
        active = false;
        fixed = fixed_view;
        talk = dialogue;
        last_bits = 0;
        talk_orbit = dialogue ? aim.gameplay_orbit : std::nullopt;
    }

    // Returns true once, when the native radius step takes ownership of the return.
    template <class Memory>
    bool Step(Memory& memory, U32 cam, EntryRecoveryOrbit& orbit, PullbackReturnAim& aim) {
        if ((!pending && !active) || cam != camera)
            return false;
        const U32 game = cam - 0x408;
        const U32 index = memory.Read(game + 0xa78).value_or(~0u) >> 16;
        if (index >= 1 && index <= 3)
            return false; // dormant main may update behind the shot
        const auto room = memory.Read(game + 0x148);
        if (!room || (*room & 65535) != scene) {
            *this = {};
            return false;
        }
        Hook validator;
        const auto identity = validator.Target(memory, cam, true);
        const auto mode = memory.Read(cam + 0x158), state = memory.Read(cam + 0x154),
                   bits = memory.Read(cam + 0x110), phase = memory.Read(cam + 0x170);
        const auto fov = state ? NormalFov(memory, *state >> 16) : std::optional<float>{};
        if (!identity || (*identity)[0] != player || (*identity)[1] != form || !mode ||
            (*mode & 65535) != FreeCameraMode || !bits || !phase ||
            (!fov && !(form_changed && state && NormalParams(memory, *state >> 16))) ||
            memory.Read(player + 0xdfc) != 0u) {
            *this = {};
            return false;
        }
        const auto flags = memory.Read(player + 0x11db0);
        if (!flags) {
            *this = {};
            return false;
        }
        if ((*phase & 8) || (*flags & 0x8000)) {
            // TALK can release its actor before clearing the targeting flags.
            // Wait for the release only on the witnessed conversation handoff.
            if (!(talk && pending))
                *this = {};
            return false;
        }
        if (form == 3) {
            const auto flags = memory.Read(player + 0x11db8);
            if (!flags || (*flags & 0x2300)) {
                *this = {};
                return false;
            }
        }
        const float current = std::bit_cast<float>(*bits);
        // Read the lens delivered by the handoff itself. The last rendered
        // subcamera sample can lag that value by one simulation update.
        if (!std::isfinite(current) || current <= 0.f || current >= 170.f ||
            (active && last_bits != *bits)) {
            *this = {};
            return false;
        }
        // Room entrances may publish the fixed shot before any gameplay view.
        // The confirmed handoff owns its player-relative aim even when the
        // lens and orbit are already settled or finish on different ticks.
        if (pending && fixed) {
            aim.camera = cam;
            aim.player = player;
            aim.form = form;
            aim.scene = scene;
            aim.pulled_back = true;
            // Ejection can reach FREECAMERA one tick before Link touches down.
            // Let the ground camera restore both the pivot and its follow pitch.
            const auto ground = memory.Read(player + 0x94);
            aim.awaiting_landing = ground && !(*ground & 1);
            aim.landing_pitch =
                aim.awaiting_landing ? NormalFollowPitch(memory, *state >> 16) : std::nullopt;
        }
        bool returning_orbit = false;
        if (pending && (fixed || form_changed || talk_orbit) && SupportedForm(form) &&
            (form_changed || !orbit.return_radius)) {
            using Source = EntryRecoveryOrbit::DestinationSource;
            const auto goal =
                talk_orbit ? talk_orbit : NormalRadius(memory, GameplaySetting, player, form);
            const auto bits = memory.Read(cam + 0xf0);
            if (bits && goal) {
                const float radius = std::bit_cast<float>(*bits);
                // Even if the radius already matches on release, the next
                // stick update can choose a different pitch-dependent distance.
                bool needs_return = radius > *goal + .1f;
                if (form_changed)
                    needs_return = std::abs(radius - *goal) > .1f;
                if (talk)
                    needs_return = !(*flags & 0x800000);
                if (std::isfinite(radius) && needs_return) {
                    orbit.camera = cam;
                    orbit.player = player;
                    orbit.form = form;
                    orbit.return_scene = scene;
                    orbit.return_radius = goal;
                    orbit.pending = false;
                    orbit.active = true;
                    orbit.source = talk           ? Source::Dialogue
                                   : form_changed ? Source::FormChange
                                                  : Source::Native;
                    returning_orbit = true;
                }
            }
        }
        if (!fov) {
            *this = {};
            return returning_orbit;
        }
        pending = false;
        active = true;
        const float target = *fov;
        const float next =
            std::abs(current - target) < .1f ? target : current + (target - current) * .05f;
        last_bits = std::bit_cast<U32>(next);
        memory.Write(cam + 0x110, last_bits);
        if (next == target)
            *this = {};
        return returning_orbit;
    }
};

// Deku's free-stick handler uses one generic orbit on foot and in flight.
// Keep the ground follow distance over ledges and track flower flight separately.
struct DekuFreeCamera {
    struct State {
        U32 player, setting, scene, flags;
        bool grounded;
    };
    enum class Orbit { Untracked, GroundFollow, FlowerFlight };
    U32 camera = 0, player = 0, setting = 0, scene = 0, last_lens = 0;
    bool armed = false, recovering = false;
    Orbit orbit = Orbit::Untracked;
    std::optional<int> carried_pitch;
    int pitch_ceiling = 0;
    bool easing_flight_distance = false;
    bool release_flight_target = false;
    bool recover_arrival_aim = false;
    static constexpr int NormalPitchMax = 6371; // 35 degrees in native angle units

    template <class Memory>
    static std::optional<State> Read(Memory& memory, U32 cam, U32 expected_mode = FreeCameraMode,
                                     bool flight_entry = false) {
        Hook validator;
        const auto identity = validator.Target(memory, cam, true);
        const auto game = memory.Read(cam + 0xa0), mode = memory.Read(cam + 0x158),
                   phase = memory.Read(cam + 0x170), camera_setting = memory.Read(cam + 0x154);
        if (!identity || (*identity)[1] != 3 || !game || cam != *game + 0x408 || !mode ||
            (*mode & 65535) != expected_mode || !phase || !camera_setting)
            return {};
        const U32 actor = (*identity)[0];
        const auto player_flags_3 = memory.Read(actor + 0x11db8),
                   player_flags_1 = memory.Read(actor + 0x11db0),
                   ground_flags = memory.Read(actor + 0x94),
                   scene_word = memory.Read(*game + 0x148);
        if (!player_flags_3 || (*player_flags_3 & 0x100) || !player_flags_1 ||
            (*player_flags_1 & 0x808000) || !ground_flags || !scene_word ||
            memory.Read(actor + 0xdfc) != std::optional<U32>(0))
            return {};
        State state{actor, *camera_setting >> 16, *scene_word & 65535, *player_flags_3,
                    bool(*ground_flags & 1)};
        if (*phase & 8) {
            // A released lock can still be set on the outgoing camera. Step
            // rechecks the free camera after Hook::Entry handles the old bit.
            const bool leaving_hop = !state.grounded && !Flying(state) &&
                                     (HopFollow(expected_mode) || Targeting(expected_mode));
            if ((!leaving_hop && !(flight_entry && Flying(state))) || (*player_flags_1 & 0x222000))
                return {};
        }
        return state;
    }

    template <class Memory>
    static std::optional<float> Parameter(Memory& memory, U32 state, U32 mode, U32 index) {
        if (!state || state >= 0x5b)
            return {};
        const auto modes = memory.Read(GuestAddress::CameraSettingsTable + state * 12 + 8);
        if (!modes || !*modes)
            return {};
        const auto info = memory.Read(*modes + mode * 8),
                   params = memory.Read(*modes + mode * 8 + 4);
        if (!info || (*info != 0xa0002 && *info != 0xa0018) || !params || !*params)
            return {};
        const auto value = memory.Read(*params + index * 4);
        if (!value || (*value >> 16) != index)
            return {};
        return float(*value & 65535);
    }

    static bool Flying(const State& s) {
        return !s.grounded && (s.flags & 0x2200);
    }

    template <class Memory>
    void Observe(Memory& memory, U32 cam, U32 previous, U32 requested) {
        if (requested != FreeCameraMode) {
            if (cam == camera)
                *this = {};
            return;
        }
        if (HopFollow(previous) || Targeting(previous)) {
            const auto s = Read(memory, cam, previous);
            if (!s || (s->flags & 0x2200) || !NormalParams(memory, s->setting))
                return;
            // A fixed entrance can give NORMAL only its transition update (phase 20).
            const bool arrival = previous == 0 && s->grounded &&
                                 (memory.Read(cam + 0x170).value_or(0) >> 16) == 20;
            if (s->grounded && !arrival)
                return;
            *this = {};
            camera = cam;
            player = s->player;
            scene = s->scene;
            setting = s->setting;
            recover_arrival_aim = arrival;
            // Starting stick control mid-hop has no grounded FREECAMERA tick
            // to establish Deku's distance. Use the same orbit as at takeoff.
            if (!s->grounded)
                orbit = Orbit::GroundFollow;
            return;
        }
        if (previous != 5)
            return;
        const auto s = Read(memory, cam, 5, true);
        if (!s || !Flying(*s))
            return;
        *this = {};
        camera = cam;
        player = s->player;
        setting = s->setting;
        scene = s->scene;
        easing_flight_distance = true;
        // Sample the last displayed main view before FREECAMERA changes its aim.
        const U32 view = cam - 0x408 + 0x1f8;
        if (memory.Read(CameraLive::CameraPointer) != view)
            return;
        std::array<float, 3> ray;
        for (unsigned axis = 0; axis < 3; ++axis) {
            const auto eye = memory.Read(view + 0x28 + axis * 4),
                       at = memory.Read(view + 0x34 + axis * 4);
            if (!eye || !at)
                return;
            ray[axis] = std::bit_cast<float>(*eye) - std::bit_cast<float>(*at);
            if (!std::isfinite(ray[axis]))
                return;
        }
        const float horizontal = std::hypot(ray[0], ray[2]);
        if (std::hypot(horizontal, ray[1]) < 1.f)
            return;
        const int pitch = std::lround(std::atan2(ray[1], horizontal) * (32768.f / 3.14159265f));
        carried_pitch =
            std::clamp(pitch, -5461, 14563); // standing minimum and native 80-degree entry limit
        pitch_ceiling = std::max(*carried_pitch, NormalPitchMax);
        release_flight_target = (memory.Read(cam + 0x170).value_or(0) & 8) != 0;
    }

    template <class Memory>
    void CarryPitch(Memory& memory, U32 stack, bool flying) {
        if (!carried_pitch)
            return;
        // FREECAMERA has already processed sensitivity, inversion and acceleration.
        // Its signed vertical step is at +0x16. Preserve the yaw packed beside pitch.
        const auto velocity = memory.Read(camera + 0x14), angles = memory.Read(stack + 4);
        if (!velocity || !angles || (memory.Read(player + 0x11db0).value_or(~0u) & 0x202000)) {
            carried_pitch.reset();
            return;
        }
        if (!flying && pitch_ceiling > NormalPitchMax)
            pitch_ceiling -= std::max(1, (pitch_ceiling - NormalPitchMax + 7) / 8);
        const int next = std::clamp(*carried_pitch + static_cast<std::int16_t>(*velocity >> 16),
                                    -5461, pitch_ceiling);
        memory.Write(stack + 4, (*angles & 0xffff0000u) | static_cast<std::uint16_t>(next));
        if (next <= NormalPitchMax)
            carried_pitch.reset();
        else
            carried_pitch = next;
    }

    template <class Memory>
    void Step(Memory& memory, U32 cam) {
        const bool flight_entry = release_flight_target;
        release_flight_target = false;
        const auto s = Read(memory, cam, FreeCameraMode, flight_entry);
        if (!s) {
            *this = {};
            return;
        }
        const bool same_owner = camera == cam && player == s->player && scene == s->scene;
        if (flight_entry) {
            if (!same_owner || setting != s->setting || !Flying(*s)) {
                *this = {};
                return;
            }
            const auto phase = memory.Read(cam + 0x170);
            // On the first FREECAMERA tick a released flower target can still
            // select the target-aim branch, bypassing the flight orbit entirely.
            if (phase && (*phase & 8)) {
                if ((*phase >> 16) != 0) {
                    *this = {};
                    return;
                }
                memory.Write(cam + 0x170, *phase & ~8u);
            }
        }
        if (!same_owner || setting != s->setting) {
            if (same_owner && NormalParams(memory, s->setting)) {
                // A landing can select a new follow row on the very tick the
                // petals close. Carry the flight lens and its last-write guard
                // across compatible rows. Rebuild pitch and distance for this row.
                if (armed && !(NormalFov(memory, setting) && NormalFov(memory, s->setting)))
                    armed = recovering = false;
                if (orbit != Orbit::GroundFollow)
                    orbit = Orbit::Untracked;
                carried_pitch.reset();
                pitch_ceiling = 0;
                easing_flight_distance = false;
            } else {
                *this = {};
                camera = cam;
                player = s->player;
                scene = s->scene;
            }
            setting = s->setting;
        }
        if (!s->grounded || (s->flags & 0x2200))
            recover_arrival_aim = false;
        if (Flying(*s)) {
            armed = true;
            recovering = false;
            orbit = Orbit::FlowerFlight;
            return;
        }
        if (!armed)
            return;
        const auto normal = Parameter(memory, setting, s->grounded ? 0 : 1, 7);
        const auto bits = memory.Read(cam + 0x110);
        if (!normal || *normal < 30 || *normal >= 60 || !bits) {
            armed = recovering = false;
            return;
        }
        const float current = std::bit_cast<float>(*bits);
        if (!std::isfinite(current) || (!recovering && current < *normal) || current > 80.01f ||
            (recovering && *bits != last_lens)) {
            armed = recovering = false;
            return;
        }
        // Observed native fall: 80 -> 78.25 -> ... ->45, at 30 updates/sec.
        // Run once at handler entry, independent of how many projections draw.
        const float next =
            std::abs(current - *normal) < .1f ? *normal : current + (*normal - current) * .05f;
        last_lens = std::bit_cast<U32>(next);
        memory.Write(cam + 0x110, last_lens);
        recovering = true;
        if (next == *normal)
            armed = recovering = false;
    }

    template <class Memory, class FloatRegisters>
    void Distance(Memory& memory, U32 cam, FloatRegisters& floats, U32 stack) {
        const auto s = Read(memory, cam);
        if (!s)
            return;
        const float requested = std::bit_cast<float>(floats[0]);
        if (!std::isfinite(requested) || requested < 30)
            return;
        const bool owns_orbit =
            cam == camera && s->player == player && s->setting == setting && s->scene == scene;
        if ((s->grounded || (owns_orbit && orbit != Orbit::Untracked)) && !(s->flags & 0x2200)) {
            if (s->setting != GameplaySetting && !NormalParams(memory, s->setting))
                return;
            const auto normal = NormalRadius(memory, GameplaySetting, s->player, 3);
            if (!normal)
                return;
            if (owns_orbit && recover_arrival_aim) {
                const auto flags = memory.Read(s->player + 0x11db0).value_or(~0u);
                recover_arrival_aim =
                    s->grounded && !(flags & 0x202000) && RecoverArrivalAim(memory, cam, floats);
            }
            floats[0] = std::bit_cast<U32>(*normal);
            if (owns_orbit && orbit == Orbit::FlowerFlight) {
                CarryPitch(memory, stack, false);
                easing_flight_distance = false;
                const float previous = std::bit_cast<float>(floats[1]);
                const float rate = std::bit_cast<float>(floats[2]);
                if (s->grounded && !carried_pitch && std::abs(previous - *normal) < 1.f)
                    orbit = Orbit::GroundFollow;
                else if (rate > .2f)
                    floats[2] = std::bit_cast<U32>(.2f);
            } else if (owns_orbit && s->grounded)
                orbit = Orbit::GroundFollow;
            return;
        }
        if (!Flying(*s))
            return;
        const auto maximum = Parameter(memory, s->setting, 5, 2);
        if (!maximum)
            return;
        // NORMAL1 NUTSFLY parameters use Player_GetHeight(Deku)=36 and
        // height*.01*(.8 - (68/height)*-.2). 320 yields135.68, as captured.
        const float limit = *maximum * (36.f * .01f * (.8f - (68.f / 36.f) * -.2f));
        if (limit < 30 || limit > 1000)
            return;
        const float target = std::min(requested, limit);
        floats[0] = std::bit_cast<U32>(target);
        if (owns_orbit) {
            CarryPitch(memory, stack, true);
            if (easing_flight_distance) {
                const float previous = std::bit_cast<float>(floats[1]);
                const float rate = std::bit_cast<float>(floats[2]);
                if (std::abs(previous - target) < .5f)
                    easing_flight_distance = false;
                else if (rate > .12f)
                    floats[2] = std::bit_cast<U32>(.12f);
            }
        }
    }
};

}
