// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/camera_follow.h"
#include "mm3d/guest_layout.h"

namespace MM3D::FormCamera {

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
        if (camera == cam && requested != CamMode::Free)
            *this = {};
        if (active || close_return || wide_return)
            return;
        const U32 previous = memory.Read(cam + CamField::ModeWord).value_or(~0u) & 65535;
        // Spin release can pass through parallel mode for several updates
        // before the game accepts the stick. Other parallel views own their FOV.
        const bool following =
            HopFollow(previous) || (action_exit && action_exit->spin && previous == CamMode::Parallel);
        const bool spin =
            previous == CamMode::SpinCharge || (following && action_exit && action_exit->spin);
        const bool follow_request = HopFollow(requested) || (spin && requested == CamMode::Parallel);
        // Only track flower flight once the game starts its follow transition.
        // Direct flight -> free camera still belongs to DekuFreeCamera.
        const bool leaving_flight = previous == CamMode::DekuFlight && HopFollow(requested);
        const bool returning = follow_request || requested == CamMode::Free;
        const bool leaving_block = previous == CamMode::PushPull && returning;
        const bool leaving_spin = previous == CamMode::SpinCharge && returning;
        const bool leaving_roll_or_swim =
            (previous == CamMode::RollOrSwim || previous == CamMode::GoronJump) && returning;
        const bool leaving_action =
            leaving_block || leaving_spin || leaving_flight || leaving_roll_or_swim;
        if (requested != CamMode::Free && !leaving_action && !action_exit)
            return;
        Hook validator;
        const bool include_deity =
            leaving_block || leaving_spin ||
            (action_exit && action_exit->form == LinkForm::FierceDeity && following);
        const auto identity = validator.Target(memory, cam, true, include_deity);
        const auto game = memory.Read(cam + CamField::Game),
                   state = memory.Read(cam + CamField::SettingWord),
                   bits = memory.Read(cam + CamField::Fov);
        if (!identity || !game || cam != *game + PlayField::MainCamera || !state || !bits) {
            action_exit.reset();
            return;
        }
        const auto normal = NormalFov(memory, *state >> 16);
        const auto enemy = memory.Read((*identity)[PlayerIndex::Actor] + LinkField::FocusActor);
        const float current = std::bit_cast<float>(*bits);
        if (!normal || !enemy || *enemy || !std::isfinite(current) || current < 30) {
            action_exit.reset();
            return;
        }
        // A wide action lens can reach the C-stick directly or after a few
        // follow updates, while the native FOV is still settling.
        bool landing = false;
        if (leaving_action || action_exit) {
            const auto scene = memory.Read(*game + PlayField::SceneWord);
            const U32 player_form = (*identity)[PlayerIndex::Form];
            // FREECAMERA can be requested while the sword is still charging.
            const bool released =
                leaving_spin &&
                (player_form == LinkForm::Human || player_form == LinkForm::FierceDeity) &&
                !(memory.Read((*identity)[PlayerIndex::Actor] + LinkField::Flags1).value_or(~0u) &
                  PlayerStateFlags1::ChargingSpin);
            const bool start = leaving_block || released ||
                               (player_form == LinkForm::Deku && leaving_flight) ||
                               (leaving_roll_or_swim &&
                                (player_form == LinkForm::Goron ||
                                 (player_form == LinkForm::Zora && previous == CamMode::RollOrSwim)));
            const bool continuing = action_exit && scene && action_exit->camera == cam &&
                                    action_exit->player == (*identity)[PlayerIndex::Actor] &&
                                    action_exit->form == player_form &&
                                    action_exit->scene == (*scene & 65535) && following &&
                                    current <= action_exit->lens;
            landing = scene && current > *normal + .1f && current < 90.f && (start || continuing);
            if (landing && follow_request)
                action_exit = ActionExit{
                    cam, (*identity)[PlayerIndex::Actor], player_form, *scene & 65535, current, spin};
            else
                action_exit.reset();
        }
        if (requested != CamMode::Free)
            return;
        const bool returning_from_action =
            landing || previous == CamMode::RollOrSwim ||
            (previous == CamMode::FreeFall && (*identity)[PlayerIndex::Form] == LinkForm::Zora);
        if (!returning_from_action && previous != CamMode::Normal && previous != CamMode::Parallel &&
            previous != CamMode::Talk)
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
        player = (*identity)[PlayerIndex::Actor];
        form = (*identity)[PlayerIndex::Form];
    }

    template <class Memory>
    void Step(Memory& memory, U32 cam) {
        Hook validator;
        const auto identity =
            validator.Target(memory, cam, true, wide_return && form == LinkForm::FierceDeity);
        const auto mode = memory.Read(cam + CamField::ModeWord),
                   state = memory.Read(cam + CamField::SettingWord),
                   bits = memory.Read(cam + CamField::Fov),
                   phase = memory.Read(cam + CamField::FlagsAndPhase);
        if (!identity || !mode || (*mode & 65535) != CamMode::Free || !state || !bits || !phase) {
            *this = {};
            return;
        }
        const auto normal = NormalFov(memory, *state >> 16);
        const auto maximum = NormalRadius(memory, *state >> 16, (*identity)[PlayerIndex::Actor],
                                          (*identity)[PlayerIndex::Form]);
        if (!normal || !maximum) {
            *this = {};
            return;
        }
        if ((*identity)[PlayerIndex::Form] == LinkForm::Deku) {
            const auto flags = memory.Read((*identity)[PlayerIndex::Actor] + LinkField::Flags3);
            if (!flags || (*flags & PlayerStateFlags3::FlowerStates)) {
                *this = {};
                return;
            }
        }
        const float current = std::bit_cast<float>(*bits);
        if (!std::isfinite(current) || current < ((active || close_return) ? 30.f : *normal) ||
            current > (wide_return ? 90.f : 60.01f) || (*phase & CameraLock) ||
            memory.Read((*identity)[PlayerIndex::Actor] + LinkField::FocusActor).value_or(~0u) != 0 ||
            (memory.Read((*identity)[PlayerIndex::Actor] + LinkField::Flags1).value_or(~0u) &
             PlayerStateFlags1::Targeting)) {
            *this = {};
            return;
        }
        if ((active || close_return || wide_return) &&
            (camera != cam || player != (*identity)[PlayerIndex::Actor] ||
             form != (*identity)[PlayerIndex::Form])) {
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
            if ((*phase >> 16) != 0 || (*phase & CameraLock) ||
                (!close_return && current <= *normal + .1f))
                return;
            float squared = 0;
            for (unsigned axis = 0; axis < 3; ++axis) {
                const auto eye = memory.Read(cam + CamField::DesiredEye + axis * 4),
                           at = memory.Read(cam + CamField::At + axis * 4);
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
            player = (*identity)[PlayerIndex::Actor];
            form = (*identity)[PlayerIndex::Form];
            active = true;
        }
        setting = *state >> 16;
        target = *normal;
        // The uninterrupted capture settles5% per game update. Reusing +E8
        // froze its startup value at 0.0158, making early takeover recover too slowly.
        const auto ease = [](float from, float to) {
            return std::abs(from - to) < .1f ? to : from + (to - from) * .05f;
        };
        const float next = ease(current, target);
        last_bits = std::bit_cast<U32>(next);
        memory.Write(cam + CamField::Fov, last_bits);
    }
};

