// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/camera_live.h"
#include "mm3d/guest_addresses.h"
#include "mm3d/guest_layout.h"
#include "mm3d/ui_layout.h"

namespace MM3D::FormCamera {

inline std::atomic<bool> diagnostics{false};
inline std::atomic<bool> use_c_stick_distance{false};
using CameraLive::U32;

// Each 12-byte setting points to a table of 8-byte mode records. The first
// word identifies the handler (low half) and parameter count (high half).
// The second points to tagged parameters. Check both halves before using
// a handler's offsets, since another mode can use the same slot differently.
namespace CameraTable {
constexpr U32 SettingCount = 0x5b;
constexpr U32 SettingStride = 12, ModePointer = 8, ModeStride = 8;
constexpr U32 Normal1 = 0x000a0002, Normal3 = 0x000a0018;
constexpr U32 Fixed1 = 0x00040020, Fixed2 = 0x00070021, Fixed3 = 0x00010022;
constexpr U32 RoomEntry = 0x00030029;
constexpr U32 FixedEntrance = 0x0004002b, Door = 0x00030046, Talk = 0x000d000e;

constexpr U32 ModesAddress(U32 setting) {
    return GuestAddress::CameraSettingsTable + setting * SettingStride + ModePointer;
}
} // namespace CameraTable

namespace CameraParam {
constexpr U32 MinimumRadius = 1, MaximumRadius = 2, Pitch = 3, Fov = 7;
} // namespace CameraParam

inline bool HopFollow(U32 mode) {
    return mode == CamMode::Normal || mode == CamMode::Jump || mode == CamMode::Still ||
           mode == CamMode::FreeFall;
}

inline bool SupportedForm(U32 form) {
    return form == LinkForm::Goron || form == LinkForm::Zora || form == LinkForm::Human;
}

// Restoration v110 free-camera radius smoothing, before native collision.
constexpr U32 PC = 0x46fe6c, Word = 0xedd40a3c, SVC = 0xffffb2;
constexpr U32 EntryPC = 0x46fad8, EntryWord = 0xe1a04000, EntrySVC = 0xffffb1;
constexpr U32 RadiusPC = 0x46ff48, RadiusWord = 0xe1a0200d, RadiusSVC = 0xffffb0;
constexpr U32 LockPC = 0x7cf16c, LockWord = 0xe2413009, LockSVC = 0xffffaf;
// NORMAL1 and NORMAL3 store their scaled maximum immediately after their minimum.
constexpr U32 Normal1Store = 0x4480a0, Normal3Store = 0x3e4098, LimitWord = 0xed840a02;
constexpr U32 Normal1SVC = 0xfffb74, Normal3SVC = 0xfffb75;
constexpr U32 GameplaySetting = CamSetting::Follow;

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
    return CameraLive::ChangeModeCodeMatches(memory) && CameraLive::DialogueCameraCodeMatches(memory);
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
    if (state == 0 || state >= CameraTable::SettingCount)
        return {};
    const auto modes = memory.Read(CameraTable::ModesAddress(state));
    if (!modes || !*modes)
        return {};
    const auto info = memory.Read(*modes), params = memory.Read(*modes + 4);
    if (!info || (*info != CameraTable::Normal1 && *info != CameraTable::Normal3) || !params ||
        !*params)
        return {};
    return params;
}

// A transformation can change the form without replacing the player actor.
// Both values must match before a saved camera adjustment can be reused.
using PlayerIdentity = std::array<U32, 2>;
namespace PlayerIndex {
enum : unsigned { Actor = 0, Form = 1 };
} // namespace PlayerIndex

struct Hook {
    U32 camera = 0, player = 0, form = 0;
    float radius = 0;
    bool saved = false, release_target = false;

    template <class Memory>
    std::optional<PlayerIdentity> Target(Memory& memory, U32 cam, bool include_deku = false,
                                         bool include_deity = false) {
        auto context = memory.Read(GuestAddress::UiContextPointer);
        if (!context || !*context)
            return {};
        auto game = memory.Read(*context + UiField::Game);
        if (!game || !*game)
            return {};
        auto type = memory.Read(*game + PlayField::StateWord),
             indices = memory.Read(*game + PlayField::CameraIndices);
        if (!type || ((*type >> 8) & 255) != 4 || !indices || (*indices >> 16) > 3 ||
            cam != PlayField::CameraAt(*game, *indices >> 16) ||
            memory.Read(cam + CamField::Game) != game)
            return {};
        return Player(memory, *game, cam, include_deku, include_deity);
    }

