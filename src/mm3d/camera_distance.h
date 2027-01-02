// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/deku_aim_fade.h"
#include "mm3d/form_camera.h"
#include "mm3d/guest_addresses.h"
#include "mm3d/guest_layout.h"
#include "mm3d/third_person_aim.h"
#include "mm3d/widescreen.h"

namespace MM3D::CameraDistance {

using CameraLive::U32;
using Vec = std::array<float, 3>;
inline constexpr float Minimum = .5f, Maximum = 2.f;

// Indexed by the player actor's transformation byte.
struct FormControl {
    const char* label;
    const char* key;
};

inline constexpr std::array<FormControl, 5> Forms{{
    {"Fierce Deity", "fierce_deity"},
    {"Goron", "goron"},
    {"Zora", "zora"},
    {"Deku", "deku"},
    {"Human", "human"},
}};

inline constexpr int MaxFormPercent = 50;
inline std::array<std::atomic<int>, Forms.size()>
    form_percent{}; // zero inherits the general settings
inline std::atomic<float> multiplier{1.f};
inline std::atomic<bool> smooth_pullback{true};
inline constexpr U32 QueryPC = 0x46ff98, ResultPC = 0x46ffa0;
inline constexpr U32 QuerySVC = 0xfffb76, ResultSVC = 0xfffb77;

template <class Memory>
bool OrbitQueryMatches(Memory& memory) {
    // Native free orbit copies its desired eye to sp+0x18, tests that copy,
    // then selects either the tested eye or the original for its final view.
    return memory.Read(QueryPC - 4) == 0xe58d0020 && memory.Read(QueryPC) == 0xe1a00004 &&
           memory.Read(QueryPC + 4) == 0xebf9381b && memory.Read(ResultPC) == 0xed940a04 &&
           memory.Read(ResultPC + 4) == 0xe3500000 && memory.Read(ResultPC + 20) == 0x128d0018 &&
           memory.Read(ResultPC + 24) == 0x01a00005;
}

struct Site {
    U32 publish, look_at, collision;
};

inline constexpr Site Retail{0x181ac0, 0x1844bc, 0x2bdf58};
inline constexpr Site Restoration{0x181c1c, 0x184618, 0x2be010};
inline constexpr U32 FirstSVC = 0xfffb70;

template <class Memory>
bool Matches(Memory& memory, const Site& s) {
    // Camera_Update builds the eye, target and up vectors on its stack and
    // calls View_LookAt. Both revisions use the same argument layout.
    return memory.Read(s.publish - 0x18) == 0xe28d3028 &&
           memory.Read(s.publish - 0x14) == 0xe28d2040 &&
           memory.Read(s.publish - 0x10) == 0xe28d1034 &&
           memory.Read(s.publish - 8) == 0xe59400a0 && memory.Read(s.publish - 4) == 0xe2800f7e &&
           memory.Read(s.publish) == 0xeb000a7d && memory.Read(s.look_at) == 0xed910a00 &&
           memory.Read(s.look_at + 4) == 0xedd20a00 && memory.Read(s.collision) == 0xe92d47f0 &&
           memory.Read(s.collision + 0x14) == 0xed2d8b06;
}

template <class Memory>
bool ReadVec(Memory& memory, U32 address, Vec& result) {
    for (unsigned i = 0; i < 3; ++i) {
        const auto bits = memory.Read(address + 4 * i);
        if (!bits)
            return false;
        result[i] = std::bit_cast<float>(*bits);
        if (!std::isfinite(result[i]) || std::abs(result[i]) > 1e7f)
            return false;
    }
    return true;
}

template <class Memory>
void WriteVec(Memory& memory, U32 address, const Vec& v) {
    for (unsigned i = 0; i < 3; ++i)
        memory.Write(address + 4 * i, std::bit_cast<U32>(v[i]));
}

inline float Distance(const Vec& a, const Vec& b) {
    return std::hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]);
}

// A view can outlive its scene or switch to a different camera in the same frame.
using ViewOwner = std::array<U32, 4>;
namespace ViewIndex {
enum : unsigned { Camera = 0, Player = 1, Form = 2, Scene = 3 };
} // namespace ViewIndex

struct WallRecovery {
    ViewOwner owner{};
    std::uint64_t frame{};
    Vec pivot{}, request{};
    float distance{}, intended{}, requested{};
    unsigned hold{};
    bool pending{}, recovering{};

    bool Begin(ViewOwner id, std::uint64_t tick, const Vec& at, Vec& eye) {
        if (owner != id || tick != frame + 1 || Distance(pivot, at) > 32.f)
            *this = {};
        owner = id;
        frame = tick;
        pivot = at;
        intended = requested = Distance(eye, at);
        if (!std::isfinite(intended) || intended < 1.f) {
            *this = {};
            return false;
        }
        if (recovering && distance < intended) {
            const float step = hold ? 0.f : std::min(2.5f, (intended - distance) * .25f);
            requested = distance + step;
            if (intended - requested < .05f)
                requested = intended;
            if (requested < intended)
                for (unsigned i = 0; i < 3; ++i)
                    eye[i] = at[i] + (eye[i] - at[i]) * (requested / intended);
        }
        pending = true;
        request = eye;
        return requested < intended;
    }

    void Finish(bool hit, const Vec& tested) {
        if (!pending)
            return;
        pending = false;
        distance = hit ? Distance(tested, pivot) : requested;
        if (!std::isfinite(distance) || distance < 1.f) {
            *this = {};
            return;
        }
        if (hit && distance < requested - .05f)
            hold = 2;
        else if (hold)
            --hold;
        recovering = distance < intended - .05f;
    }
};