// Match a wide interaction shot to the main gameplay camera it interrupted.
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
        const U32 game = memory.Read(cam + CamField::Game).value_or(0);
        const U32 main = game + PlayField::MainCamera;
        const U32 index = memory.Read(game + PlayField::CameraIndices).value_or(~0u) >> 16;
        if (!game || index > 3) {
            *this = {};
            return;
        }
        if (cam != main + index * PlayField::CameraStride)
            return; // only the camera publishing the active view
        const auto owner = Hook::Player(memory, game, main, true);
        const auto room = memory.Read(game + PlayField::SceneWord);
        if (!owner || !room) {
            *this = {};
            return;
        }
        if (main != camera || (*owner)[PlayerIndex::Actor] != player ||
            (*owner)[PlayerIndex::Form] != form || (*room & 65535) != scene) {
            *this = {};
            camera = main;
            player = (*owner)[PlayerIndex::Actor];
            form = (*owner)[PlayerIndex::Form];
            scene = *room & 65535;
        }
        const U32 mode = memory.Read(cam + CamField::ModeWord).value_or(~0u) & 65535;
        const U32 setting = memory.Read(cam + CamField::SettingWord).value_or(~0u) >> 16;
        const bool ordinary = index == 0 && (mode == CamMode::Normal || mode == CamMode::Free) &&
                              NormalParams(memory, setting);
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
            !(memory.Read(player + LinkField::GroundFlags).value_or(1) & 1) &&
            NormalParams(memory, setting)) {
            // The released hop still publishes temporary distances until landing.
            EndFraming();
            return;
        }
        target_view = false;
        if (index == 0 && mode == CamMode::Normal &&
            (memory.Read(cam + CamField::FlagsAndPhase).value_or(0) & CameraLock)) {
            EndFraming();
            return;
        }
        if (!ordinary && index == 0 && mode != CamMode::Talk && mode != CamMode::Normal) {
            *this = {};
            return;
        }

        // Use the native eye-to-aim distance. A subcamera's stored orbit radius
        // can differ substantially from the actual view.
        float squared = 0;
        for (unsigned axis = 0; axis < 3; ++axis) {
            const auto eye = memory.Read(cam + CamField::Eye + 4 * axis),
                       at = memory.Read(cam + CamField::At + 4 * axis);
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
        } else if (!pulled_back || (mode == CamMode::Normal && !wide)) {
            // Once NORMAL has restored its framing, later stick input is unrelated.
            EndFraming();
            gameplay_radius = radius;
            if (SupportedForm(form)) {
                const bool saved = mode == CamMode::Free && orbit.saved && orbit.camera == cam &&
                                   orbit.player == player && orbit.form == form;
                // A second interruption can arrive before the first pullback
                // finishes. Keep its destination as the gameplay reference.
                if (mode == CamMode::Free && returning_to)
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
        const U32 game = camera - PlayField::MainCamera;
        if ((memory.Read(game + PlayField::CameraIndices).value_or(~0u) >> 16) != 0)
            return; // dormant main
        const auto owner = Hook{}.Target(memory, cam, true);
        const U32 mode = memory.Read(cam + CamField::ModeWord).value_or(~0u) & 65535;
        const U32 setting = memory.Read(cam + CamField::SettingWord).value_or(~0u) >> 16;
        const auto ground = memory.Read(player + LinkField::GroundFlags);
        if (already_recovering || !owner || (*owner)[PlayerIndex::Actor] != player ||
            (*owner)[PlayerIndex::Form] != form ||
            (memory.Read(game + PlayField::SceneWord).value_or(~0u) & 65535) != scene ||
            mode != CamMode::Free || !NormalParams(memory, setting) ||
            (memory.Read(cam + CamField::FlagsAndPhase).value_or(~0u) & CameraLock) ||
            memory.Read(player + LinkField::FocusActor) != 0u || !ground ||
            (!(*ground & 1) && !awaiting_landing) ||
            (memory.Read(player + LinkField::Flags1).value_or(~0u) &
             (PlayerStateFlags1::Riding | PlayerStateFlags1::AlternateAim |
              PlayerStateFlags1::Targeting)) ||
            (form == LinkForm::Deku && (memory.Read(player + LinkField::Flags3).value_or(~0u) &
                                        PlayerStateFlags3::FlowerStates))) {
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
        const auto game = memory.Read(cam + CamField::Game);
        if (!game || cam != *game + PlayField::MainCamera)
            return; // subcamera mode requests do not own this record
        const auto mode = memory.Read(cam + CamField::ModeWord).value_or(~0u) & 65535;
        if (mode == CamMode::Free && requested == CamMode::Free)
            return;
        const auto state = memory.Read(cam + CamField::SettingWord),
                   phase = memory.Read(cam + CamField::FlagsAndPhase);
        const auto index = memory.Read(*game + PlayField::CameraIndices).value_or(~0u) >> 16;
        const bool takeover = index == 0 && requested == CamMode::Free && mode < CamMode::Free;
        if ((mode != CamMode::Normal && !takeover) ||
            (requested != CamMode::Normal && requested != CamMode::Free) || !state || !phase ||
            index > 3) {
            *this = {};
            return;
        }
        Hook validator;
        const auto identity = validator.Target(memory, cam + index * PlayField::CameraStride);
        if (!identity || memory.Read(cam + CamField::Player) != (*identity)[PlayerIndex::Actor]) {
            *this = {};
            return;
        }
        follow_pitch.reset();
        follow_aim = false;
        check_distance = takeover;
        waiting_for_uncurl =
            takeover && (*identity)[PlayerIndex::Form] == LinkForm::Goron &&
            (memory.Read((*identity)[PlayerIndex::Actor] + LinkField::Flags3).value_or(0) &
             PlayerStateFlags3::GoronCurled);
        const U32 next_setting = *state >> 16;
        const bool same_owner = camera == cam && player == (*identity)[PlayerIndex::Actor] &&
                                form == (*identity)[PlayerIndex::Form];
        const auto room = memory.Read(*game + PlayField::SceneWord);
        const std::optional<U32> next_scene = room ? std::optional<U32>(*room & 65535) : std::nullopt;
        // The exit shot (setting 80) may lead back into the same scene.
        // Across a load, camera and player addresses can both be reused.
        const bool entered_area =
            (scene && next_scene && scene != next_scene) || setting == CamSetting::AreaEntry;
        area_arrival = index == 0 && mode == CamMode::Normal &&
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
            player = (*identity)[PlayerIndex::Actor];
            form = (*identity)[PlayerIndex::Form];
            setting = next_setting;
            if (!return_radius) {
                if (const auto bits = memory.Read(cam + CamField::Radius)) {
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
        player = (*identity)[PlayerIndex::Actor];
        form = (*identity)[PlayerIndex::Form];
        setting = next_setting;
        if (pending && !transition && (*phase >> 16) == 1) {
            const auto bits = memory.Read(cam + CamField::Radius);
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
            if (!orbit.saved || orbit.form != LinkForm::Goron ||
                memory.Read(orbit.camera + CamField::Game) != orbit.camera - PlayField::MainCamera ||
                memory.Read(orbit.camera - PlayField::MainCamera + PlayField::CameraIndices)
                        .value_or(~0u) >>
                    16)
                return;
            const auto flags = memory.Read(orbit.player + LinkField::Flags3);
            const U32 row = memory.Read(orbit.camera + CamField::SettingWord).value_or(0) >> 16;
            if (!flags || !NormalParams(memory, row))
                return;
            const auto cap = NormalRadius(memory, GameplaySetting, orbit.player, 1, false, true);
            if (!cap || orbit.radius > *cap + .001f)
                return;
            if (!(*flags & PlayerStateFlags3::GoronCurled)) {
                // An already-standing orbit can also inherit the curled cap.
                // Match the saved pre-collision radius, never the visible eye.
                if (std::abs(orbit.radius - *cap) > .001f ||
                    !(memory.Read(orbit.player + LinkField::GroundFlags).value_or(0) & 1))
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
            const auto game = memory.Read(camera + CamField::Game);
            const U32 index =
                game ? memory.Read(*game + PlayField::CameraIndices).value_or(~0u) >> 16 : ~0u;
            if (index >= 1 && index <= 3)
                return;
        }
        const auto phase = memory.Read(camera + CamField::FlagsAndPhase).value_or(~0u);
        // The setting at the mode request can already be obsolete when the
        // orbit handler runs. Camera, actor and form identify the owner.
        const auto live_setting = memory.Read(camera + CamField::SettingWord).value_or(~0u) >> 16;
        const bool changed = live_setting != setting;
        if (orbit.camera != camera || orbit.player != player || orbit.form != form ||
            memory.Read(player + LinkField::FocusActor).value_or(~0u) != 0 ||
            (memory.Read(player + LinkField::Flags1).value_or(~0u) & PlayerStateFlags1::Targeting) ||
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
        const bool uncurled =
            waiting_for_uncurl &&
            !(memory.Read(player + LinkField::Flags3).value_or(PlayerStateFlags3::GoronCurled) &
              PlayerStateFlags3::GoronCurled);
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
        const auto flags = memory.Read(player + LinkField::Flags1);
        constexpr U32 special_player_states =
            PlayerStateFlags1::Riding |
            PlayerStateFlags1::AlternateAim; // mounted or alternate aim branch
        if (!flags || (*flags & special_player_states)) {
            follow_pitch.reset();
            follow_aim = false;
            return;
        }
        if (follow_pitch) {
            const auto game = memory.Read(camera + CamField::Game);
            if (game)
                RecoverFollowPitch(memory, *game, regs[13], follow_pitch);
            else
                follow_pitch.reset();
        }
        if (follow_aim)
            follow_aim = RecoverArrivalAim(memory, camera, fp);
    }
};

} // namespace MM3D::FormCamera