    template <class Memory>
    static std::optional<PlayerIdentity> Player(Memory& memory, U32 game, U32 cam, bool include_deku,
                                                bool include_deity = false) {
        auto actor = memory.Read(game + PlayField::Player);
        if (!actor || !*actor || memory.Read(cam + CamField::Player) != actor)
            return {};
        const auto id = memory.Read(*actor),
                   item_and_form = memory.Read(*actor + LinkField::ItemAndForm);
        if (!id || (*id & ActorIdAndCategory) != PlayerActor || !item_and_form ||
            (!SupportedForm(*item_and_form >> LinkField::FormShift) &&
             !(include_deku && (*item_and_form >> LinkField::FormShift) == LinkForm::Deku) &&
             !(include_deity && (*item_and_form >> LinkField::FormShift) == LinkForm::FierceDeity)))
            return {};
        return PlayerIdentity{*actor, *item_and_form >> LinkField::FormShift};
    }

    template <class Memory>
    U32 RequestedMode(Memory& memory, U32 camera_address, U32 requested_mode) {
        if (requested_mode != CamMode::Free)
            return requested_mode;
        // Restoration CalcCamera adds FREECAMERA to the ocarina's ITEM1
        // subcamera. Keep its native NORMAL mode while the instrument is out.
        // This uses camera ownership/state, not pad filtering, so note input
        // and the main gameplay camera remain untouched.
        const auto context = memory.Read(GuestAddress::UiContextPointer);
        const auto game =
            context && *context ? memory.Read(*context + UiField::Game) : std::optional<U32>{};
        if (game && *game &&
            camera_address == *game + PlayField::MainCamera + PlayField::CameraStride &&
            memory.Read(camera_address + CamField::Game) == game) {
            const auto type = memory.Read(*game + PlayField::StateWord),
                       camera_indices = memory.Read(*game + PlayField::CameraIndices),
                       state = memory.Read(camera_address + CamField::SettingWord);
            if (type && ((*type >> 8) & 255) == 4 && camera_indices && (*camera_indices >> 16) == 1 &&
                state && (*state >> 16) == CamSetting::Ocarina)
                return CamMode::Normal;
        }
        if (!game || camera_address != *game + PlayField::MainCamera)
            return requested_mode;
        const auto target = Target(memory, camera_address, true, true);
        if (!target)
            return requested_mode;
        const U32 previous_mode =
            memory.Read(camera_address + CamField::ModeWord).value_or(~0u) & 65535;
        const auto player_flags =
            memory.Read((*target)[PlayerIndex::Actor] + LinkField::Flags1).value_or(0);
        const auto player_target = memory.Read((*target)[PlayerIndex::Actor] + LinkField::FocusActor);
        // The native caller can also request FREECAMERA directly. Retain a
        // parallel lock only while the player still has the no-target flag.
        if ((previous_mode == CamMode::Parallel || previous_mode == CamMode::Free) &&
            (player_flags & PlayerStateFlags1::Parallel) && player_target == 0u)
            return CamMode::Parallel;
        if (previous_mode != CamMode::KeepOn && previous_mode != CamMode::Parallel &&
            previous_mode != CamMode::Battle && previous_mode != CamMode::Free)
            return requested_mode;
        const auto camera_target = memory.Read(camera_address + CamField::Target);
        if (!(player_flags & PlayerStateFlags1::Targeting) ||
            !(memory.Read(camera_address + CamField::FlagsAndPhase).value_or(0) & CameraLock) ||
            !camera_target || !*camera_target || player_target != camera_target)
            return requested_mode;
        const auto actor = memory.Read(*camera_target);
        if (!actor)
            return requested_mode;
        const U32 category = (*actor >> 16) & 255;
        constexpr U32 enemy_category = 5, boss_category = 9;
        return category == enemy_category || category == boss_category ? CamMode::Battle
                                                                       : CamMode::KeepOn;
    }