template <class Memory>
std::optional<ViewOwner> OrbitOwner(Memory& memory, U32 cam) {
    const U32 game = memory.Read(cam + CamField::Game).value_or(0);
    if (!game || cam != game + PlayField::MainCamera ||
        (memory.Read(game + PlayField::CameraIndices).value_or(~0u) >> 16) != 0 ||
        (memory.Read(cam + CamField::ModeWord).value_or(~0u) & 0xffff) != CamMode::Free)
        return {};
    const U32 player = memory.Read(game + PlayField::Player).value_or(0);
    const auto scene = memory.Read(game + PlayField::SceneWord);
    if (!scene || !player || memory.Read(cam + CamField::Player) != player ||
        (memory.Read(player).value_or(~0u) & ActorIdAndCategory) != PlayerActor)
        return {};
    const U32 form = memory.Read(player + LinkField::ItemAndForm).value_or(~0u) >> LinkField::FormShift;
    if (form > LinkForm::Human)
        return {};
    return ViewOwner{cam, player, form, *scene & 0xffff};
}

// Keep the established gameplay radius across temporary camera ownership.
// Confirm the handoff in the free-camera handler, before radius smoothing and collision.
struct GameplayOrbitReturn {
    std::optional<ViewOwner> owner;
    std::optional<float> proposed;
    const char* reason = "none";
    bool free_view = false, consumed = false, from_subcamera = false;

    template <class Memory>
    bool Observe(Memory& memory, U32 cam, const FormCamera::PullbackReturnAim& history,
                 bool live_return) {
        const U32 game = memory.Read(cam + CamField::Game).value_or(0);
        const U32 index = memory.Read(game + PlayField::CameraIndices).value_or(~0u) >> 16;
        const U32 main = game + PlayField::MainCamera;
        if (!game || index > 3) {
            *this = {};
            return false;
        }
        if (cam != main + index * PlayField::CameraStride)
            return false;
        const auto player = FormCamera::Hook::Player(memory, game, main, true);
        const auto scene = memory.Read(game + PlayField::SceneWord);
        if (!player || !scene) {
            *this = {};
            return false;
        }
        const ViewOwner next{main, (*player)[FormCamera::PlayerIndex::Actor],
                             (*player)[FormCamera::PlayerIndex::Form], *scene & 65535};
        if (owner != next) {
            *this = {};
            owner = next;
        }
        const U32 mode = memory.Read(cam + CamField::ModeWord).value_or(~0u) & 65535;
        const U32 setting = memory.Read(cam + CamField::SettingWord).value_or(0) >> 16;
        const bool was_free = free_view;
        free_view = index == 0 && mode == CamMode::Free;
        if (!free_view)
            consumed = false;
        if (!FormCamera::SupportedForm(next[ViewIndex::Form]))
            return false;
        const auto baseline = [&] {
            return history.GameplayOrbit(main, next[ViewIndex::Player], next[ViewIndex::Form],
                                         next[ViewIndex::Scene]);
        };
        if (index != 0 || setting == CamSetting::Door || mode == CamMode::Talk ||
            FormCamera::EntryRecoveryOrbit::Aiming(mode) ||
            (mode == CamMode::Normal && FormCamera::FixedView(memory, setting))) {
            if (index != 0)
                from_subcamera = true;
            if (was_free || !proposed)
                proposed = baseline();
            reason = "temporary_view";
            return false;
        }
        if (!free_view && !(mode == CamMode::Normal && live_return)) {
            proposed.reset();
            reason = "none";
            from_subcamera = false;
            return false;
        }
        const auto flags = memory.Read(next[ViewIndex::Player] + LinkField::Flags1);
        const auto ground = memory.Read(next[ViewIndex::Player] + LinkField::GroundFlags);
        if (!flags || !ground || (*flags & 0x08800000) ||
            memory.Read(next[ViewIndex::Player] + LinkField::FocusActor) != 0u ||
            !FormCamera::NormalParams(memory, setting) ||
            (next[ViewIndex::Form] == LinkForm::Goron &&
             (memory.Read(next[ViewIndex::Player] + LinkField::Flags3).value_or(~0u) &
              PlayerStateFlags3::GoronCurled))) {
            proposed.reset();
            reason = "none";
            from_subcamera = false;
            return false;
        }

        // On an accepted airborne release the target actor is gone even
        // when the player's targeting bit lingers through landing.
        if (free_view && history.target_view && !(*ground & 1) && history.camera == main &&
            history.player == next[ViewIndex::Player] && history.form == next[ViewIndex::Form] &&
            history.scene == next[ViewIndex::Scene]) {
            proposed = baseline();
            if (!proposed)
                proposed = FormCamera::NormalRadius(memory, FormCamera::GameplaySetting,
                                                    next[ViewIndex::Player], next[ViewIndex::Form]);
            reason = "airborne_release";
        }
        return free_view;
    }

