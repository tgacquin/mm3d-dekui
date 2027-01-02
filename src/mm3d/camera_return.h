// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/camera_arrival.h"
#include "mm3d/guest_layout.h"
#include "mm3d/ui_layout.h"

namespace MM3D::FormCamera {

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
        return mode == CamMode::Subject || mode == CamMode::RangedAim || mode == CamMode::Bow;
    }

    // During an interrupted aim the dormant main camera also receives NORMAL
    // updates. Only the main camera owning the view may finish that return.
    template <class Memory>
    bool WaitingForMain(Memory& memory, U32 cam) {
        if (!return_scene)
            return false;
        const U32 game = camera - PlayField::MainCamera;
        const auto room = memory.Read(game + PlayField::SceneWord);
        const U32 index = memory.Read(game + PlayField::CameraIndices).value_or(~0u) >> 16;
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
        if (memory.Read(cam + CamField::Game) != game || cam < camera ||
            cam > camera + 3 * PlayField::CameraStride || (cam - camera) % PlayField::CameraStride != 0)
            return false;
        const auto owner = Hook::Player(memory, game, camera, false);
        const auto context = memory.Read(GuestAddress::UiContextPointer);
        if (!context || !*context || memory.Read(*context + UiField::Game) != game || !owner ||
            (*owner)[PlayerIndex::Actor] != player || (*owner)[PlayerIndex::Form] != form) {
            *this = {};
            return false;
        }
        return true;
    }

    template <class Memory>
    bool Owned(Memory& memory, U32 cam) {
        Hook validator;
        const auto identity = validator.Target(memory, cam);
        const auto game = memory.Read(cam + CamField::Game);
        return identity && game && cam == *game + PlayField::MainCamera && cam == camera &&
               (*identity)[PlayerIndex::Actor] == player && (*identity)[PlayerIndex::Form] == form;
    }

    template <class Memory>
    void Observe(Memory& memory, U32 cam, U32 requested, const Hook& orbit,
                 const PullbackReturnAim& gameplay = {}) {
        if (WaitingForMain(memory, cam))
            return;
        Hook validator;
        const auto identity = validator.Target(memory, cam);
        const auto game = memory.Read(cam + CamField::Game),
                   state = memory.Read(cam + CamField::SettingWord),
                   phase = memory.Read(cam + CamField::FlagsAndPhase),
                   mode = memory.Read(cam + CamField::ModeWord);
        if (!identity || !game || cam != *game + PlayField::MainCamera || !state || !phase || !mode) {
            *this = {};
            return;
        }
        const U32 previous = *mode & 65535;
        const bool aiming = Aiming(previous);
        const bool bow_after_lock = requested == CamMode::RangedAim &&
                                    (previous == CamMode::Battle || previous == CamMode::KeepOn ||
                                     (previous == CamMode::Normal && (*phase & CameraLock)));
        const bool entering_aim =
            ((previous == CamMode::Normal || previous == CamMode::Free) && Aiming(requested)) ||
            bow_after_lock;
        if ((*state >> 16) == 8) { // DOORC can reject several mode requests before releasing the view.
            const auto room = memory.Read(*game + PlayField::SceneWord);
            if (source != DestinationSource::Door || camera != cam ||
                player != (*identity)[PlayerIndex::Actor] || form != (*identity)[PlayerIndex::Form] ||
                !room || return_scene != (*room & 65535)) {
                *this = {};
                camera = cam;
                player = (*identity)[PlayerIndex::Actor];
                form = (*identity)[PlayerIndex::Form];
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
            if (previous == CamMode::Free && !entering_aim)
                return;
            if (entering_aim)
                source = DestinationSource::Native;
            else
                *this = {};
        }
        if ((source == DestinationSource::Door &&
             (aiming || entering_aim || previous == CamMode::Talk)) ||
            ((source == DestinationSource::Dialogue || source == DestinationSource::FormChange) &&
             (requested != CamMode::Free || aiming)))
            *this = {};
        if (return_scene || entering_aim || aiming) {
            if ((memory.Read((*identity)[PlayerIndex::Actor] + LinkField::Flags1).value_or(~0u) &
                 PlayerStateFlags1::Targeting) ||
                memory.Read((*identity)[PlayerIndex::Actor] + LinkField::FocusActor) != 0u) {
                *this = {};
                return;
            }
            if (camera != cam || player != (*identity)[PlayerIndex::Actor] ||
                form != (*identity)[PlayerIndex::Form])
                *this = {};
        }
        if (entering_aim) {
            const auto room = memory.Read(*game + PlayField::SceneWord);
            if (!room || !NormalParams(memory, *state >> 16)) {
                *this = {};
                return;
            }
            // A second aim during pullback still belongs to the original orbit.
            if (bow_after_lock) {
                // SUBJECT can follow BATTLE directly or through one NORMAL tick.
                // Neither outgoing eye is the gameplay orbit to restore on exit.
                return_radius = gameplay.GameplayOrbit(cam, (*identity)[PlayerIndex::Actor],
                                                       (*identity)[PlayerIndex::Form], *room);
                if (!return_radius)
                    return_radius =
                        NormalRadius(memory, GameplaySetting, (*identity)[PlayerIndex::Actor],
                                     (*identity)[PlayerIndex::Form]);
            } else if (!return_radius) {
                const auto desired = (previous == CamMode::Free && orbit.saved && orbit.camera == cam &&
                                      orbit.player == (*identity)[PlayerIndex::Actor] &&
                                      orbit.form == (*identity)[PlayerIndex::Form])
                                         ? std::optional{orbit.radius}
                                         : Hook::DesiredRadius(memory, cam);
                if (desired && *desired >= 30.f && *desired <= 1000.f)
                    return_radius = desired;
            }
            camera = cam;
            player = (*identity)[PlayerIndex::Actor];
            form = (*identity)[PlayerIndex::Form];
            return_scene = *room & 65535;
            pending = false;
            active = false;
            return;
        }
        if (return_radius && !pending && !active && !aiming)
            *this = {}; // request was declined
        if ((previous == CamMode::Talk || aiming) &&
            (requested == previous || requested == CamMode::Normal || requested == CamMode::Free ||
             (aiming && Aiming(requested)))) {
            // The hook runs before ChangeMode: TALK/FIRSTPERSON is still visible here,
            // even when the requested FREECAMERA handler runs later as31.
            camera = cam;
            player = (*identity)[PlayerIndex::Actor];
            form = (*identity)[PlayerIndex::Form];
            pending = true;
            active = false;
            if (!aiming)
                return_radius.reset();
            return_scene.reset();
            if (aiming) {
                if (const auto room = memory.Read(*game + PlayField::SceneWord))
                    return_scene = *room & 65535;
            }
            return;
        }
        if (!Owned(memory, cam)) {
            *this = {};
            return;
        }
        if (pending) {
            if (requested == CamMode::Free) {
                // The main handler confirms entry in Native(). A request alone
                // can still be followed by another subcamera update.
                if (!return_scene) {
                    pending = false;
                    active = true;
                }
            } else if (requested != CamMode::Normal)
                *this = {};
            else if ((*phase >> 16) == 1) {
                // Phase1 alone is insufficient: the lens and orbit can still
                // be recovering for several updates after a textbox closes.
                const auto lens = NormalFov(memory, *state >> 16);
                const auto radius = NormalRadius(memory, GameplaySetting, player, form);
                const auto lens_bits = memory.Read(cam + CamField::Fov),
                           radius_bits = memory.Read(cam + CamField::Radius);
                if (lens && radius && lens_bits && radius_bits &&
                    std::abs(std::bit_cast<float>(*lens_bits) - *lens) < .1f &&
                    std::isfinite(std::bit_cast<float>(*radius_bits)) &&
                    std::bit_cast<float>(*radius_bits) >= *radius - .1f)
                    *this = {};
            }
        } else if (active && requested != CamMode::Free)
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
        const auto previous = memory.Read(camera + CamField::Radius), next = memory.Read(regs[13]);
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
        const auto mode = memory.Read(cam + CamField::ModeWord);
        if (!Owned(memory, cam) || !mode || (*mode & 65535) != CamMode::Free) {
            *this = {};
            return false;
        }
        if (return_radius &&
            (!NormalParams(memory, memory.Read(cam + CamField::SettingWord).value_or(0) >> 16) ||
             memory.Read(player + LinkField::FocusActor) != 0u ||
             (source != DestinationSource::GameplayOrbit &&
              (memory.Read(player + LinkField::Flags1).value_or(~0u) &
               PlayerStateFlags1::Targeting)))) {
            *this = {};
            return false;
        }
        if (source == DestinationSource::Dialogue &&
            (memory.Read(player + LinkField::Flags1).value_or(~0u) & PlayerStateFlags1::Riding)) {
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
    if (!setting || setting >= CameraTable::SettingCount)
        return false;
    const auto modes = memory.Read(CameraTable::ModesAddress(setting));
    if (!modes || !*modes)
        return false;
    switch (memory.Read(*modes).value_or(0)) {
    case CameraTable::Fixed1:
    case CameraTable::Fixed2:
    case CameraTable::Fixed3:
    case CameraTable::RoomEntry:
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
        const auto game = memory.Read(cam + CamField::Game);
        if (!game || !*game) {
            *this = {};
            return;
        }
        const U32 main = *game + PlayField::MainCamera;
        const U32 index = memory.Read(*game + PlayField::CameraIndices).value_or(~0u) >> 16;
        if (index > 3) {
            *this = {};
            return;
        }
        if (cam != main + index * PlayField::CameraStride)
            return;
        const U32 mode = memory.Read(cam + CamField::ModeWord).value_or(~0u) & 65535;
        const U32 setting = memory.Read(cam + CamField::SettingWord).value_or(~0u) >> 16;
        const bool fixed_view = mode == CamMode::Normal && FixedView(memory, setting);
        // TALK can push in or pull back. The saved gameplay orbit is from
        // before TALK took ownership, even if the visible eye was against a wall.
        // pulled_back independently controls aim recovery for wide shots.
        const bool dialogue =
            index == 0 && mode == CamMode::Talk && (aim.gameplay_orbit || aim.pulled_back);
        if (index == 0 && !fixed_view && !dialogue) {
            if (camera == main && mode == CamMode::Free)
                return;
            // NORMAL may publish several frames before the stick takes over.
            // Expire the handoff once NORMAL has restored the view on its own.
            if (camera == main && pending && mode == CamMode::Normal &&
                Hook::Player(memory, *game, main, true) == PlayerIdentity{player, form} &&
                (memory.Read(*game + PlayField::SceneWord).value_or(~0u) & 65535) == scene &&
                memory.Read(player + LinkField::FocusActor) == 0u &&
                (talk || (!(memory.Read(player + LinkField::Flags1).value_or(~0u) &
                            PlayerStateFlags1::Targeting) &&
                          !(memory.Read(cam + CamField::FlagsAndPhase).value_or(~0u) & CameraLock)))) {
                const auto fov = NormalFov(memory, setting);
                const auto high = NormalRadius(memory, GameplaySetting, player, form);
                const auto lens = memory.Read(cam + CamField::Fov),
                           radius = memory.Read(cam + CamField::Radius);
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
                    const bool transitioning =
                        (memory.Read(cam + CamField::FlagsAndPhase).value_or(0) >> 16) == 20;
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
        const auto room = memory.Read(*game + PlayField::SceneWord);
        if (!ctx || !*ctx || memory.Read(*ctx + UiField::Game) != game ||
            memory.Read(main + CamField::Game) != game ||
            ((memory.Read(*game + PlayField::StateWord).value_or(0) >> 8) & 255) != 4 || !identity ||
            !room) {
            *this = {};
            return;
        }
        // The transformation subcamera can publish the old orbit for several
        // frames after the player's form changes. Track that change across
        // publications, before the main camera can inherit it as a new orbit.
        form_changed = index != 0 && pending && camera == main &&
                       player == (*identity)[PlayerIndex::Actor] && scene == (*room & 65535) &&
                       (form_changed || form != (*identity)[PlayerIndex::Form]);
        camera = main;
        player = (*identity)[PlayerIndex::Actor];
        form = (*identity)[PlayerIndex::Form];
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
        const U32 game = cam - PlayField::MainCamera;
        const U32 index = memory.Read(game + PlayField::CameraIndices).value_or(~0u) >> 16;
        if (index >= 1 && index <= 3)
            return false; // dormant main may update behind the shot
        const auto room = memory.Read(game + PlayField::SceneWord);
        if (!room || (*room & 65535) != scene) {
            *this = {};
            return false;
        }
        Hook validator;
        const auto identity = validator.Target(memory, cam, true);
        const auto mode = memory.Read(cam + CamField::ModeWord),
                   state = memory.Read(cam + CamField::SettingWord),
                   bits = memory.Read(cam + CamField::Fov),
                   phase = memory.Read(cam + CamField::FlagsAndPhase);
        const auto fov = state ? NormalFov(memory, *state >> 16) : std::optional<float>{};
        if (!identity || (*identity)[PlayerIndex::Actor] != player ||
            (*identity)[PlayerIndex::Form] != form || !mode || (*mode & 65535) != CamMode::Free ||
            !bits || !phase ||
            (!fov && !(form_changed && state && NormalParams(memory, *state >> 16))) ||
            memory.Read(player + LinkField::FocusActor) != 0u) {
            *this = {};
            return false;
        }
        const auto flags = memory.Read(player + LinkField::Flags1);
        if (!flags) {
            *this = {};
            return false;
        }
        if ((*phase & CameraLock) || (*flags & PlayerStateFlags1::Targeting)) {
            // TALK can release its actor before clearing the targeting flags.
            // Wait for the release only on the witnessed conversation handoff.
            if (!(talk && pending))
                *this = {};
            return false;
        }
        if (form == LinkForm::Deku) {
            const auto flags = memory.Read(player + LinkField::Flags3);
            if (!flags || (*flags & PlayerStateFlags3::FlowerStates)) {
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
            const auto ground = memory.Read(player + LinkField::GroundFlags);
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
            const auto bits = memory.Read(cam + CamField::Radius);
            if (bits && goal) {
                const float radius = std::bit_cast<float>(*bits);
                // Even if the radius already matches on release, the next
                // stick update can choose a different pitch-dependent distance.
                bool needs_return = radius > *goal + .1f;
                if (form_changed)
                    needs_return = std::abs(radius - *goal) > .1f;
                if (talk)
                    needs_return = !(*flags & PlayerStateFlags1::Riding);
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
        memory.Write(cam + CamField::Fov, last_bits);
        if (next == target)
            *this = {};
        return returning_orbit;
    }
};

} // namespace MM3D::FormCamera