    template <class Memory>
    void ChangeMode(Memory& memory, U32 camera_address, U32 requested_mode) {
        if (camera_address == camera && requested_mode != CamMode::Free)
            *this = {};
        // Ordinary mode has already released lock-on, but Camera+170 bit3
        // can survive until the end of the next update. FREECAMERA reads it
        // earlier and otherwise aims at the old +BC target for one frame.
        if (const auto target = Target(memory, camera_address, true, true);
            requested_mode == CamMode::Free && target) {
            const U32 previous_mode =
                memory.Read(camera_address + CamField::ModeWord).value_or(~0u) & 65535;
            const auto player_flags = memory.Read((*target)[PlayerIndex::Actor] + LinkField::Flags1);
            const auto player_target =
                memory.Read((*target)[PlayerIndex::Actor] + LinkField::FocusActor);
            // BATTLE and the bow's SUBJECT view can both hand a released
            // target to FREECAMERA without another NORMAL camera update.
            release_target = previous_mode == CamMode::Normal ||
                             (player_target == 0u &&
                              (previous_mode == CamMode::Talk ||
                               ((previous_mode == CamMode::KeepOn || previous_mode == CamMode::Battle ||
                                 previous_mode == CamMode::RangedAim) &&
                                player_flags && !(*player_flags & PlayerStateFlags1::Targeting))));
        }
    }

    template <class Memory, class Registers>
    void Entry(Memory& memory, Registers& regs, bool native_orbit = false) {
        const U32 camera_address = regs[0];
        regs[4] = camera_address; // displaced MOV
        const auto target = Target(memory, camera_address, true, true);
        auto mode = memory.Read(camera_address + CamField::ModeWord),
             phase = memory.Read(camera_address + CamField::FlagsAndPhase);
        if (!target || !mode || (*mode & 65535) != CamMode::Free || !phase) {
            *this = {};
            return;
        }
        if (*phase & CameraLock) {
            // FREECAMERA tests bit 3 and +BC before it computes its aim.
            // On entry an action camera can leave both populated after the
            // player has released targeting. Radius smoothing runs too late.
            const bool stale_gameplay_target =
                (*phase >> 16) == 0 &&
                memory.Read(camera_address + CamField::Game) ==
                    camera_address - PlayField::MainCamera &&
                memory.Read(camera_address + CamField::Target).value_or(0) != 0 &&
                memory.Read((*target)[PlayerIndex::Actor] + LinkField::FocusActor) == 0u &&
                !(memory.Read((*target)[PlayerIndex::Actor] + LinkField::Flags1).value_or(~0u) &
                  (PlayerStateFlags1::Riding | PlayerStateFlags1::Parallel |
                   PlayerStateFlags1::Targeting)) &&
                NormalParams(memory,
                             memory.Read(camera_address + CamField::SettingWord).value_or(0) >> 16)
                    .has_value();
            if (release_target || stale_gameplay_target)
                memory.Write(camera_address + CamField::FlagsAndPhase, *phase & ~CameraLock);
        }
        release_target = false;
        // Deku shares stale lock-on flags. DekuFreeCamera sets its ground
        // and flower-flight distance targets before native smoothing.
        if ((*target)[PlayerIndex::Form] == LinkForm::Deku ||
            ((*target)[PlayerIndex::Form] == LinkForm::FierceDeity && !use_c_stick_distance.load())) {
            *this = {};
            return;
        }
        // A door/dialogue/first-person takeover inherits a temporary close orbit. Let native
        // FREECAMERA recover it instead of capturing it as a permanent radius.
        if (native_orbit) {
            *this = {};
            return;
        }
        if (saved && camera == camera_address && player == (*target)[PlayerIndex::Actor] &&
            form == (*target)[PlayerIndex::Form] && (*phase >> 16) != 0)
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
        player = (*target)[PlayerIndex::Actor];
        form = (*target)[PlayerIndex::Form];
        radius = distance;
        saved = distance >= 30.f;
    }