    template <class Memory>
    bool Enter(Memory& memory, U32 cam, const FormCamera::PullbackReturnAim& history,
               FormCamera::EntryRecoveryOrbit& recovery) {
        using Source = FormCamera::EntryRecoveryOrbit::DestinationSource;
        if (Observe(memory, cam, history, true)) {
            const auto [camera, player, form, scene] = *owner;
            const bool same_return = (recovery.pending || recovery.active) &&
                                     recovery.camera == camera && recovery.player == player &&
                                     recovery.form == form &&
                                     (!recovery.return_scene || recovery.return_scene == scene);
            if (!consumed) {
                // Keep an explicit destination (particularly a form change).
                // Without a goal a native return can keep varying with pitch.
                if (same_return && recovery.return_radius)
                    consumed = true;
                else {
                    auto goal = proposed;
                    // A temporary slot can hand back a startup or action radius.
                    // Check it against the returning form before retaining it.
                    // The visible eye may still be closer because of a wall.
                    if (from_subcamera) {
                        const auto low = FormCamera::NormalRadius(
                            memory, FormCamera::GameplaySetting, player, form, true);
                        if (low && (!goal || *goal < *low - .1f)) {
                            goal = FormCamera::NormalRadius(memory, FormCamera::GameplaySetting,
                                                            player, form);
                            if (goal) {
                                proposed = goal;
                                reason = "standing_follow";
                            }
                        }
                    }
                    if (!goal && same_return)
                        goal = FormCamera::NormalRadius(memory, FormCamera::GameplaySetting, player,
                                                        form);
                    if (goal) {
                        recovery = {};
                        recovery.camera = camera;
                        recovery.player = player;
                        recovery.form = form;
                        recovery.return_scene = scene;
                        recovery.return_radius = goal;
                        recovery.source = Source::GameplayOrbit;
                        recovery.pending = true;
                        consumed = true;
                    }
                }
                if (consumed)
                    from_subcamera = false;
            }
        } else if (recovery.source == Source::GameplayOrbit)
            recovery = {};
        return recovery.Native(memory, cam);
    }
};

template <class Memory, class Registers, class FloatRegisters>
void OrbitQuery(Memory& memory, Registers& regs, FloatRegisters& fp, WallRecovery& recovery,
                std::uint64_t tick, bool begin, bool enabled) {
    const U32 cam = regs[4], scratch = regs[13] + 0x18;
    Vec tested;
    if (begin) {
        regs[0] = cam; // displaced MOV
        const auto owner = enabled ? OrbitOwner(memory, cam) : std::nullopt;
        Vec at;
        if (!owner || regs[1] != cam + CamField::At || regs[2] != scratch ||
            !ReadVec(memory, regs[1], at) || !ReadVec(memory, scratch, tested)) {
            recovery = {};
            return;
        }
        if (recovery.Begin(*owner, tick, at, tested))
            WriteVec(memory, scratch, tested);
    } else {
        fp[0] = memory.Read(cam + 0x10).value_or(0); // displaced VLDR
        if (!recovery.pending || recovery.owner[ViewIndex::Camera] != cam || recovery.frame != tick ||
            !ReadVec(memory, scratch, tested)) {
            recovery = {};
            return;
        }
        const bool hit = regs[0] != 0;
        recovery.Finish(hit, tested);
        if (!hit && recovery.requested < recovery.intended) {
            // The limited request just passed the native wall test. The next
            // CMP/MOV pair selects this scratch vector instead of cam+0x74.
            WriteVec(memory, scratch, recovery.request);
            regs[0] = 1;
        }
    }
}

template <class Memory>
bool AdjustEye(Memory& memory, U32 cam, float scale, const Vec& at, Vec& eye,
               bool use_orbit_distance = false) {
    const auto game = memory.Read(cam + CamField::Game).value_or(0);
    const auto main = memory.Read(GuestAddress::GameplayPagePointer).value_or(0);
    if (!main || memory.Read(GuestAddress::CurrentPagePointer) != main || !game ||
        cam != game + PlayField::MainCamera ||
        (memory.Read(game + PlayField::StateWord).value_or(0) & 0xffff) != GameplayState ||
        (memory.Read(game + PlayField::CameraIndices).value_or(~0u) >> 16) != 0)
        return false;
    const U32 player = memory.Read(game + PlayField::Player).value_or(0);
    if (!player || memory.Read(cam + CamField::Player) != player)
        return false;
    const U32 mode = memory.Read(cam + CamField::ModeWord).value_or(~0u) & 0xffff;
    const U32 setting = memory.Read(cam + CamField::SettingWord).value_or(0) >> 16;
    // Follow settings expose the native NORMAL1/3 radius parameters. Fixed,
    // door, first-person and dialogue views keep their own authored poses.
    if (!FormCamera::NormalParams(memory, setting))
        return false;
    if (scale == 1.f && mode != CamMode::Normal && mode != CamMode::Free)
        return false;
    const bool targeting =
        mode == CamMode::KeepOn || mode == CamMode::Parallel || mode == CamMode::Battle;
    if (!targeting && mode != CamMode::Normal && mode != CamMode::Jump && mode != CamMode::DekuFlight &&
        mode != CamMode::Free)
        return false;
    Vec ray;
    for (unsigned i = 0; i < 3; ++i)
        ray[i] = eye[i] - at[i];
    const float radius = std::hypot(ray[0], ray[1], ray[2]);
    if (radius < 1.f)
        return false;
    float desired = radius;
    if (use_orbit_distance && (mode == CamMode::Normal || mode == CamMode::Free)) {
        // Follow can publish an eye beyond its orbit radius. This excess eases
        // away after C-stick entry. Remove it on both sides of the handoff.
        const auto orbit = FormCamera::Hook::DesiredRadius(memory, cam);
        Vec native_eye, native_at;
        if (orbit && *orbit >= 30.f && ReadVec(memory, cam + CamField::Eye, native_eye) &&
            ReadVec(memory, cam + CamField::At, native_at)) {
            const float clear = Distance(native_eye, native_at);
            if (clear >= 1.f)
                desired = std::min(*orbit, clear);
        }
    }

    float change = scale - 1.f;
    if (std::abs(desired - radius) > .01f)
        change = desired * scale / radius - 1.f;
    if (targeting) {
        const U32 form =
            memory.Read(player + LinkField::ItemAndForm).value_or(~0u) >> LinkField::FormShift;
        if (form == LinkForm::FierceDeity)
            return false; // Keep Fierce Deity's native lock-on framing.
        const auto normal = FormCamera::NormalRadius(memory, setting, player, form);
        Vec head;
        if (!normal || !ReadVec(memory, player + LinkField::FocusPosition, head))
            return false;
        // Protect Link's depth along the native viewing direction. A distant
        // target can already require more room than the configured orbit.
        float depth = 0;
        for (unsigned i = 0; i < 3; ++i)
            depth += (eye[i] - head[i]) * (ray[i] / radius);
        change = (*normal * scale - depth) / radius;
        if (change <= 0.f)
            return false;
    }
    if (change == 0.f)
        return false;
    for (unsigned i = 0; i < 3; ++i)
        eye[i] += ray[i] * change;
    return true;
}

