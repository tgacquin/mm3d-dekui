// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/camera_follow.h"
#include "mm3d/guest_layout.h"

namespace MM3D::FormCamera {

// Deku's free-stick handler uses one generic orbit on foot and in flight.
// Keep the ground follow distance over ledges and track flower flight separately.
struct DekuFreeCamera {
    struct State {
        U32 player, setting, scene, flags3;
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
    static std::optional<State> Read(Memory& memory, U32 cam, U32 expected_mode = CamMode::Free,
                                     bool flight_entry = false) {
        Hook validator;
        const auto identity = validator.Target(memory, cam, true);
        const auto game = memory.Read(cam + CamField::Game),
                   mode = memory.Read(cam + CamField::ModeWord),
                   phase = memory.Read(cam + CamField::FlagsAndPhase),
                   camera_setting = memory.Read(cam + CamField::SettingWord);
        if (!identity || (*identity)[PlayerIndex::Form] != LinkForm::Deku || !game ||
            cam != *game + PlayField::MainCamera || !mode || (*mode & 65535) != expected_mode ||
            !phase || !camera_setting)
            return {};
        const U32 actor = (*identity)[PlayerIndex::Actor];
        const auto player_flags_3 = memory.Read(actor + LinkField::Flags3),
                   player_flags_1 = memory.Read(actor + LinkField::Flags1),
                   ground_flags = memory.Read(actor + LinkField::GroundFlags),
                   scene_word = memory.Read(*game + PlayField::SceneWord);
        if (!player_flags_3 || (*player_flags_3 & PlayerStateFlags3::FlowerTransition) ||
            !player_flags_1 ||
            (*player_flags_1 & (PlayerStateFlags1::Riding | PlayerStateFlags1::Targeting)) ||
            !ground_flags || !scene_word ||
            memory.Read(actor + LinkField::FocusActor) != std::optional<U32>(0))
            return {};
        State state{actor, *camera_setting >> 16, *scene_word & 65535, *player_flags_3,
                    bool(*ground_flags & 1)};
        if (*phase & CameraLock) {
            // A released lock can still be set on the outgoing camera. Step
            // rechecks the free camera after Hook::Entry handles the old bit.
            const bool leaving_hop = !state.grounded && !Flying(state) &&
                                     (HopFollow(expected_mode) || Targeting(expected_mode));
            if ((!leaving_hop && !(flight_entry && Flying(state))) ||
                (*player_flags_1 & (PlayerStateFlags1::AlternateAim | PlayerStateFlags1::Parallel)))
                return {};
        }
        return state;
    }

    template <class Memory>
    static std::optional<float> Parameter(Memory& memory, U32 state, U32 mode, U32 index) {
        if (!state || state >= CameraTable::SettingCount)
            return {};
        const auto modes = memory.Read(CameraTable::ModesAddress(state));
        if (!modes || !*modes)
            return {};
        const auto info = memory.Read(*modes + mode * CameraTable::ModeStride),
                   params = memory.Read(*modes + mode * CameraTable::ModeStride + 4);
        if (!info || (*info != CameraTable::Normal1 && *info != CameraTable::Normal3) || !params ||
            !*params)
            return {};
        const auto value = memory.Read(*params + index * 4);
        if (!value || (*value >> 16) != index)
            return {};
        return float(*value & 65535);
    }

    // A water hop also leaves the ground. A flower flag on its own can
    // linger through landing. Only their overlap should widen the orbit.
    static bool Flying(const State& s) {
        return !s.grounded && (s.flags3 & PlayerStateFlags3::FlowerFlight);
    }