    template <class Memory>
    static std::optional<float> DesiredRadius(Memory& memory, U32 cam) {
        float distance_squared = 0;
        for (unsigned axis = 0; axis < 3; ++axis) {
            auto desired_eye = memory.Read(cam + CamField::DesiredEye + 4 * axis),
                 focus = memory.Read(cam + CamField::At + 4 * axis);
            if (!desired_eye || !focus)
                return {};
            const float axis_delta = std::bit_cast<float>(*desired_eye) - std::bit_cast<float>(*focus);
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
        auto mode = memory.Read(regs[4] + CamField::ModeWord);
        if (!target || !mode || (*mode & 65535) != CamMode::Free || !saved || camera != regs[4] ||
            player != (*target)[PlayerIndex::Actor] || form != (*target)[PlayerIndex::Form])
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
        if ((regs[1] == CamMode::KeepOn || regs[1] == CamMode::Parallel) &&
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
        if (auto bits = memory.Read(cam + CamField::Radius))
            floats[1] = *bits;
    }
};

template <class Memory>
std::optional<float> NormalFov(Memory& memory, U32 state) {
    const auto params = NormalParams(memory, state);
    if (!params)
        return {};
    const auto fov = memory.Read(*params + CameraParam::Fov * 4);
    if (!fov || (*fov >> 16) != CameraParam::Fov)
        return {};
    const float value = float(*fov & 65535);
    if (value < 30 || value >= 60)
        return {};
    return value;
}

template <class Memory>
std::optional<float> NormalRadius(Memory& memory, U32 state, U32 actor, U32 form, bool minimum = false,
                                  bool use_curled_height = false) {
    const auto params = NormalParams(memory, state);
    if (!params)
        return {};
    const U32 tag = minimum ? CameraParam::MinimumRadius : CameraParam::MaximumRadius;
    const auto bound = memory.Read(*params + tag * 4), flags1 = memory.Read(actor + LinkField::Flags1),
               flags3 = memory.Read(actor + LinkField::Flags3);
    if (!bound || (*bound >> 16) != tag || !flags1 || !flags3)
        return {};
    // Native Player_GetHeight (Restoration1F2E1C), then NORMAL1/3 scaling:
    // height * .01 * (.8 - (68 / height) * -.2).
    const float height = form == LinkForm::Goron
            ? ((use_curled_height || (*flags3 & PlayerStateFlags3::GoronCurled)) ? 34.f : 80.f)
        : form == LinkForm::Zora        ? 74.f
        : form == LinkForm::Deku        ? 36.f
                         : form == LinkForm::Human       ? 44.f
                         : form == LinkForm::FierceDeity ? 124.f
                                                         : 0.f;
    if (height == 0 || (*flags1 & PlayerStateFlags1::Riding))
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
    const U32 setting = memory.Read(cam + CamField::SettingWord).value_or(0) >> 16;
    if (setting != GameplaySetting &&
        (memory.Read(cam + CamField::ModeWord).value_or(~0u) & 65535) == CamMode::Normal &&
        memory.Read(cam + CamField::Game) == cam - PlayField::MainCamera) {
        Hook validator;
        const auto owner = validator.Target(memory, cam);
        const auto params = NormalParams(memory, setting);
        // NORMAL3 can temporarily select a swimming/airborne parameter row
        // inside mode zero. Only replace the actual ordinary follow row.
        if (owner && params && regs[0] == *params + (normal1 ? 12u : 0u)) {
            const auto [actor, form] = *owner;
            const auto low = NormalRadius(memory, GameplaySetting, actor, form, true);
            const auto high = NormalRadius(memory, GameplaySetting, actor, form);
            if (low && high && *low <= *high) {
                memory.Write(cam + 4, std::bit_cast<U32>(*low));
                fp[0] = std::bit_cast<U32>(*high);
            }
        }
    }
    memory.Write(cam + 8, fp[0]); // displaced VSTR S0,[R4,#8]; NORMAL1 also uses S0 next
}

template <class Memory>
std::optional<int> NormalFollowPitch(Memory& memory, U32 setting) {
    const auto params = NormalParams(memory, setting);
    const auto pitch = params ? memory.Read(*params + CameraParam::Pitch * 4) : std::optional<U32>{};
    if (!pitch || (*pitch >> 16) != CameraParam::Pitch)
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
    const auto input = memory.Read(game + PlayField::StickY);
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
    const auto horizontal = memory.Read(camera + CamField::HorizontalAimRate);
    const float height = std::bit_cast<float>(fp[18]) + std::bit_cast<float>(fp[19]);
    const bool x = ease_offset(camera + CamField::AimOffsetX, 0.f, horizontal);
    const bool y = ease_offset(camera + CamField::AimOffsetY, height,
                               memory.Read(camera + CamField::VerticalAimRate));
    const bool z = ease_offset(camera + CamField::AimOffsetZ, 0.f, horizontal);
    return x || y || z;
}

inline bool Targeting(U32 mode) {
    return mode == CamMode::KeepOn || mode == CamMode::Parallel || mode == CamMode::Battle;
}

} // namespace MM3D::FormCamera