// Only third-person views driven by the player use a distance preference.
template <class Memory>
bool GameplayDistanceView(Memory& memory, U32 cam, U32 player, U32 index, U32 setting, U32 mode,
                          bool continuing_orbit = false) {
    if (index != 0 || memory.Read(cam + CamField::Player) != player ||
        (!continuing_orbit && (memory.Read(player + LinkField::Flags1).value_or(0) & 0x20000001)))
        return false;
    // The Treasure Chest Shop maze uses a regular follow row during play.
    // Horse and Zora swimming have dedicated follow handlers.
    if (setting != CamSetting::Horse && setting != CamSetting::Zora &&
        !FormCamera::NormalParams(memory, setting))
        return false;
    // First person, weapon aiming and TALK own their own framing.
    return mode <= CamMode::RollOrSwim || mode == CamMode::DekuFlight ||
           (mode >= CamMode::FinsInFlight && mode <= CamMode::Parallel) ||
           (mode >= CamMode::Battle && mode <= 29) || mode == CamMode::Free;
}

// Preserve the wall-tested gameplay eye when a shot inherits it at entry.
struct GameplayViewHandoff {
    ViewOwner owner{};
    std::uint64_t frame{};
    float shown{};
    std::optional<float> difference;
    U32 subject{};
    Vec native_eye{}, visible_eye{}, native_at{};
    U32 gameplay_mode{}, gameplay_setting{}, copied_camera{};
    bool fixed = false;

    bool Recent(const ViewOwner& current, std::uint64_t tick) const {
        return owner == current && tick >= frame && tick - frame <= 1 && shown > 0.f;
    }

    // Locking the player to perform an action need not change the camera.
    bool ContinuesOrbit(const ViewOwner& current, std::uint64_t tick, U32 setting, U32 mode) const {
        return mode == CamMode::Free && mode == gameplay_mode && setting == gameplay_setting &&
               !fixed && !subject && !copied_camera && Recent(current, tick);
    }

    bool CopiesGameplayEye(const ViewOwner& main, std::uint64_t tick, U32 camera, const Vec& at,
                           const Vec& eye) {
        if (!Recent(main, tick) || subject || fixed || (copied_camera && copied_camera != camera) ||
            Distance(native_eye, eye) > .05f || Distance(native_at, at) > .05f)
            return false;
        // The pickup subcamera first republishes the gameplay pose. Once its
        // own shot moves, the native eye and lens take over.
        copied_camera = camera;
        frame = tick;
        return true;
    }

    template <class Memory>
    bool HoldEye(Memory& memory, const ViewOwner& current, U32 setting, std::uint64_t tick,
                 const Vec& at, Vec& eye) {
        if (!Recent(current, tick) || copied_camera || subject ||
            setting >= FormCamera::CameraTable::SettingCount)
            return false;
        // A player action can lock input and switch FREECAMERA to NORMAL one
        // update before its subcamera starts. NORMAL still has the gameplay
        // pose, with sub-unit settling of the eye and aim. Compare to the last
        // gameplay sample throughout the hold so a moving shot can take over.
        const bool held_follow = setting == gameplay_setting &&
                                 (gameplay_mode == CamMode::Normal || gameplay_mode == CamMode::Free) &&
                                 FormCamera::NormalParams(memory, setting) &&
                                 Distance(native_eye, eye) <= .5f && Distance(native_at, at) <= .5f;
        if (!held_follow) {
            if (Distance(native_eye, eye) > .05f)
                return false;
            const auto modes = memory.Read(FormCamera::CameraTable::ModesAddress(setting));
            if (!modes || !*modes)
                return false;
            const auto handler = memory.Read(*modes);
            // Fixed entrances and phase 1 of DOORC hold the eye while the aim
            // moves. Phase 2 places the shutter camera across the threshold.
            if (handler != FormCamera::CameraTable::FixedEntrance &&
                !(handler == FormCamera::CameraTable::Door &&
                  (memory.Read(current[ViewIndex::Camera] + CamField::FlagsAndPhase).value_or(~0u) >>
                   16) == 1))
                return false;
        }
        eye = visible_eye;
        frame = tick;
        fixed = true;
        return true;
    }

    template <class Memory>
    bool Adjust(Memory& memory, const ViewOwner& current, U32 setting, std::uint64_t tick,
                const Vec& at, Vec& eye) {
        const U32 cam = current[ViewIndex::Camera];
        const U32 target = memory.Read(cam + CamField::Target).value_or(0);
        const U32 phase = memory.Read(cam + CamField::FlagsAndPhase).value_or(~0u) >> 16;
        if (!Recent(current, tick) || copied_camera || !target || (subject && subject != target) ||
            fixed || phase > 1 || setting >= FormCamera::CameraTable::SettingCount)
            return false;
        const auto modes = memory.Read(FormCamera::CameraTable::ModesAddress(setting));
        if (!modes || !*modes ||
            memory.Read(*modes + CamMode::Talk * FormCamera::CameraTable::ModeStride) !=
                FormCamera::CameraTable::Talk)
            return false;

        const float radius = Distance(eye, at);
        if (radius < 1.f)
            return false;
        float weight = 1.f;
        if (phase == 1) {
            const U32 total = memory.Read(cam + CamField::TalkDuration).value_or(0) & 0xffff;
            const U32 left = memory.Read(cam + CamField::TalkRemaining).value_or(0) & 0xffff;
            if (!left || left > total || total > 0x7fff)
                return false;
            // The native radius increments are proportional to the remaining
            // ticks (N, N-1, ... 1). Their remaining sum is triangular.
            weight = (float(left) * (left + 1)) / (float(total) * (total + 1));
        }
        if (!difference)
            difference = shown - radius;
        const float distance = radius + *difference * weight;
        if (distance < 1.f || std::abs(distance - radius) < .001f)
            return false;
        for (unsigned i = 0; i < 3; ++i)
            eye[i] = at[i] + (eye[i] - at[i]) * (distance / radius);
        frame = tick;
        subject = target;
        return true;
    }
};