    template <class Memory>
    void Observe(Memory& memory, U32 cam, U32 previous, U32 requested) {
        if (requested != CamMode::Free) {
            if (cam == camera)
                *this = {};
            return;
        }
        if (HopFollow(previous) || Targeting(previous)) {
            const auto s = Read(memory, cam, previous);
            if (!s || (s->flags3 & PlayerStateFlags3::FlowerFlight) ||
                !NormalParams(memory, s->setting))
                return;
            // A fixed entrance can give NORMAL only its transition update (phase 20).
            const bool arrival = previous == CamMode::Normal && s->grounded &&
                                 (memory.Read(cam + CamField::FlagsAndPhase).value_or(0) >> 16) == 20;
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
        if (previous != CamMode::DekuFlight)
            return;
        const auto s = Read(memory, cam, CamMode::DekuFlight, true);
        if (!s || !Flying(*s))
            return;
        *this = {};
        camera = cam;
        player = s->player;
        setting = s->setting;
        scene = s->scene;
        easing_flight_distance = true;
        // Sample the last displayed main view before FREECAMERA changes its aim.
        const U32 view = cam - PlayField::MainCamera + PlayField::View;
        if (memory.Read(CameraLive::CameraPointer) != view)
            return;
        std::array<float, 3> ray;
        for (unsigned axis = 0; axis < 3; ++axis) {
            const auto eye = memory.Read(view + ViewField::Eye + axis * 4),
                       at = memory.Read(view + ViewField::At + axis * 4);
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
        release_flight_target =
            (memory.Read(cam + CamField::FlagsAndPhase).value_or(0) & CameraLock) != 0;
    }

    template <class Memory>
    void CarryPitch(Memory& memory, U32 stack, bool flying) {
        if (!carried_pitch)
            return;
        // FREECAMERA has already processed sensitivity, inversion and acceleration.
        // Its signed vertical step is at +0x16. Preserve the yaw packed beside pitch.
        const auto velocity = memory.Read(camera + 0x14), angles = memory.Read(stack + 4);
        if (!velocity || !angles ||
            (memory.Read(player + LinkField::Flags1).value_or(~0u) & PlayerStateFlags1::AlternateAim)) {
            carried_pitch.reset();
            return;
        }
        if (!flying && pitch_ceiling > NormalPitchMax)
            pitch_ceiling -= std::max(1, (pitch_ceiling - NormalPitchMax + 7) / 8);
        const int next = std::clamp(*carried_pitch + static_cast<std::int16_t>(*velocity >> 16), -5461,
                                    pitch_ceiling);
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
        const auto s = Read(memory, cam, CamMode::Free, flight_entry);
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
            const auto phase = memory.Read(cam + CamField::FlagsAndPhase);
            // On the first FREECAMERA tick a released flower target can still
            // select the target-aim branch, bypassing the flight orbit entirely.
            if (phase && (*phase & CameraLock)) {
                if ((*phase >> 16) != 0) {
                    *this = {};
                    return;
                }
                memory.Write(cam + CamField::FlagsAndPhase, *phase & ~CameraLock);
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
        if (!s->grounded || (s->flags3 & PlayerStateFlags3::FlowerFlight))
            recover_arrival_aim = false;
        if (Flying(*s)) {
            armed = true;
            recovering = false;
            orbit = Orbit::FlowerFlight;
            return;
        }
        if (!armed)
            return;
        const auto normal =
            Parameter(memory, setting, s->grounded ? CamMode::Normal : CamMode::Jump, CameraParam::Fov);
        const auto bits = memory.Read(cam + CamField::Fov);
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
        memory.Write(cam + CamField::Fov, last_lens);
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
        if ((s->grounded || (owns_orbit && orbit != Orbit::Untracked)) &&
            !(s->flags3 & PlayerStateFlags3::FlowerFlight)) {
            if (s->setting != GameplaySetting && !NormalParams(memory, s->setting))
                return;
            const auto normal = NormalRadius(memory, GameplaySetting, s->player, LinkForm::Deku);
            if (!normal)
                return;
            if (owns_orbit && recover_arrival_aim) {
                const auto flags = memory.Read(s->player + LinkField::Flags1).value_or(~0u);
                recover_arrival_aim = s->grounded && !(flags & PlayerStateFlags1::AlternateAim) &&
                                      RecoverArrivalAim(memory, cam, floats);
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
        const auto maximum =
            Parameter(memory, s->setting, CamMode::DekuFlight, CameraParam::MaximumRadius);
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

} // namespace MM3D::FormCamera