struct FormOffset {
    std::uint64_t start{}, last{};
    float from{}, applied{};
    int target{};
    static constexpr unsigned BlendFrames = 8;

    struct ScriptedView {
        U32 game, scene;
        float radius;
        std::optional<std::uint64_t> released;
        U32 destination;
        float goal{};
    };

    std::optional<ScriptedView> handoff;

    bool Enabled() const {
        return target || applied != 0.f || handoff ||
               std::any_of(form_percent.begin(), form_percent.end(), [](const auto& percent) {
                   return percent.load(std::memory_order_relaxed) != 0;
               });
    }

    template <class Memory>
    float Update(Memory& memory, U32 game, U32 player, U32 form, U32 mode, bool gameplay,
                 std::uint64_t tick, float radius, float scale) {
        if (tick < last)
            *this = {};
        const auto scene = memory.Read(game + PlayField::SceneWord);
        if (!gameplay) {
            *this = {};
            if (scene)
                handoff = ScriptedView{game, *scene & 0xffff, radius, {}, form};
            last = tick;
            return 0;
        }
        const int wanted = form_percent[form].load(std::memory_order_relaxed);
        if (handoff) {
            const bool same = game == handoff->game && scene &&
                              (*scene & 0xffff) == handoff->scene &&
                              (!handoff->released || form == handoff->destination);
            if (same && applied != wanted && (mode == CamMode::Normal || mode == CamMode::Free)) {
                const auto normal =
                    FormCamera::NormalRadius(memory, FormCamera::GameplaySetting, player, form);
                const float goal = normal.value_or(0.f) * scale;
                const float span = goal - handoff->radius;
                if (!handoff->released) {
                    handoff->released = tick;
                    handoff->destination = form;
                    handoff->goal = goal;
                }
                // Curling or standing up can reverse the span mid-transition.
                // Blend from the last applied offset if the goal has changed.
                if (normal && goal == handoff->goal && radius > 0.f && std::abs(span) > 1.f &&
                    tick - *handoff->released < 60) {
                    const float progress = std::clamp((radius - handoff->radius) / span, 0.f, 1.f);
                    // Interpolate the two *visible radii* over the game's own
                    // movement. Express that result as a percentage for Publish.
                    const float weight = std::clamp(progress * goal / radius, 0.f, 1.f);
                    applied = float(wanted) * weight;
                    last = tick;
                    if (progress < 1.f && std::abs(radius - goal) > .001f)
                        return applied;
                    applied = float(wanted);
                }
            }

            // Resume the regular blend from the last shown framing if gameplay
            // changes cameras, or if a wall keeps the return from finishing.
            handoff.reset();
            from = applied;
            target = wanted;
            start = tick;
        }
        if (target != wanted) {
            from = applied;
            target = wanted;
            start = tick;
        }
        last = tick;
        const float t = float(std::min<std::uint64_t>(tick - start, BlendFrames)) / BlendFrames;
        applied = from + (float(target) - from) * (t * t * (3.f - 2.f * t));
        return applied;
    }
};

// The native view has already positioned the camera. Translate its eye and
// target together so the center ray observed by AimReticle stays parallel.
struct DekuShoulder {
    ViewOwner owner{};
    Vec requested{};
    std::int64_t last_us = -1, elapsed_us{};
    static constexpr std::int64_t Duration = 150'000;

    template <class Memory>
    float Blend(Memory& memory, U32 cam, U32 view, std::int64_t now) {
        const U32 mode = memory.Read(cam + CamField::ModeWord).value_or(~0u) & 0xffff;
        if (mode != CamMode::ParallelAim && last_us < 0)
            return 0;
        const U32 game = memory.Read(cam + CamField::Game).value_or(0);
        const U32 player = memory.Read(game + PlayField::Player).value_or(0);
        const U32 setting = memory.Read(cam + CamField::SettingWord).value_or(0) >> 16;
        const auto scene = memory.Read(game + PlayField::SceneWord);
        if (!game || !player || !scene || cam != game + PlayField::MainCamera ||
            view != game + PlayField::View || memory.Read(cam + CamField::Player) != player ||
            (memory.Read(game + PlayField::CameraIndices).value_or(~0u) >> 16) ||
            (memory.Read(game + PlayField::StateWord).value_or(0) & 0xffff) != GameplayState ||
            memory.Read(player + LinkField::ItemAndForm).value_or(0) >> LinkField::FormShift !=
                LinkForm::Deku ||
            memory.Read(player + LinkField::FocusActor) != 0u ||
            (mode != CamMode::ParallelAim && mode != CamMode::Normal && mode != CamMode::Free &&
             mode != CamMode::KeepOn && mode != CamMode::Parallel) ||
            setting == CamSetting::Door || setting == CamSetting::Demo ||
            setting == CamSetting::Scripted) {
            *this = {};
            return 0;
        }
        const ViewOwner next{cam, player, LinkForm::Deku, *scene & 0xffff};
        const bool aiming =
            ThirdPersonAim::Current(memory, game, player) == ThirdPersonAim::AimState::Bubble;
        if (owner != next || now < last_us || now - last_us > Duration) {
            owner = next;
            elapsed_us = 0;
            last_us = now;
        }
        const auto dt = now - last_us;
        last_us = now;
        elapsed_us = std::clamp<std::int64_t>(elapsed_us + (aiming ? dt : -dt), 0, Duration);
        if (!aiming && !elapsed_us)
            *this = {};
        const float t = float(elapsed_us) / Duration;
        return t * t * (3.f - 2.f * t);
    }

    template <class Memory>
    bool FloorProbe(Memory& memory, U32 result) const {
        // After a clear lateral sweep, MM3D probes from five units above the
        // endpoint. A floor hit returns that probe origin plus the polygon
        // normal. A hit along the sweep returns the impact point plus normal.
        Vec point, normal;
        if (!ReadVec(memory, result, point) || !ReadVec(memory, result + 0xc, normal) ||
            normal[1] <= 0.f)
            return false;
        const Vec probe{requested[0] + normal[0], requested[1] + 5.f + normal[1],
                        requested[2] + normal[2]};
        return Distance(point, probe) < .01f;
    }

    template <class Memory>
    bool Request(Memory& memory, U32 view, U32 eye_ptr, U32 at_ptr, U32 up_ptr) {
        Vec eye, at, up, head;
        if (!ReadVec(memory, eye_ptr, eye) || !ReadVec(memory, at_ptr, at) ||
            !ReadVec(memory, up_ptr, up) ||
            !ReadVec(memory, owner[ViewIndex::Player] + LinkField::FocusPosition, head))
            return false;
        const float length = Distance(at, eye);
        if (length < .01f || length > 2000.f)
            return false;
        Vec dir;
        float depth = 0;
        for (unsigned i = 0; i < 3; ++i) {
            dir[i] = (at[i] - eye[i]) / length;
            depth += (head[i] - eye[i]) * dir[i];
        }
        const Vec left{up[1] * dir[2] - up[2] * dir[1], up[2] * dir[0] - up[0] * dir[2],
                       up[0] * dir[1] - up[1] * dir[0]};
        const float norm = Distance(left, {});
        // Projection [5] includes the gameplay FOV. Convert 6% of the
        // displayed width at Deku's head depth to a world-space distance.
        const float lens = std::bit_cast<float>(memory.Read(view + ViewField::ProjectionY).value_or(0));
        if (!(lens > .1f && lens < 20.f && norm > .01f && depth > 0.f && depth < 2000.f))
            return false;
        const float aspect = Widescreen::Active() ? Widescreen::Aspect : Widescreen::NativeAspect;
        const float zoom = Widescreen::supported_layout.load()
                               ? std::clamp(Widescreen::camera_zoom_out.load(), 1.f, 1.5f)
                               : 1.f;
        const float shift = .06f * 2.f * depth * aspect * zoom / lens;
        if (!std::isfinite(shift))
            return false;
        for (unsigned i = 0; i < 3; ++i)
            requested[i] = eye[i] + left[i] * (shift / norm);
        return true;
    }
};

// Sample the final eye after both the shoulder and collision corrections.
// Bubble aim survives release and reloading, even with no held projectile.
template <class Memory, class Registers>
std::uint8_t DekuFade(Memory& memory, const Registers& regs) {
    const U32 cam = regs[4];
    if (!ThirdPersonAim::enabled.load() ||
        (memory.Read(cam + CamField::ModeWord).value_or(0) & 0xffff) != CamMode::ParallelAim)
        return 0;
    const U32 game = memory.Read(cam + CamField::Game).value_or(0);
    const U32 player = memory.Read(cam + CamField::Player).value_or(0);
    if (!game || !player || cam != game + PlayField::MainCamera || regs[0] != game + PlayField::View ||
        ThirdPersonAim::Current(memory, game, player) != ThirdPersonAim::AimState::Bubble ||
        (memory.Read(player + LinkField::Flags1).value_or(0) & PlayerStateFlags1::FirstPerson))
        return 0;

    Vec eye, head, feet;
    if (!ReadVec(memory, regs[1], eye) || !ReadVec(memory, player + LinkField::FocusPosition, head) ||
        !ReadVec(memory, player + LinkField::Position, feet) || feet[1] > head[1])
        return 0;
    // Looking up can put the camera at Deku's feet, well below his focus.
    head[1] = std::clamp(eye[1], feet[1], head[1]);
    constexpr float clear = 52.f, hidden = 26.f;
    const float t = std::clamp((clear - Distance(eye, head)) / (clear - hidden), 0.f, 1.f);
    return std::uint8_t(255.f * t * t * (3.f - 2.f * t) + .5f);
}

struct AimView {
    DekuShoulder shoulder;
    WallRecovery wall;
};

// QueryWall reserves a temporary frame below the game's view arguments.
// The first 0x28 bytes belong to the collision routine. Our tag identifies
// which caller should resume when the guest returns to the publish hook.
namespace WallFrame {
constexpr U32 Tag = 0x28, Camera = 0x2c, SavedR0 = 0x30, Blend = 0x34;
} // namespace WallFrame
namespace ViewFrame {
constexpr U32 Up = 0x28, Eye = 0x34, At = 0x40;
} // namespace ViewFrame

constexpr U32 AimCookie = 0x41494d56;
constexpr U32 ViewScratch = 0x38, DistanceCookie = 0x44495354, ShoulderCookie = 0x44454b55;

static_assert(WallFrame::Blend + 4 == ViewScratch);

template <class Memory>
std::optional<U32> WallScratch(Memory& memory, U32 sp) {
    if (sp < ViewScratch || (sp & 3))
        return {};
    const U32 base = sp - ViewScratch;
    for (unsigned i = 0; i < ViewScratch; i += 4)
        if (!memory.Read(base + i))
            return {};
    return base;
}

template <class Memory, class Registers, class FloatRegisters>
void QueryWall(Memory& memory, Registers& regs, FloatRegisters& fp, const Site& site, U32 base,
               U32 cookie, U32 pivot, const Vec& eye) {
    WriteVec(memory, base, eye);
    memory.Write(base + WallFrame::Tag, base ^ cookie);
    memory.Write(base + WallFrame::Camera, regs[4]);
    memory.Write(base + WallFrame::SavedR0, regs[0]);
    regs[0] = regs[4];
    regs[1] = pivot;
    regs[2] = base;
    regs[3] = 0;
    fp[0] = std::bit_cast<U32>(14.8f);
    regs[13] = base;
    regs[14] = site.publish;
    regs[15] = site.collision;
}

template <class Memory, class Registers>
void RestoreView(Memory& memory, Registers& regs, const Site& site, U32 sp) {
    memory.Write(sp + WallFrame::Tag, 0);
    const U32 parent = sp + ViewScratch;
    regs[13] = parent;
    regs[0] = memory.Read(sp + WallFrame::SavedR0).value();
    regs[1] = parent + ViewFrame::Eye;
    regs[2] = parent + ViewFrame::At;
    regs[3] = parent + ViewFrame::Up;
    regs[14] = site.publish + 4;
    regs[15] = site.look_at;
}

template <class Memory, class Registers, class FloatRegisters>
void PublishDistance(Memory& memory, Registers& regs, FloatRegisters& fp, const Site& site,
                     FormOffset& form_offset, GameplayViewHandoff& view,
                     WallRecovery* scaled_recovery = nullptr, std::uint64_t tick = 0) {
    constexpr U32 scratch = ViewScratch, cookie = DistanceCookie;
    const U32 sp = regs[13], cam = regs[4];
    const bool returning =
        memory.Read(sp + WallFrame::Tag) == (sp ^ cookie) && memory.Read(sp + WallFrame::Camera) == cam;
    // Execute the displaced BL on every ordinary path. The collision query
    // returns to this site with its result and continuation on the guest stack.
    regs[14] = site.publish + 4;
    regs[15] = site.look_at;
    if (returning) {
        Vec tested;
        const U32 parent = sp + scratch;
        if (ReadVec(memory, sp, tested)) {
            if (scaled_recovery)
                scaled_recovery->Finish(regs[0] != 0, tested);
            WriteVec(memory, parent + ViewFrame::Eye, tested);
            Vec pivot;
            if (view.owner[ViewIndex::Camera] == cam && view.frame == tick &&
                ReadVec(memory, parent + ViewFrame::At, pivot)) {
                const float shown = Distance(tested, pivot);
                if (!view.subject && !view.fixed) {
                    view.shown = shown;
                    view.visible_eye = tested;
                } else if (form_offset.handoff)
                    form_offset.handoff->radius = shown;
            }
        }
        RestoreView(memory, regs, site, sp);
        return;
    }
    const float scale = multiplier.load(std::memory_order_relaxed);
    const bool match_orbit = FormCamera::use_c_stick_distance.load(std::memory_order_relaxed);
    const bool form_enabled = form_offset.Enabled();
    if (!std::isfinite(scale) || scale < Minimum || scale > Maximum ||
        (scale == 1.f && !match_orbit && !form_enabled)) {
        view = {};
        return;
    }
    Vec eye, at;
    if (!ReadVec(memory, regs[1], eye) || !ReadVec(memory, regs[2], at))
        return;
    const U32 game = memory.Read(cam + CamField::Game).value_or(0);
    if (!game || ((memory.Read(game + PlayField::StateWord).value_or(0) >> 8) & 255) != 4)
        return;
    const U32 index = memory.Read(game + PlayField::CameraIndices).value_or(~0u) >> 16;
    if (index >= 4 || cam != PlayField::CameraAt(game, index))
        return;
    const U32 player = memory.Read(game + PlayField::Player).value_or(0);
    if (!player || (memory.Read(player).value_or(~0u) & ActorIdAndCategory) != PlayerActor)
        return;
    const U32 form = memory.Read(player + LinkField::ItemAndForm).value_or(~0u) >> LinkField::FormShift;
    if (form >= Forms.size())
        return;
    const U32 mode = memory.Read(cam + CamField::ModeWord).value_or(~0u) & 0xffff;
    const U32 setting = memory.Read(cam + CamField::SettingWord).value_or(0) >> 16;
    const auto scene = memory.Read(game + PlayField::SceneWord);
    const ViewOwner owner{game + PlayField::MainCamera, player, form, scene.value_or(~0u) & 0xffff};
    const bool gameplay =
        GameplayDistanceView(memory, cam, player, index, setting, mode,
                             scene && view.ContinuesOrbit(owner, tick, setting, mode));
    const Vec native_eye = eye;
    const bool adjusted = gameplay && (scale != 1.f || match_orbit) &&
                          AdjustEye(memory, cam, scale, at, eye, match_orbit);
    const float percent = form_enabled
                              ? form_offset.Update(memory, game, player, form, mode, gameplay, tick,
                                                   Distance(eye, at), scale)
                              : 0.f;
    if (percent != 0.f) {
        const float factor = 1.f + percent / 100.f;
        for (unsigned i = 0; i < 3; ++i)
            eye[i] = at[i] + (eye[i] - at[i]) * factor;
    }
    if (index != 0 && scene && view.CopiesGameplayEye(owner, tick, cam, at, eye)) {
        WriteVec(memory, regs[1], view.visible_eye);
        if (form_offset.handoff)
            form_offset.handoff->radius = Distance(view.visible_eye, at);
        return;
    }
    const bool handoff =
        !gameplay && index == 0 && scene && memory.Read(cam + CamField::Player) == player &&
        ((mode == CamMode::Talk && view.Adjust(memory, owner, setting, tick, at, eye)) ||
         (mode == CamMode::Normal && view.HoldEye(memory, owner, setting, tick, at, eye)));
    if (!handoff)
        view = {};
    if (!adjusted && percent == 0.f && !handoff)
        return;
    // The same 0x28-byte wall query used by MM3D's orbit camera can shorten
    // the requested ray. The view gets the result; simulation keeps its own
    // unscaled eye, so the multiplier cannot compound on later updates.
    const auto base = WallScratch(memory, sp);
    if (!base)
        return;
    if (scaled_recovery) {
        if (auto id = OrbitOwner(memory, cam))
            scaled_recovery->Begin(*id, tick, at, eye);
        else
            *scaled_recovery = {};
    }
    if (gameplay && scene) {
        view.owner = owner;
        view.frame = tick;
        view.native_eye = native_eye;
        view.native_at = at;
        view.gameplay_mode = mode;
        view.gameplay_setting = setting;
    }
    QueryWall(memory, regs, fp, site, *base, cookie, regs[2], eye);
}

template <class Memory, class Registers, class FloatRegisters>
void Publish(Memory& memory, Registers& regs, FloatRegisters& fp, const Site& site,
             FormOffset& form_offset, GameplayViewHandoff& view,
             WallRecovery* scaled_recovery = nullptr, std::uint64_t tick = 0,
             AimView* aim = nullptr, std::int64_t now_us = 0) {
    const U32 sp = regs[13];
    const auto returning = [&](U32 cookie) {
        return aim && memory.Read(sp + WallFrame::Tag) == (sp ^ cookie) &&
               memory.Read(sp + WallFrame::Camera) == regs[4];
    };
    // Translate both points equally so the displayed view keeps the aim direction.
    const auto move_eye = [&](const Vec& tested) {
        Vec eye, at;
        if (!ReadVec(memory, regs[1], eye) || !ReadVec(memory, regs[2], at))
            return;
        for (unsigned i = 0; i < 3; ++i)
            at[i] += tested[i] - eye[i];
        WriteVec(memory, regs[1], tested);
        WriteVec(memory, regs[2], at);
    };
    if (returning(AimCookie)) {
        const bool hit = regs[0] != 0;
        RestoreView(memory, regs, site, sp);
        Vec tested;
        if (ThirdPersonAim::enabled.load() && ReadVec(memory, sp, tested)) {
            aim->wall.Finish(hit, tested);
            if (hit || aim->wall.requested < aim->wall.intended)
                move_eye(tested);
        } else {
            aim->wall = {};
        }
        return;
    }
    if (returning(ShoulderCookie)) {
        const bool blocked = regs[0] != 0;
        RestoreView(memory, regs, site, sp);
        const float blend = std::bit_cast<float>(memory.Read(sp + WallFrame::Blend).value_or(0));
        Vec eye;
        if (!ThirdPersonAim::enabled.load())
            return;
        if (blocked && !aim->shoulder.FloorProbe(memory, sp)) {
            aim->shoulder.elapsed_us = 0;
        } else if (blend > 0.f && blend <= 1.f && ReadVec(memory, regs[1], eye)) {
            for (unsigned i = 0; i < 3; ++i)
                eye[i] += (aim->shoulder.requested[i] - eye[i]) * blend;
            move_eye(eye);
        }
    } else {
        PublishDistance(memory, regs, fp, site, form_offset, view, scaled_recovery, tick);
        if (!aim || regs[15] != site.look_at)
            return;
        if (!ThirdPersonAim::enabled.load()) {
            *aim = {};
            return;
        }
        const float blend = aim->shoulder.Blend(memory, regs[4], regs[0], now_us);
        if (blend > 0.f && aim->shoulder.Request(memory, regs[0], regs[1], regs[2], regs[3])) {
            const auto base = WallScratch(memory, sp);
            if (!base)
                return;
            memory.Write(*base + WallFrame::Blend, std::bit_cast<U32>(blend));
            QueryWall(memory, regs, fp, site, *base, ShoulderCookie, regs[1], aim->shoulder.requested);
            return;
        }
    }

    // Weapon mode skips the distance multiplier. Sweep from the player's focus
    // to the final eye, including any lateral shift, even at the default zoom.
    const U32 cam = regs[4];
    if ((memory.Read(cam + CamField::ModeWord).value_or(~0u) & 0xffff) != CamMode::ParallelAim)
        return;
    const U32 game = memory.Read(cam + CamField::Game).value_or(0);
    const U32 player = memory.Read(cam + CamField::Player).value_or(0);
    if (!game || cam != game + PlayField::MainCamera || regs[0] != game + PlayField::View ||
        ThirdPersonAim::Current(memory, game, player, ThirdPersonAim::AimUse::Reticle) ==
            ThirdPersonAim::AimState::None)
        return;
    Vec head, eye;
    if (!ReadVec(memory, player + LinkField::FocusPosition, head) || !ReadVec(memory, regs[1], eye) ||
        Distance(head, eye) > 2000.f)
        return;
    const auto base = WallScratch(memory, regs[13]);
    if (!base)
        return;
    const U32 form = memory.Read(player + LinkField::ItemAndForm).value_or(0) >> LinkField::FormShift;
    const U32 scene = memory.Read(game + PlayField::SceneWord).value_or(0) & 0xffff;
    aim->wall.Begin({cam, player, form, scene}, tick, head, eye);
    if (aim->wall.pending)
        QueryWall(memory, regs, fp, site, *base, AimCookie, player + LinkField::FocusPosition, eye);
}
} // namespace MM3D::CameraDistance
