// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/guest_addresses.h"
#include "mm3d/guest_layout.h"
#include "mm3d/hud_adjustments.h"
#include "mm3d/hud_appearance.h"
#include "mm3d/n64_clock.h"
#include "mm3d/aim_reticle.h"
#include "mm3d/diagnostics.h"
#include "mm3d/fast_time.h"
#include "mm3d/death_penalties.h"
#include "mm3d/stick_controls.h"
#include "mm3d/native_inventory.h"
#include "mm3d/native_minimap.h"
#include "mm3d/native_startup.h"
#include "mm3d/photo_capture.h"
#include "mm3d/notebook_popups.h"
#include <span>
#include "mm3d/ui_layout.h"

namespace MM3D::PlayerHud {

using namespace NativeInventory;
using namespace HudAdjustments;
// Developer baseline, independent of player-facing HUD preferences.
inline AtomicButtonPose rupee_keys, rupee_number, carrots;
inline std::atomic<float> carrots_final_hours_y{FinalHoursCarrotY};
inline std::atomic<bool> rupee_leading_zeros{false};
inline std::atomic<float> dpad_x{0}, dpad_y{0};

inline void ApplyDpadPosition(float x, float y) {
    dpad_x = x;
    dpad_y = y;
}

inline std::atomic<float> magic_height{0}; // Zero leaves the installed layout unchanged.

inline void ApplyMagicHeight(float height) {
    magic_height = height;
}

inline void ApplyCarrots(const ButtonPose& p) {
    carrots.x = p.x;
    carrots.y = p.y;
    carrots.scale = p.scale;
}

inline void ApplyRupeeKeys(const ButtonPose& p) {
    rupee_keys.x = p.x;
    rupee_keys.y = p.y;
    rupee_keys.scale = p.scale;
}

inline std::atomic<float> counter_digit_spacing{0.f};

inline void ApplyRupeeNumber(const ButtonPose& p, float spacing = 0.f) {
    rupee_number.x = p.x;
    rupee_number.y = p.y;
    rupee_number.scale = p.scale;
    counter_digit_spacing = spacing;
}

struct Bounds {
    float left = 1e9f, top = 1e9f, right = -1e9f, bottom = -1e9f;

    bool Valid() const {
        return left <= right && top <= bottom;
    }

    void Add(float x, float y) {
        left = std::min(left, x);
        right = std::max(right, x);
        top = std::min(top, y);
        bottom = std::max(bottom, y);
    }

    void Add(const Bounds& b) {
        if (b.Valid()) {
            Add(b.left, b.top);
            Add(b.right, b.bottom);
        }
    }
};

enum class Anchor { TopLeft, TopRight, BottomLeft, Center };
// The rupee update selects all three native numeral frames when the balance
// changes. It then reads the wallet tier every update to color the icon.
constexpr U32 RupeeWalletPC = 0x59ac38, RupeeWalletWord = 0xee001a10, RupeeWalletSVC = 0xfff954;

template <class Memory>
bool RupeeWalletCodeMatches(Memory& memory) {
    return memory.Read(RupeeWalletPC) == RupeeWalletWord && memory.Read(0x59aba4) == 0xe5950030u &&
           memory.Read(0x59abbc) == 0xe5950034u && memory.Read(0x59ac10) == 0xe1c70eb4u &&
           memory.Read(0x59ac34) == 0xe1a01132u;
}

template <class Memory>
void UpdateRupeeColumns(Memory& memory, U32 hud, U32 wallet, bool show_leading_zeros) {
    if (!Pointer(hud, 0x1e8))
        return;
    const auto cached_balance = memory.Read(hud + 0x1e4);
    if (!cached_balance)
        return;
    const int balance = static_cast<std::int16_t>(*cached_balance & 0xffff);
    // Match the native widget visibility setter. Mark the change before the
    // layout pass so newly visible columns receive their matrices and opacity.
    const auto set_visible = [&](U32 slot, bool visible) {
        const U32 pane = memory.Read(hud + slot).value_or(0);
        if (!Pointer(pane, 0x8c))
            return;
        const auto flags = memory.Read(pane + 0x84);
        if (!flags || bool(*flags & 1) == visible)
            return;
        const auto inherited = memory.Read(pane + 0x88);
        if (!inherited)
            return;
        constexpr U32 visibility_dirty = 1u << 17;
        memory.Write(pane + 0x84, (*flags & ~1u) | visibility_dirty | U32(visible));
        memory.Write(pane + 0x88,
                     (*inherited & ~visibility_dirty) | (visible ? visibility_dirty : 0u));
    };

    constexpr U32 tens_pane = 0x30, hundreds_pane = 0x34;
    set_visible(tens_pane, show_leading_zeros || balance >= 10);
    set_visible(hundreds_pane, (show_leading_zeros && wallet != 0) || balance >= 100);
}

struct RupeeBounce {
    std::int64_t duration_us = 0;
    U32 owner = 0;
    int balance = -1;
    std::int64_t last_update = 0;
    std::array<std::int64_t, 3> ends{};

    void Update(U32 hud, int amount, std::int64_t now) {
        const std::int64_t duration = 1000LL * rupee_bounce_ms.load();
        if (duration != duration_us || owner != hud || balance < 0 || amount < balance ||
            now < last_update || now - last_update > 500000) {
            duration_us = duration;
            ends = {};
        } else if (amount > balance) {
            int place = 1;
            for (auto& end : ends) {
                if (amount / place % 10 != balance / place % 10) {
                    // Finish the current arc and queue at most one more, even on large payouts.
                    if (end <= now)
                        end = now + duration;
                    else if (end - now <= duration)
                        end += duration;
                }
                place *= 10;
            }
        }
        owner = hud;
        balance = amount;
        last_update = now;
    }

    float Lift(unsigned column, std::int64_t now) const {
        if (!duration_us || now < last_update || now >= ends[column])
            return 0.f;
        const float phase = float((ends[column] - now) % duration_us) / duration_us;
        return rupee_bounce_height.load() * 4.f * phase * (1.f - phase);
    }
};

// UpdateCarrot has already read the riding bit when it compares the row's
// visibility. The dismount handler keeps that bit set until Link lands.
constexpr U32 CarrotVisibilityPC = 0x7d27d4, CarrotVisibilityWord = 0xe5913084,
              CarrotVisibilitySVC = 0xfff955;
constexpr U32 DismountAction = 0x22ff14;

template <class Memory>
bool CarrotVisibilityCodeMatches(Memory& memory) {
    return memory.Read(CarrotVisibilityPC) == CarrotVisibilityWord &&
           memory.Read(0x7d27bc) == 0xe2800a11 && memory.Read(0x7d27c4) == 0xe596101c &&
           memory.Read(0x7d27c8) == 0xe2132502 && memory.Read(0x7d27dc) == 0xe15c0000 &&
           memory.Read(0x226044) == DismountAction && memory.Read(0x230058) == 0xe3c11502;
}

template <class Memory, class Registers>
void UpdateCarrotVisibility(Memory& memory, Registers& regs) {
    const U32 row = regs[1];
    const U32 flags = memory.Read(row + 0x84).value_or(0);
    regs[3] = flags; // displaced LDR r3,[r1,#0x84]
    const auto opacity = memory.Read(row + 0x80), defaults = memory.Read(row + 0x88);
    if (!opacity || !defaults || regs[0] < 0x11000)
        return;
    const auto action = memory.Read(regs[0] - 0x11000 + 0xe14);
    if (!action)
        return;
    const float old = std::bit_cast<float>(*opacity);
    if (!std::isfinite(old) || old < 0 || old > 1)
        return;
    const bool riding = regs[2] != 0;
    // Use the same eight updates as the other HUD fades. A hidden row
    // starts at zero even when the layout initialized its opacity to one.
    const float start = (flags & 1) ? old : 0.f;
    const float alpha = !riding                     ? 0.f
                        : *action == DismountAction ? std::max(0.f, start - .125f)
                                                    : std::min(1.f, start + .125f);
    if (alpha != old) {
        constexpr U32 opacity_dirty = 1u << 26;
        memory.Write(row + 0x80, std::bit_cast<U32>(alpha));
        regs[3] = flags | opacity_dirty;
        memory.Write(row + 0x84, regs[3]);
        memory.Write(row + 0x88,
                     (*defaults & ~opacity_dirty) | (alpha == 1.f ? opacity_dirty : 0u));
    }

    // Let the original setter propagate visibility and process spent carrots.
    regs[12] = regs[2] = alpha > 0.f;
}

// Restoration loads the two opacity steps once before updating the item,
// action, nonessential, heart and timer groups.
constexpr U32 FadeStepPC = 0x7d4188, FadeStepWord = 0xe3a0b000, FadeStepSVC = 0xfff951;

template <class Memory>
bool FadeStepCodeMatches(Memory& memory) {
    return memory.Read(FadeStepPC) == FadeStepWord && memory.Read(0x7d417c) == 0xed9f6a3bu &&
           memory.Read(0x7d4180) == 0xeddf5a3bu && memory.Read(0x7d41e0) == 0x0ef07a65u &&
           memory.Read(0x7d41e4) == 0x1ef07a46u &&
           memory.Read(0x7d4270) == std::bit_cast<U32>(-.125f) &&
           memory.Read(0x7d4274) == std::bit_cast<U32>(.125f);
}

template <class Memory>
U32 CurrentGameplay(Memory& memory) {
    const U32 context = memory.Read(GuestAddress::UiContextPointer).value_or(0);
    if (!Pointer(context, 0x170))
        return 0;
    const U32 game = memory.Read(context + UiField::Game).value_or(0);
    if (!Pointer(game, 0x14c) ||
        ((memory.Read(game + PlayField::StateWord).value_or(0) >> 8) & 255) != 4)
        return 0;
    return game;
}

constexpr U32 GossipStoneTimeMessage = 0x20d2; // "Only [time] remaining!"
constexpr U32 SwordCurseMessage = 0x00f7;      // "You've been cursed! You can't draw your sword!"

constexpr bool KnownGameplayNotice(U32 message) {
    switch (message) {
    case 0x0011: // Dungeon Stray Fairy
    case 0x00f3: // Last Stray Fairy in a dungeon
    case 0x0579: // Clock Town Stray Fairy
    case 0x0052: // Gold Skulltula Spirit
    case 0x00fc: // Last Gold Skulltula Spirit
    case 0x1b95: // "Your notes echoed far..." uses different end commands across languages.
    // The Bomber catch handler selects one of these five lines by catch count.
    case 0x0721:
    case 0x0722:
    case 0x0723:
    case 0x0724:
    case 0x072c: // Fifth catch, before the scene transition.
    // The fishing owner's hat reaction selects a warning or one of two wallet responses.
    case 0x5a05: // Warning
    case 0x5a00: // Demands Link's rupees
    case 0x5a04: // Empty wallet
    case GossipStoneTimeMessage:
    case SwordCurseMessage:
        return true;
    default:
        return false;
    }
}

template <class Memory>
bool SlidingDoorTraversal(Memory& memory, U32 game) {
    if (!Pointer(game, PlayField::Player + 4))
        return false;
    const U32 index = memory.Read(game + PlayField::CameraIndices).value_or(~0u) >> 16;
    if (index < 4 &&
        (memory.Read(PlayField::CameraAt(game, index) + CamField::SettingWord).value_or(0) >> 16) ==
            CamSetting::Door)
        return true; // Active DOORC camera.
    // The type-2 door branch at 0x3ef878 starts the scripted walk, then
    // copies the accepted door type to +0x92f. The nearby Open prompt only
    // sets the candidate at +0x914. Some rooms keep the gameplay camera.
    const U32 player = memory.Read(game + PlayField::Player).value_or(0);
    return Pointer(player, 0xe18) && memory.Read(player + LinkField::Action) == 0x1faf14 &&
           (memory.Read(player + 0x92c).value_or(0) >> 24) == 2;
}

template <class Memory>
bool GameplayHudTransition(Memory& memory, U32 game) {
    // Scene update 0x176c58 checks the signed departure/arrival trigger at
    // +C529 and advances the transition state at +C85A until the fade ends.
    const U32 trigger = (memory.Read(game + 0xc528).value_or(0) >> 8) & 0xff;
    if (trigger == 20 || trigger == 0xec || (memory.Read(game + 0xc858).value_or(0) & 0xff0000))
        return true;
    const U32 index = memory.Read(game + PlayField::CameraIndices).value_or(~0u) >> 16;
    if (index > 3)
        return false;
    const U32 camera = PlayField::CameraAt(game, index);
    return (memory.Read(camera + CamField::SettingWord).value_or(0) >> 16) ==
           CamSetting::Transformation;
}

template <class Memory>
bool MinigameResultActive(Memory& memory, U32 game) {
    // The playground locks Link and stops timer 4 (6), then holds the result (7).
    // Honey & Darling clears the timer (5 -> 0) during the result dialogue,
    // so the hearts there must follow the actual HUD fade independently.
    const U32 timer = memory.Read(PhotoCapture::ActiveSave + 0x3544).value_or(0) & 0xff;
    if ((timer != 6 && timer != 7) || !Pointer(game, PlayField::Player + 4))
        return false;
    const U32 player = memory.Read(game + PlayField::Player).value_or(0);
    return Pointer(player, LinkField::Flags1 + 4) &&
           (memory.Read(player + LinkField::Flags1).value_or(0) & 0x20);
}

// MessageWindow reads this GMSG table when it opens. Inspect the final command
// so the HUD policy is available while the first line is still printing.
template <class Memory>
bool EndsWithTimedDismissal(Memory& memory, U32 message) {
    constexpr U32 data = 0x6b3738;
    const U32 base = memory.Read(data + 4).value_or(0), size = memory.Read(data + 12).value_or(0);
    if (size < 36 || size > 0x1000000 || !Pointer(base, size) || memory.Read(base) != 0x47534d47 ||
        memory.Read(base + 4) != 1 || memory.Read(data + 8) != base + 16 ||
        memory.Read(data + 16) != 20)
        return false;
    const U32 count = memory.Read(base + 8).value_or(0);
    if (!count || count > (size - 16) / 20)
        return false;
    U32 lo = 0, hi = count;
    while (lo < hi) {
        const U32 mid = lo + (hi - lo) / 2, entry = base + 16 + 20 * mid;
        const auto key = memory.Read(entry);
        if (!key)
            return false;
        const U32 id = *key & 0xffff;
        if (id < message) {
            lo = mid + 1;
            continue;
        }
        if (id > message) {
            hi = mid;
            continue;
        }
        const U32 offset = memory.Read(entry + 12).value_or(0),
                  length = memory.Read(entry + 16).value_or(0);
        if (offset < 16 + 20 * count || offset > size || length > size - offset || length < 10 ||
            ((offset | length) & 1))
            return false;
        const U32 end = base + offset + length;
        const auto half = [&](U32 at) {
            const auto word = memory.Read(at & ~3u);
            return word ? ((*word >> ((at & 2) * 8)) & 0xffff) : ~0u;
        };

        // Commands are halfword aligned. The escape byte before 0x29 may
        // occupy either byte of the preceding halfword depending on the text.
        const U32 escape = half(end - 10), delay = half(end - 6);
        return (escape == 0x007f || (escape >> 8) == 0x7f) && half(end - 8) == 0x29 && delay > 0 &&
               delay <= 0xffff && half(end - 4) == 0x7f && half(end - 2) == 0;
    }
    return false;
}

template <class Memory>
bool IsGameplayNotice(Memory& memory, U32 game, U32 message) {
    if (KnownGameplayNotice(message))
        return true;
    if (!message)
        return false;
    if (!Pointer(game, 0xc85c) || memory.Read(game + 0x837c) != 0u)
        return false; // Native talk actor.
    if (!GameplayHudTransition(memory, game) && !SlidingDoorTraversal(memory, game)) {
        const U32 player = memory.Read(game + PlayField::Player).value_or(0);
        if (!Pointer(player, LinkField::Flags1 + 4) ||
            memory.Read(game + PlayField::MainCamera + CamField::Player) != player ||
            memory.Read(game + PlayField::CameraIndices).value_or(~0u) >> 16 ||
            (memory.Read(player + LinkField::Flags1).value_or(~0u) & 0x20000041) ||
            (memory.Read(game + PlayField::MainCamera + CamField::ModeWord).value_or(~0u) & 0xffff) ==
                CamMode::Talk ||
            (memory.Read(0x687c24) == game && !(memory.Read(0x687c14).value_or(~0u) & 0x8000)))
            return false;
    }
    return EndsWithTimedDismissal(memory, message);
}

struct HudMessage {
    U32 id{}, owner{};
    bool notice{};
};

template <class Memory>
HudMessage ActiveHudMessage(Memory& memory, std::optional<U32> game = std::nullopt) {
    const U32 window = memory.Read(GuestAddress::MessageWindowPointer).value_or(0);
    if (!Pointer(window, 0x448) || !memory.Read(window + MessageField::Phase).value_or(0))
        return {};
    const U32 owner = memory.Read(window + MessageField::Game).value_or(0);
    if (!owner || (game && *game != owner) || !LayoutNamed(memory, window, "MessageWindow"))
        return {};
    const U32 id = memory.Read(window + MessageField::Id).value_or(0);
    return {id, owner, IsGameplayNotice(memory, owner, id)};
}

// The A and B icon updates each select a local opacity target after reading
// HudState. Both execute VMOVNE s1,s0 when GlobalContext::hide_hud is set.
constexpr U32 ActionOpacityA = 0x5f9d78, ActionOpacityB = 0x5fa490;
constexpr U32 ActionOpacityWord = 0x1ef00a40, ActionOpacityASVC = 0xfff952,
              ActionOpacityBSVC = 0xfff953;

template <class Memory>
bool ActionOpacityCodeMatches(Memory& memory, U32 pc) {
    if (memory.Read(pc) != ActionOpacityWord)
        return false;
    if (pc == ActionOpacityA)
        return memory.Read(pc - 0x2c) == 0xe2813c86u && memory.Read(pc - 0x14) == 0xe1d3c7f2u &&
               memory.Read(pc - 0x10) == 0xe35e0000u && memory.Read(0x5fa06c) == 0x825eu;
    return pc == ActionOpacityB && memory.Read(pc - 0x30) == 0xe2883c86u &&
           memory.Read(pc - 0x28) == 0xe1d337f4u && memory.Read(pc - 0x0c) == 0xe35c0000u &&
           memory.Read(0x5fa750) == 0x825eu;
}

template <class Memory>
bool HideCruiseHud(Memory& memory, U32 message, bool hud_hidden) {
    // The boat sets eventInf byte 0x2f bit 1 on departure and clears it on arrival.
    // The native shutter checks this same flag before accepting a cruise photo.
    if (!(memory.Read(GuestAddress::EventFlags).value_or(0) & 0x02000000))
        return false;
    // Follow the shared fade through the handoff out of Koume's multi-page greeting.
    if (hud_hidden || message == 0x09e3)
        return true;
    const U32 phase = PhotoCapture::ShutterPhase(memory);
    return phase >= 1 && phase <= 5; // Viewfinder, capture, preview and return.
}

template <class Memory>
bool WaterValveSequenceActive(Memory& memory, U32 game) {
    if (!Pointer(game, PlayField::BackgroundActors + 4) ||
        (memory.Read(game + PlayField::SceneWord).value_or(~0u) & 0xffff) != SceneId::GreatBayTemple)
        return false;
    // The cutscene manager records the requesting actor when the camera takes over.
    constexpr U32 manager = 0x687c14;
    const bool playing =
        memory.Read(manager + 0x10) == game && (memory.Read(manager).value_or(~0u) & 0x8000) == 0;
    const U32 owner = playing ? memory.Read(manager + 8).value_or(0) : 0;
    U32 actor = memory.Read(game + PlayField::BackgroundActors).value_or(0); // Background actor list.
    for (unsigned count = 0; count < 256 && Pointer(actor, 0x228); ++count) {
        if ((memory.Read(actor).value_or(0) & ActorIdAndCategory) == 0x01010c &&
            memory.Read(actor + ActorField::Update).value_or(0) != 0) {
            // Both valve variants switch actions as soon as a push is accepted.
            // The wheel can request its own shot as the water flow changes.
            const auto action = memory.Read(actor + 0x20c);
            if (action == 0x37f104 ||
                action == 0x305578 || // Rotating valve, then waiting for camera.
                action == 0x33bc74 || action == 0x2a8ca4 || // One-way valve, then sinking.
                (memory.Read(actor + 0x224).value_or(0) & (8u << 16)) || actor == owner)
                return true;
        }
        actor = memory.Read(actor + ActorField::Next).value_or(0);
    }
    return false;
}

struct FountainHud {
    bool hide = false;
    float refill_opacity = 0.f;
};

// Both fountain refills undim the heart group independently of the rest of
// the HUD. The Great Fairy also hides the HUD during her gift and dialogue.
template <class Memory>
FountainHud GreatFairyHud(Memory& memory, U32 game, HudMessage message = {}) {
    constexpr U32 GreatFairy = 0x0600d2, GreatFairyUpdate = 0x4b24b8;
    constexpr U32 Action = 0x1f8, RefillBeam = 0x26de84, RefillTimer = 0xda4;
    constexpr U32 FairyGroup = 0x0600ee, GroupUpdate = 0x424b7c;
    constexpr U32 GroupAction = 0x200, GroupHeal = 0x3be2c0, GroupIdle = 0x58b7f8;
    constexpr U32 GroupTimer = 0x1f8, GroupFlagsWord = 0x1fc, GroupFinished = 8u << 16;
    if (!Pointer(game, PlayField::Props + 4) ||
        (memory.Read(game + PlayField::SceneWord).value_or(~0u) & 0xffff) != SceneId::FairyFountain)
        return {};
    // Both actors start healing at 90 and decrement after the action.
    FountainHud result;
    U32 actor = memory.Read(game + PlayField::Props).value_or(0);
    for (unsigned count = 0; count < 256 && Pointer(actor, GroupAction + 4); ++count) {
        const U32 id = memory.Read(actor).value_or(0) & ActorIdAndCategory;
        if (id == FairyGroup && memory.Read(actor + ActorField::Update) == GroupUpdate) {
            // The small fairies release Link straight into gameplay (0x3be364).
            // Let both meters retain their native alpha as the counters return.
            const auto action = memory.Read(actor + GroupAction);
            const U32 timer = memory.Read(actor + GroupTimer).value_or(~0u) & 0xffff;
            if ((action == GroupHeal && timer < 90) ||
                (action == GroupIdle && timer == 0 && !message.id &&
                 (memory.Read(actor + GroupFlagsWord).value_or(0) & GroupFinished) &&
                 !GameplayHudTransition(memory, game)))
                result.refill_opacity = 1.f;
        }
        if (id == GreatFairy && Pointer(actor, RefillTimer + 4) &&
            memory.Read(actor + ActorField::Update) == GreatFairyUpdate) {
            switch (memory.Read(actor + Action).value_or(0)) {
            case RefillBeam: {
                // Only the Great Fairy fades the meters back out for dialogue.
                const U32 timer = memory.Read(actor + RefillTimer).value_or(~0u) & 0xffff;
                const float opacity = timer < 90 ? std::min(1.f, timer / 8.f) : 0.f;
                return {opacity == 0.f, opacity};
            }
            case 0x2be700:
            case 0x2a1db8:
            case 0x3326c0:
            case 0x332564:
            case 0x3327f0:
            case 0x26e03c:
                return {true};
            }
        }
        actor = memory.Read(actor + ActorField::Next).value_or(0);
    }
    return result;
}

template <class Memory>
bool HoneyDarlingPlatformRising(Memory& memory, U32 game) {
    if (!Pointer(game, PlayField::Npcs + 4) ||
        (memory.Read(game + PlayField::SceneWord).value_or(~0u) & 0xffff) != SceneId::HoneyAndDarling)
        return false;
    U32 actor = memory.Read(game + PlayField::Npcs).value_or(0); // First NPC in Honey & Darling's shop.
    for (unsigned count = 0; count < 256 && Pointer(actor, 0x308); ++count) {
        if ((memory.Read(actor).value_or(0) & ActorIdAndCategory) == 0x040080 &&
            memory.Read(actor + ActorField::Update) == 0x356c6c) {
            // En_Fu selects one platform warm-up per day. All three hand off to
            // the round action on the same update that starts the timer.
            const auto action = memory.Read(actor + 0x304);
            return action == 0x425dc0 || action == 0x425c2c || action == 0x49ca58;
        }
        actor = memory.Read(actor + ActorField::Next).value_or(0);
    }
    return false;
}

constexpr bool MinigameDialogue(U32 message) {
    if (message >= 0x03fd && message <= 0x0408)
        return true; // Town gallery rules, records, results and retries.
    switch (message) {
    case 0x03f6: // Town Shooting Gallery entry fee confirmation
    case 0x0a2a: // Swamp Shooting Gallery entry fee confirmation
    case 0x0a2b: // Swamp Shooting Gallery rules
    case 0x0a2c: // Repeat rules
    case 0x0a32: // Round result
    case 0x0a33: // Play again
    case 0x0a34: // Perfect score
    case 0x0a35: // Consolation prize
    case 0x272d: // Swordsman's School expert course, perfect score
    case 0x272e: // Expert course, below the required score
        return true;
    default:
        return false;
    }
}

// The group update and the separate A/B updates must agree on overrides.
// Leave Restoration in control of the direction on ordinary frames.
enum class HudFade { Native, Hide, Show };

template <class Memory>
HudFade ResolveHudFade(Memory& memory, U32 game, HudMessage message, bool hud_hidden = false) {
    // Scripted hides take priority over gameplay notices. A notice can
    // arrive before the cutscene or transition that produced it has finished.
    if (SlidingDoorTraversal(memory, game) || MinigameResultActive(memory, game) ||
        WaterValveSequenceActive(memory, game) || HoneyDarlingPlatformRising(memory, game) ||
        GreatFairyHud(memory, game, message).hide || MinigameDialogue(message.id) ||
        HideCruiseHud(memory, message.id, hud_hidden))
        return HudFade::Hide;
    if (!message.notice)
        return HudFade::Native;
    return GameplayHudTransition(memory, game) ? HudFade::Hide : HudFade::Show;
}

template <class Memory, class Registers, class FloatRegisters>
void ApplyActionOpacity(Memory& memory, bool button_a, const Registers& regs, FloatRegisters& fp) {
    const U32 game = regs[button_a ? 1 : 8];
    // Only the group update supplies the overall HUD hide flag. The A/B
    // registers instead describe the native button-only hide condition.
    const auto fade = ResolveHudFade(memory, game, ActiveHudMessage(memory, game));
    if (fade != HudFade::Native)
        fp[1] = std::bit_cast<U32>(fade == HudFade::Show ? 1.f : 0.f);
    else if (regs[button_a ? 14 : 12] != 0)
        fp[1] = fp[0]; // Displaced VMOVNE.
}

template <class Memory, class FloatRegisters>
float ApplyFadeSteps(Memory& memory, U32 game, bool hud_hidden, FloatRegisters& fp) {
    const auto message = ActiveHudMessage(memory, game);
    // Take the minimap's step before overriding the direction for the other HUD groups.
    const float map_step = std::bit_cast<float>(message.notice ? fp[12] : fp[11]);
    const auto fade = ResolveHudFade(memory, game, message, hud_hidden);
    if (fade == HudFade::Hide)
        fp[11] = fp[12];
    if (fade == HudFade::Show)
        fp[12] = fp[11];
    return map_step;
}

// These sequences can start before the common HUD fade or outlast the textbox.
// Suppress only the heart slots, leaving the nested magic meter alone.
template <class Memory>
bool HideHeartSlots(Memory& memory, U32 game, U32 scene) {
    if (NotebookPopups::displayed.OnScreen(memory))
        return true;
    if (!Pointer(game, PlayField::Player + 4))
        return false;
    if (scene == SceneId::WestClockTown) { // West Clock Town, silent dance and bow.
        constexpr U32 manager = 0x687c14;
        const U32 shot = memory.Read(manager).value_or(~0u) & 0xffff;
        if ((shot == 11 || shot == 12) && memory.Read(manager + 0x10) == game)
            return true;
    }
    const U32 player = memory.Read(game + PlayField::Player).value_or(0);
    // The bottle dispatcher at 0x1e3990 installs this action for every drink.
    return Pointer(player, 0xe18) && memory.Read(player + LinkField::Action) == 0x1e6d6c;
}

struct HudOpacity {
    std::array<float, Count> factor;
    bool hide_heart_slots = false;

    HudOpacity() {
        factor.fill(1.f);
    }
};

template <class Memory>
float GroupOpacity(Memory& memory, U32 node, float fallback) {
    if (!node)
        return fallback;
    const auto bits = memory.Read(node + 0x80);
    if (!bits)
        return fallback;
    const float value = std::bit_cast<float>(*bits);
    return value >= 0 && value <= 1 ? value : fallback;
}

// Resolved widget alpha already includes the parent fade. Only supply the
// missing portion, so a partially faded group never gets brighter or fades twice.
constexpr float FadeFactor(float current, float limit) {
    return current > limit ? limit / current : 1.f;
}

template <class Memory, class Find>
HudOpacity ResolveHudOpacity(Memory& memory, Find find, HudMessage message) {
    // Restoration can independently hide buttons (0x7d41cc) and force hearts
    // back on (0x7d4258). Read the parent fades, never an individual icon.
    const float buttons = NativeMinimap::ButtonGroupOpacity(memory);
    const float counters = GroupOpacity(memory, find("non_essential_g"), 1.f);
    const float common = std::min(buttons, counters);
    HudOpacity result;
    result.factor[Rupees] = FadeFactor(counters, common);

    const U32 game = CurrentGameplay(memory);
    const U32 scene = game ? (memory.Read(game + PlayField::SceneWord).value_or(~0u) & 0xffff) : ~0u;
    if (scene == SceneId::FairyFountain) {
        // The fairy returns to idle before the camera hands control back.
        // Keep following the HUD even after the actor disappears.
        // A button-only fade during normal play should not hide the meters.
        const auto fountain = GreatFairyHud(memory, game, message);
        const float limit = fountain.hide ? common : std::max(counters, fountain.refill_opacity);
        const float hearts = GroupOpacity(memory, find("heart_g"), 0.f);
        result.factor[Hearts] = result.factor[Magic] = FadeFactor(hearts, limit);
        return result;
    }
    result.hide_heart_slots = HideHeartSlots(memory, game, scene);
    if (common == 1.f)
        return result;

    const float hearts = GroupOpacity(memory, find("heart_g"), 0.f);
    result.factor[Magic] = FadeFactor(hearts, common);
    // During dialogue use the same effective fade as the counters. Outside
    // dialogue the game may hide just the buttons while Link is controllable.
    if (game && !message.notice && (!message.id || message.owner == game))
        result.factor[Hearts] = FadeFactor(hearts, message.id ? common : counters);
    return result;
}

inline NativeInventory::Hook::Affine Mapping(const Bounds& b, Anchor anchor, float scale,
                                             float padding) {
    const float x = anchor == Anchor::TopRight ? b.right
                    : anchor == Anchor::Center ? (b.left + b.right) * .5f
                                               : b.left;
    const float y = anchor == Anchor::BottomLeft ? b.bottom
                    : anchor == Anchor::Center   ? (b.top + b.bottom) * .5f
                                                 : b.top;
    return {scale, 0, 0, scale, x * (1 - scale), y * (1 - scale) + padding};
}

struct Hook {
    AimReticle::Sight aim_sight;
    NativeInventory::Hook helper;
    using Write = NativeInventory::Hook::Write;
    std::vector<std::vector<Write>> frames;
    // A/B and X/Y/I/II live in different layouts. Cache their unadjusted
    // rendered bounds so all six scale about the same top-right corner.
    std::array<Bounds, 2> button_bounds;
    std::array<Bounds, 6> button_faces;
    Bounds resting_heart, rupee_icon;
    RupeeBounce rupee_bounce;
    Bounds clock_bounds; // Hud2 draws the carrots separately from Hud's clock.
    std::optional<std::uint64_t> last_final_minute;
    Bounds countdown_bounds;
    U32 countdown_carrot_row = 0;

    bool OverlapsCountdown(const Bounds& row, const NativeInventory::Hook::Affine& pose,
                           const NativeInventory::Hook::Affine& clock) const {
        // Use the resting position throughout the mount and dismount fades.
        const auto& timer = countdown_bounds;
        return timer.Valid() && pose.xx * row.left + pose.tx < clock.xx * timer.right + clock.tx &&
               pose.xx * row.right + pose.tx > clock.xx * timer.left + clock.tx &&
               pose.yy * row.top + pose.ty < clock.yy * timer.bottom + clock.ty &&
               pose.yy * row.bottom + pose.ty > clock.yy * timer.top + clock.ty;
    }

    template <class Memory, class Find>
    void FadeCountdownMoon(Memory& memory, const Find& find) {
        // Hud may draw before Hud2. Read the current mount fade directly from
        // the row, independent of which individual carrots have been spent.
        const U32 row = countdown_carrot_row;
        if (!Named(memory, row, "carrot_status") || !(memory.Read(row + 0x84).value_or(0) & 1))
            return;
        const float alpha = Unit(std::bit_cast<float>(memory.Read(row + 0x80).value_or(0)), 0.f);
        if (alpha == 0.f)
            return;
        // The intro and idle moons use separate panes. Keep their native
        // animation and leave the numeric counter and normal clock untouched.
        for (const char* name : {"icon_last_moon00_timer_pane", "icon_last_moon01_timer_pane"}) {
            const auto pane = find(name);
            if (!pane)
                continue;
            const auto bits = memory.Read(pane + PaneField::Alpha);
            if (!bits)
                continue;
            const float opacity = std::bit_cast<float>(*bits);
            if (!(opacity > 0.f && opacity <= 1.f))
                continue;
            const U32 faded = std::bit_cast<U32>(opacity * (1.f - alpha));
            frames.back().push_back({pane + PaneField::Alpha, *bits, faded});
            memory.Write(pane + PaneField::Alpha, faded);
        }
    }

    // Tatl (Hud.chat_alart) belongs to the D-pad in Hud2. Keep the native
    // upper-left bounds so both layouts use the same anchor and vertical push.
    // Cache bounds, not a transform: slider changes apply in either draw order.
    std::array<Bounds, 3> upper_bounds; // Dpad, Magic, Hearts

    struct RestingCostPane {
        U32 node{};
        NativeInventory::Hook::Affine pose{1, 0, 0, 1, 0, 0};
    };

    template <class Memory>
    bool Measure(Memory& memory, U32 node, Bounds& bounds, const RestingCostPane* cost = nullptr,
                 U32 first_heart = 0, bool rupee_row = false, bool visible_only = false) {
        std::vector<Write> unused;
        std::vector<U32> nodes;
        if (!helper.Transform(memory, node, unused, nodes, {1, 0, 0, 1, 0, 0}))
            return false;
        const auto f = [&](U32 at) -> std::optional<float> {
            auto b = memory.Read(at);
            if (!b)
                return {};
            float v = std::bit_cast<float>(*b);
            return std::isfinite(v) ? std::optional<float>(v) : std::nullopt;
        };

        for (auto n : nodes) {
            auto geo = memory.Read(n + PaneField::Geometry);
            if (!geo)
                return false;
            if (!*geo)
                continue;
            auto type = memory.Read(*geo + 4);
            if (!type)
                return false;
            if ((*type & 65535) != 6)
                continue;
            if (visible_only &&
                (!(memory.Read(n + PaneField::Flags).value_or(0) & PaneField::Visible) ||
                 !(f(n + PaneField::Alpha).value_or(0) > 0)))
                continue;
            auto x = f(*geo + RectField::X), y = f(*geo + RectField::Y), w = f(*geo + RectField::Width),
                 h = f(*geo + RectField::Height);
            // Hud2 nests the yellow cost strip inside heart_status. Its initial
            // matrix is identity until the game first shows it, then it retains
            // its last drawn pose. Preserve the idle HUD pivot across both states.
            if (cost && n == cost->node && x && y && w && h) {
                const auto& p = cost->pose;
                bounds.Add(p.tx + p.xx * *x, p.ty + p.yy * *y);
                bounds.Add(p.tx + p.xx * (*x + *w), p.ty + p.yy * (*y + *h));
                continue;
            }
            auto xx = f(n + PaneField::XX), xy = f(n + PaneField::XY), yx = f(n + PaneField::YX),
                 yy = f(n + PaneField::YY), tx = f(n + PaneField::TranslateX),
                 ty = f(n + PaneField::TranslateY);
            if (!x || !y || !w || !h || !xx || !xy || !yx || !yy || !tx || !ty)
                return false;
            const float previous_left = bounds.left, previous_top = bounds.top;
            for (float px : {*x, *x + *w})
                for (float py : {*y, *y + *h})
                    bounds.Add(*tx + *xx * px + *xy * py, *ty + *yx * px + *yy * py);
            // An unused NumAll column has an identity matrix until first shown.
            // Retain its local left edge in the rupee row's scale pivot even
            // when a save starts with all three columns already positioned.
            if (rupee_row && *x < bounds.left && Named(memory, n, "num00_pane"))
                bounds.left = *x;
            if (first_heart && Named(memory, n, "heart_pane")) {
                // Use the resting slot matrix for the corner of the first heart.
                // A face can be pulsing, or still have an identity matrix in an unused slot.
                if (!resting_heart.Valid()) {
                    const auto xx0 = f(first_heart + PaneField::XX),
                               xy0 = f(first_heart + PaneField::XY),
                               tx0 = f(first_heart + PaneField::TranslateX);
                    const auto yx0 = f(first_heart + PaneField::YX),
                               yy0 = f(first_heart + PaneField::YY),
                               ty0 = f(first_heart + PaneField::TranslateY);
                    if (xx0 && xy0 && tx0 && yx0 && yy0 && ty0)
                        for (float px : {*x, *x + *w})
                            for (float py : {*y, *y + *h})
                                resting_heart.Add(*tx0 + *xx0 * px + *xy0 * py,
                                                  *ty0 + *yx0 * px + *yy0 * py);
                }
                if (resting_heart.Valid()) {
                    bounds.left = std::min(previous_left, resting_heart.left);
                    bounds.top = std::min(previous_top, resting_heart.top);
                }
            }
        }
        return bounds.Valid();
    }

    template <class Memory>
    void ExpandOutlineQuads(Memory& memory, const std::vector<U32>& nodes) {
        if (!HudAppearance::renderer_active || !HudAppearance::outline_geometry)
            return;
        const auto pad = HudAppearance::Padding(HudAppearance::DrawStyle());
        std::vector<std::pair<U32, float>> geometries;
        for (auto pane : nodes) {
            if (!Named(memory, pane, "heart_pane"))
                continue;
            const auto geo = memory.Read(pane + PaneField::Geometry);
            if (!geo || !Pointer(*geo, RectField::Size))
                continue;
            const auto get = [&](U32 offset) {
                const auto word = memory.Read(*geo + offset);
                return word ? std::bit_cast<float>(*word) : std::numeric_limits<float>::quiet_NaN();
            };

            // Heart.mfl shares its centered 12x12 quad across instances.
            // Animations select the fill row and defense column independently.
            if (get(0x14) != -6 || get(0x18) != -6 || get(0x20) != 12 || get(0x24) != 12 ||
                std::abs(get(0x28) - 482.f / 512.f) > .0001f || !std::isfinite(get(0x28)) ||
                get(0x30) != 12.f / 512.f || get(0x34) != 12.f / 256.f)
                continue;
            const float sx =
                std::abs(std::bit_cast<float>(memory.Read(pane + PaneField::XX).value_or(0)));
            const float sy =
                std::abs(std::bit_cast<float>(memory.Read(pane + PaneField::YY).value_or(0)));
            if (!(sx > 0 && sy > 0))
                continue;
            const float expansion = std::clamp(
                1.f + std::ceil(std::max(pad[0] / (6 * sx), pad[1] / (6 * sy))), 1.f, 64.f);
            auto existing = std::find_if(geometries.begin(), geometries.end(),
                                         [&](auto entry) { return entry.first == *geo; });
            if (existing == geometries.end())
                geometries.emplace_back(*geo, expansion);
            else
                existing->second = std::max(existing->second, expansion);
        }
        for (auto [geo, expansion] : geometries) {
            for (U32 offset : {0x14u, 0x18u, 0x20u, 0x24u, 0x28u}) {
                const float value = std::bit_cast<float>(*memory.Read(geo + offset));
                const float adjusted = offset == 0x28
                                           ? value + (HudAppearance::HeartTag + expansion - 1)
                                           : value * expansion;
                Write write{geo + offset, std::bit_cast<U32>(value), std::bit_cast<U32>(adjusted)};
                frames.back().push_back(write);
                memory.Write(write.address, write.after);
            }
        }
    }

    template <class Memory>
    void PlaceCounterNumbers(Memory& memory, U32 layout, std::int64_t now) {
        const ButtonPose p{rupee_number.x.load(), rupee_number.y.load(), rupee_number.scale.load()};
        const float spacing = counter_digit_spacing.load();
        const bool custom_placement = p.x != 0 || p.y != 0 || p.scale != 1 || spacing != 0;
        const U32 group = VisiblePath(memory, layout + 8, {"all", "non_essential_g"});
        if (!group) {
            rupee_bounce = {};
            return;
        }
        const float row_scale = Scale(Rupees) * rupee_keys.scale.load();
        // Anchor each number at its own units column after the shared HUD transform.
        const bool bounce = bounce_rupees.load();
        const auto place = [&](std::span<const U32> columns, bool align_baseline) {
            const U32 units = *columns.begin();
            if (!units)
                return;
            const auto x = memory.Read(units + PaneField::TranslateX),
                       y = memory.Read(units + PaneField::TranslateY);
            if (!x || !y)
                return;
            const float tx = (1 - p.scale) * std::bit_cast<float>(*x) + row_scale * p.x;
            const float ty = (1 - p.scale) * std::bit_cast<float>(*y) + row_scale * p.y;
            std::vector<Write> writes;
            std::vector<U32> seen;
            float column_x = tx;
            unsigned index = 0;
            for (U32 column : columns) {
                if (column) {
                    float column_y = ty;
                    if (bounce && !align_baseline)
                        column_y -= rupee_bounce.Lift(index, now) * row_scale * p.scale;
                    if (align_baseline && column != units) {
                        const auto native_y = memory.Read(column + PaneField::TranslateY);
                        if (!native_y)
                            return;
                        column_y +=
                            p.scale * (std::bit_cast<float>(*y) - std::bit_cast<float>(*native_y));
                    }
                    if ((custom_placement || column_y != 0) &&
                        !helper.Transform(memory, column, writes, seen,
                                          {p.scale, 0, 0, p.scale, column_x, column_y}))
                        return;
                }
                ++index;
                column_x -= spacing * row_scale * p.scale;
            }
            for (const auto& w : writes)
                memory.Write(w.address, w.after);
            frames.back().insert(frames.back().end(), writes.begin(), writes.end());
        };
        if (custom_placement || bounce) {
            const U32 rupees = VisiblePath(memory, group, {"rupee_g", "num_rupy"});
            const std::array columns{VisiblePath(memory, rupees, {"rank_a"}),
                                     VisiblePath(memory, rupees, {"rank_ten"}),
                                     VisiblePath(memory, rupees, {"rank_hundred"})};
            // Sample the same signed halfword the game's number update uses.
            // The visible Hud2 draw owns both the previous balance and the hop.
            if (bounce && columns[0]) {
                const auto wallet = memory.Read(DeathPenalties::Wallet);
                const int amount = wallet ? static_cast<std::int16_t>(*wallet & 0xffff) : -1;
                rupee_bounce.Update(layout, std::min(amount, 999), now);
            } else
                rupee_bounce = {};
            place(columns, false);
        } else
            rupee_bounce = {};
        // Hud2 shares these columns between keys and Skulltulas. In the HD layout
        // the tens slot is two local pixels lower. Use the resolved units baseline
        // so other layouts and the HUD scales get the appropriate correction.
        const U32 key_row = VisiblePath(memory, group, {"key_g"});
        const U32 key_units = VisiblePath(memory, key_row, {"num_key"});
        const U32 key_tens = VisiblePath(memory, key_row, {"num_key_rank_ten"});
        if (custom_placement || key_tens)
            place(std::array{key_units, key_tens}, true);
    }

    template <class Memory>
    void PlaceMinigameCounter(Memory& memory, U32 group, U32 message) {
        if (!group)
            return;
        const auto flags = memory.Read(group + PaneField::Flags);
        if (!flags || !(*flags & 1))
            return;
        // The brothers' race introductions, results and rematch choices.
        if (message >= 0x10ce && message <= 0x1109) {
            frames.back().push_back({group + PaneField::Flags, *flags, *flags & ~PaneField::Visible});
            memory.Write(group + PaneField::Flags, *flags & ~PaneField::Visible);
            return;
        }
        const float spacing = counter_digit_spacing.load();
        if (spacing == 0)
            return;
        // Hud and Hud2 use the same 11-unit digit pitch. The rupee spacing
        // control is in HUD pixels at the rupee row's native half scale.
        constexpr float native_rupee_scale = .5f;
        const float scale = std::bit_cast<float>(memory.Read(group + PaneField::XX).value_or(0));
        const float step = spacing * scale / native_rupee_scale;
        if (!std::isfinite(step) || step == 0)
            return;
        std::vector<Write> writes;
        std::vector<U32> seen;
        float dx = 0;
        for (const char* name : {"num_d", "num_c", "num_b", "num_a"}) {
            const U32 digit = VisiblePath(memory, group, {name});
            if (!digit)
                continue;
            if (dx != 0 && !helper.Transform(memory, digit, writes, seen, {1, 0, 0, 1, dx, 0}))
                return;
            dx -= step;
        }
        for (const auto& w : writes)
            memory.Write(w.address, w.after);
        frames.back().insert(frames.back().end(), writes.begin(), writes.end());
    }

    template <class Memory>
    void BringBeatingHeartForward(Memory& memory, U32 group) {
        if (!group)
            return;
        const U32 list = memory.Read(group + PaneField::Children).value_or(0),
                  count = memory.Read(group + PaneField::ChildCount).value_or(0);
        if (count < 2 || count > 256 || !Pointer(list, count * 4))
            return;
        std::array<U32, 20> hearts{};
        for (unsigned i = 0; i < std::min<U32>(count, hearts.size()); ++i) {
            const U32 slot = memory.Read(list + i * 4).value_or(0);
            char name[] = "heart00";
            name[5] += (i / 10);
            name[6] += (i % 10);
            if (!Named(memory, slot, name))
                return;
            hearts[i] = slot;
            const U32 heart = memory.Read(slot + PaneField::ChildLayout).value_or(0);
            if (!LayoutNamed(memory, heart, "Heart"))
                return;
            const U32 track = memory.Read(heart + 0x188).value_or(0);
            if (!Pointer(track, 0x18) ||
                !DialogueScale::Name(memory, memory.Read(track + 4).value_or(0), "heart_beat") ||
                !(memory.Read(track + 8).value_or(0) & 1))
                continue;
            // Earlier siblings are in front. Move only the active instance,
            // preserving the relative order of every other heart and layer.
            if (i)
                for (unsigned j = 0; j <= i; ++j) {
                    const U32 address = list + j * 4, value = j ? hearts[j - 1] : slot;
                    frames.back().push_back({address, hearts[j], value});
                    memory.Write(address, value);
                }
            return;
        }
    }

    template <class Memory>
    void SpaceHearts(Memory& memory, const std::vector<U32>& nodes) {
        const float spacing = heart_spacing.load();
        if (spacing == 1.f)
            return;
        std::array<U32, 20> hearts{};
        for (unsigned i = 0; i < hearts.size(); ++i) {
            char name[] = "heart00";
            name[5] = '0' + i / 10;
            name[6] = '0' + i % 10;
            for (auto node : nodes)
                if (Named(memory, node, name)) {
                    hearts[i] = node;
                    break;
                }
        }
        std::vector<Write> writes;
        std::vector<U32> seen;
        // Translate whole heart instances (including empty/fill/pulse layers).
        // Keep the first heart in each row fixed; apply after player scaling so
        // spacing follows both the editor baseline and player size adjustments.
        for (unsigned i = 0; i < hearts.size(); ++i) {
            const auto first = hearts[i / 10 * 10], node = hearts[i];
            if (!first || !node || i % 10 == 0)
                continue;
            const auto a = memory.Read(first + PaneField::TranslateX),
                       b = memory.Read(node + PaneField::TranslateX);
            if (!a || !b)
                return;
            const float origin = std::bit_cast<float>(*a), x = std::bit_cast<float>(*b);
            if (!std::isfinite(origin) || !std::isfinite(x))
                return;
            const float dx = (x - origin) * (spacing - 1.f);
            if (!helper.Transform(memory, node, writes, seen, {1, 0, 0, 1, dx, 0}))
                return;
        }
        for (auto w : writes)
            memory.Write(w.address, w.after);
        frames.back().insert(frames.back().end(), writes.begin(), writes.end());
    }

    template <class Memory>
    void MoveButtons(Memory& memory, const std::vector<U32>& nodes, bool actions) {
        constexpr std::array<const char*, 6> icons{"icon_item_x_g",   "icon_item_y_g",
                                                   "icon_item_1_g",   "icon_item_2_g",
                                                   "a_action_button", "b_action_button"};
        constexpr std::array<const char*, 4> bases{"btn_x_g", "btn_y_g", "btn_corner01_g",
                                                   "btn_corner03_g"};
        std::vector<Write> writes;
        std::vector<U32> seen;
        for (unsigned i = 0; i < 6; ++i) {
            if (actions != (i >= 4))
                continue;
            const auto slot = StickControls::ItemLayoutIndex(i, 2);
            const float dx = button_x[slot].load() * LayoutZoom(),
                        dy = button_y[slot].load() * LayoutZoom();
            if (!dx && !dy)
                continue;
            for (auto n : nodes)
                if (Named(memory, n, icons[i]) || (i < 4 && Named(memory, n, bases[i])))
                    if (!helper.Transform(memory, n, writes, seen,
                                          {1, 0, 0, 1, float(dx), float(dy)}))
                        return;
        }
        for (auto w : writes)
            memory.Write(w.address, w.after);
        frames.back().insert(frames.back().end(), writes.begin(), writes.end());
    }

    template <class Memory>
    void OffsetMagicForHeartRows(Memory& memory, U32 meter, U32 slot) {
        if (!meter || !slot)
            return;
        const U32 heart = memory.Read(slot + PaneField::ChildLayout).value_or(0);
        if (!LayoutNamed(memory, heart, "Heart"))
            return;
        // UpdateHeart keeps the eleventh Heart layout locally visible for an
        // owned container, even when it is empty or the whole HUD is fading.
        const auto flags = memory.Read(heart + 8 + 0x84);
        if (!flags)
            return;
        const float offset = (*flags & 1) ? magic_two_row_y.load() : magic_one_row_y.load();
        if (offset == 0)
            return;
        std::vector<Write> writes;
        std::vector<U32> seen;
        if (!helper.Transform(memory, meter, writes, seen, {1, 0, 0, 1, 0, offset * Scale(Hearts)}))
            return;
        for (const auto& w : writes)
            memory.Write(w.address, w.after);
        frames.back().insert(frames.back().end(), writes.begin(), writes.end());
    }

    template <class Memory>
    void InsetCountdown(Memory& memory, U32 group) {
        // Hud.mfl packs the six digit glyphs' source cells and the colon
        // directly next to other art. The digit selection is a pane UV offset.
        std::vector<U32> nodes;
        std::vector<Write> unused;
        if (!helper.Transform(memory, group, unused, nodes, {1, 0, 0, 1, 0, 0}))
            return;
        for (U32 node : nodes) {
            const U32 geo = memory.Read(node + PaneField::Geometry).value_or(0);
            if (!Pointer(geo, 0x38) || (memory.Read(geo + 4).value_or(0) & 65535) != 6)
                continue;
            const auto origin = memory.Read(geo + 0x28), extent = memory.Read(geo + 0x30);
            if (!origin || !extent || memory.Read(geo + 0x2c) != std::bit_cast<U32>(72.f / 256))
                continue;
            if (!((*origin == 0 && *extent == std::bit_cast<U32>(8.f / 512)) ||
                  (*origin == std::bit_cast<U32>(80.f / 512) &&
                   *extent == std::bit_cast<U32>(4.f / 512))))
                continue;
            for (const auto w :
                 {Write{geo + 0x28, *origin,
                        std::bit_cast<U32>(std::bit_cast<float>(*origin) + .5f / 512)},
                  Write{geo + 0x30, *extent,
                        std::bit_cast<U32>(std::bit_cast<float>(*extent) - 1.f / 512)}}) {
                frames.back().push_back(w);
                memory.Write(w.address, w.after);
            }
        }
    }

    struct Group {
        std::vector<U32> roots;
        Part part;
        Anchor anchor;
        bool bottom = false;
        U32 anchor_node = 0;
    };

    template <class Memory>
    void ApplyOpacity(Memory& memory, std::span<const Group> groups, const HudOpacity& opacity,
                      float alpha) {
        std::vector<Write> fades;
        std::vector<U32> faded;
        const auto fade = [&](const Group& group) {
            const float factor = alpha * opacity.factor[group.part];
            if (factor == 1)
                return true;
            for (U32 root : group.roots) {
                std::vector<Write> unused;
                std::vector<U32> children;
                if (!helper.Transform(memory, root, unused, children, {1, 0, 0, 1, 0, 0}))
                    return false;
                for (U32 node : children) {
                    if (std::find(faded.begin(), faded.end(), node) != faded.end())
                        continue;
                    faded.push_back(node);
                    const auto bits = memory.Read(node + PaneField::Alpha);
                    if (!bits)
                        return false;
                    const float native = std::bit_cast<float>(*bits);
                    if (!std::isfinite(native))
                        return false;
                    fades.push_back(
                        {node + PaneField::Alpha, *bits, std::bit_cast<U32>(native * factor)});
                }
            }
            return true;
        };

        // Magic is nested in heart_status and may have a stricter fade.
        for (const auto& group : groups)
            if (group.part == Magic && !fade(group))
                return;
        for (const auto& group : groups)
            if (group.part != Magic && !fade(group))
                return;
        for (auto w : fades)
            memory.Write(w.address, w.after);
        frames.back().insert(frames.back().end(), fades.begin(), fades.end());
    }

    template <class Memory>
    void HideClockPane(Memory& memory, U32 node) {
        if (!node)
            return;
        const auto flags = memory.Read(node + PaneField::Flags);
        if (flags && (*flags & 1)) {
            frames.back().push_back({node + PaneField::Flags, *flags, *flags & ~PaneField::Visible});
            memory.Write(node + PaneField::Flags, *flags & ~PaneField::Visible);
        }
    }

    template <class Memory, class Find>
    N64Clock::View ReadN64Clock(Memory& memory, const Find& find) {
        const auto day = memory.Read(DeathPenalties::Day),
                   time_word = memory.Read(DeathPenalties::Time);
        if (!day || !time_word)
            return {};
        // The day, time and HUD can change on separate frames at moon crash.
        // Bridge only the rollover from the last minute, never a fresh day 3 dawn.
        const auto frame = guest_frames.load();
        const auto ticks = *time_word & 0xffffu;
        const bool rolling = last_final_minute && frame - *last_final_minute <= 2;
        const bool cycle_expired = *day == 4 ||
            (rolling && (*day == 0 || *day == 1 ||
                         (*day == 3 && ticks >= 0x4000 && ticks < 0x4100)));
        if (!cycle_expired && (*day < 1 || *day > 3))
            return {};
        const auto regular_timer = find("game_timer_g"), final_hours_timer = find("last_timer_g");
        const auto visible = [&](U32 node) {
            return node && (memory.Read(node + PaneField::Flags).value_or(0) & PaneField::Visible);
        };
        if (!visible(regular_timer) && !visible(final_hours_timer))
            return {};
        for (const char* name : {"all", "timer_g"})
            if (const auto parent = find(name); parent && !visible(parent))
                return {};
        // Read the resolved pane opacity after the HUD pass, including the
        // player's opacity slider. Only hide the two native time displays.
        const auto alpha = [&](U32 node, U32 detail_pane) {
            if (!visible(node))
                return 0.f;
            if (detail_pane && !visible(detail_pane))
                return 0.f;
            return Unit(std::bit_cast<float>(
                    memory.Read((detail_pane ? detail_pane : node) + PaneField::Alpha).value_or(0)),
                0.f);
        };
        const float opacity = std::max(alpha(regular_timer, find("timer_decoration_g")),
                                       alpha(final_hours_timer, find("last_counter_g")));
        const bool drawable = opacity > 0 && clock_bounds.Valid();
        const float visibility =
            NativeStartup::TopVisibility(memory, NativeStartup::CoverColors::BlackOrWhite);
        constexpr auto final_minute = 0x4000u - 46u; // 65536 ticks per day
        if (*day == 4 || (*day == 3 && ticks >= final_minute && ticks < 0x4000))
            last_final_minute = frame;
        else if (!cycle_expired)
            last_final_minute.reset();
        if (drawable || cycle_expired) {
            HideClockPane(memory, regular_timer);
            HideClockPane(memory, final_hours_timer);
        }
        if (!drawable)
            return {};
        // Both clocks use screen-pixel offsets. Grow the taller dial upward
        // from the existing bottom edge so its day marker stays on screen.
        const float center = (clock_bounds.left + clock_bounds.right) * .5f;
        return {cycle_expired ? 3u : *day,
                cycle_expired ? 0x4000u : (*time_word & 0xffffu),
                memory.Read(FastTime::ExtraTimeSpeed) == 0xffffffffu,
                center + X(Clock) + n64_clock_x.load(),
                clock_bounds.bottom - Bottom() + Y(Clock) + n64_clock_y.load(),
                N64ClockScale(),
                opacity * visibility,
                frame,
                cycle_expired};
    }

    template <class Memory>
    void Begin(Memory& memory, U32 layout, std::int64_t now = 0) {
        const bool nested =
            std::any_of(frames.begin(), frames.end(), [](const auto& f) { return !f.empty(); });
        frames.emplace_back();
        if (nested)
            return;
        if (layout == memory.Read(GuestAddress::MessageWindowPointer).value_or(0) && layout) {
            if (!ActiveHudMessage(memory).notice)
                return;
            const float visibility = std::min(NativeStartup::TopVisibility(memory),
                                              NativeMinimap::ButtonGroupOpacity(memory));
            if (visibility == 1.f)
                return;
            std::vector<Write> unused, writes;
            std::vector<U32> nodes;
            if (!helper.Transform(memory, layout + 8, unused, nodes, {1, 0, 0, 1, 0, 0}))
                return;
            for (U32 node : nodes) {
                const auto bits = memory.Read(node + PaneField::Alpha);
                if (!bits)
                    return;
                const float opacity = std::bit_cast<float>(*bits) * visibility;
                if (!std::isfinite(opacity) ||
                    !helper.Stage(memory, writes, node + PaneField::Alpha, std::bit_cast<U32>(opacity)))
                    return;
            }
            for (auto w : writes)
                memory.Write(w.address, w.after);
            frames.back() = std::move(writes);
            return;
        }
        const bool hud = LayoutNamed(memory, layout, "Hud"),
                   hud2 = LayoutNamed(memory, layout, "Hud2"),
                   icons = LayoutNamed(memory, layout, "HudItemIconSet");
        if (!hud && !hud2 && !icons)
            return;
        if (hud && (ThirdPersonAim::enabled.load() || aim_sight.projectile))
            aim_sight.Observe(memory, CurrentGameplay(memory), guest_frames.load(),
                              guest_frame_time_us.load());
        const bool use_n64_clock = hud && N64Clock::enabled.load();
        if (hud && !use_n64_clock)
            last_final_minute.reset();
        std::vector<Write> unused;
        std::vector<U32> nodes;
        if (!helper.Transform(memory, layout + 8, unused, nodes, {1, 0, 0, 1, 0, 0}))
            return;
        const auto find = [&](const char* name) {
            for (auto n : nodes)
                if (Named(memory, n, name))
                    return n;
            return U32{0};
        };
        RestingCostPane cost;
        if (hud2)
            if (auto meter = find("magic_gauge_g")) {
                cost.node = find("gauge_yellow_pane");
                const float target = magic_height.load();
                const auto sy = memory.Read(meter + 0x4c);
                Bounds bar;
                if (auto base = find("gauge_base"))
                    Measure(memory, base, bar);
                if (!bar.Valid())
                    Measure(memory, meter, bar);
                if (std::isfinite(target) && target > 0 && sy && bar.Valid()) {
                    const float installed = std::bit_cast<float>(*sy);
                    if (std::isfinite(installed) && installed > 0) {
                        // Local Y scale includes the height already baked into the
                        // archive. Replace it rather than multiplying it twice.
                        const float ratio = target * magic_height_factor.load() / installed;
                        if (ratio != 1.f) {
                            std::vector<Write> height_writes;
                            std::vector<U32> seen;
                            // The layout origin is not the visible top edge; panes
                            // can extend above it. Grow downward from the frame top.
                            cost.pose.yy = ratio;
                            cost.pose.ty = bar.top * (1 - ratio);
                            if (!helper.Transform(memory, meter, height_writes, seen,
                                                  {1, 0, 0, ratio, 0, cost.pose.ty}))
                                return;
                            for (auto w : height_writes)
                                memory.Write(w.address, w.after);
                            frames.back() = std::move(height_writes);
                        }
                    }
                }
                const float width = magic_width.load();
                if (width != 1.f && bar.Valid()) {
                    // Anchor to the visible frame, not the changing green fill.
                    // Transform the entire meter before MagicBorder clones its
                    // frame/shadow so every layer follows the same right edge.
                    std::vector<Write> width_writes;
                    std::vector<U32> seen;
                    cost.pose.xx = width;
                    cost.pose.tx = bar.left * (1 - width);
                    if (!helper.Transform(memory, meter, width_writes, seen,
                                          {width, 0, 0, 1, cost.pose.tx, 0}))
                        return;
                    for (auto w : width_writes)
                        memory.Write(w.address, w.after);
                    frames.back().insert(frames.back().end(), width_writes.begin(),
                                         width_writes.end());
                }
            }
        std::vector<Group> groups;
        const auto add = [&](const char* name, Part part, Anchor anchor, bool bottom = false,
                             const char* reference = nullptr) {
            if (auto n = find(name))
                groups.push_back({{n}, part, anchor, bottom, reference ? find(reference) : 0});
        };
        U32 key_row = 0;
        if (hud2) {
            countdown_carrot_row = 0;
            add("heart_status", Hearts, Anchor::TopLeft);
            add("magic_gauge_g", Magic, Anchor::TopLeft, false, "gauge_base");
            add("hud_dpad", Dpad, Anchor::TopLeft);
            // The native digit columns already align. Scale both rows around
            // the rupee row's fixed anchor: their differently shaped icons must
            // not give each row a separate pivot (or counts drift at larger sizes).
            std::vector<U32> counters;
            const auto rupees = find("rupee_g");
            if (rupees)
                counters.push_back(rupees);
            key_row = find("key_g");
            if (key_row)
                counters.push_back(key_row);
            if (!counters.empty())
                groups.push_back({counters, Rupees, Anchor::BottomLeft, true, rupees});
            add("carrot_status", Carrots, Anchor::Center, true);
            std::vector<U32> roots;
            for (const char* name : {"item_icon_set", "icon_item_oca_g"})
                if (auto n = find(name))
                    roots.push_back(n);
            if (!roots.empty())
                groups.push_back({roots, Buttons, Anchor::TopRight});
        }
        if (icons)
            groups.push_back({{layout + 8}, Buttons, Anchor::TopRight});
        const auto message = ActiveHudMessage(memory);
        if (hud) {
            // Widget draw adds byte 0xdd to the inherited pixel-snap state.
            // LayoutShader floors each transformed corner when that state is
            // active, so a constant-width clock digit can grow by a pixel as it moves.
            if (const U32 clock = find("game_timer_g")) {
                const auto flags = memory.Read(clock + 0xdc);
                if (flags && (*flags & 0xff00u)) {
                    frames.back().push_back({clock + 0xdc, *flags, *flags & ~0xff00u});
                    memory.Write(clock + 0xdc, *flags & ~0xff00u);
                }
            }
            countdown_bounds = {};
            if (auto countdown = find("last_counter_g")) {
                InsetCountdown(memory, countdown);
                const auto last = find("last_timer_g");
                if (!message.notice && last &&
                    (memory.Read(last + PaneField::Flags).value_or(0) & PaneField::Visible) &&
                    (memory.Read(countdown + PaneField::Flags).value_or(0) & PaneField::Visible) &&
                    Measure(memory, last, countdown_bounds, nullptr, 0, false, true))
                    FadeCountdownMoon(memory, find);
            }
            add("action_button_g", Buttons, Anchor::TopRight);
            add("minigame_g", Minigame, Anchor::TopRight);
            // Both clock displays share the main clock's anchor. Including the
            // countdown in the bounds would move that anchor when it appears.
            std::vector<U32> clock_roots;
            for (const char* name : {"game_timer_g", "last_timer_g"})
                if (auto n = find(name)) {
                    clock_roots.push_back(n);
                    if (message.notice)
                        HideClockPane(memory, n);
                }
            auto clock_anchor = find("timer_decoration_g");
            if (!clock_anchor)
                clock_anchor = find("game_timer_g");
            if (!clock_roots.empty())
                groups.push_back({clock_roots, Clock, Anchor::Center, true, clock_anchor});
            add("eventTimer", Timer, Anchor::Center);
            add("chat_alart", Dpad, Anchor::TopLeft);
        }

        // Measure every group before applying any player transformations.
        if (hud2) {
            resting_heart = {};
            rupee_icon = {};
            if (auto icon = find("icon_rupy"))
                Measure(memory, icon, rupee_icon);
        }
        std::vector<Bounds> measured(groups.size());
        if (hud)
            clock_bounds = {};
        for (unsigned i = 0; i < groups.size(); ++i) {
            const auto& g = groups[i];
            auto& b = measured[i];
            if (g.anchor_node)
                Measure(memory, g.anchor_node, b, nullptr, 0, g.part == Rupees);
            if (!b.Valid()) {
                const U32 first_heart = g.part == Hearts ? find("heart00") : 0;
                for (auto n : g.roots)
                    Measure(memory, n, b, g.part == Hearts ? &cost : nullptr, first_heart);
            }
            if (g.part == Clock)
                clock_bounds = b;
            if (g.part == Carrots) {
                // Use the six carrot faces, excluding the animated flash layers.
                // Include spent carrots so using a boost never shifts the pivot.
                Bounds faces;
                for (auto n : g.roots) {
                    std::vector<Write> unused;
                    std::vector<U32> children;
                    if (helper.Transform(memory, n, unused, children, {1, 0, 0, 1, 0, 0}))
                        for (auto child : children)
                            if (Named(memory, child, "carrot_pane"))
                                Measure(memory, child, faces);
                }
                if (faces.Valid())
                    b = faces;
            }
            if (g.part == Buttons) {
                // Item artwork, action labels and inactive ocarina panes can extend
                // far beyond the button circles. They must not define the pivot.
                Bounds bases;
                constexpr std::array names{"btn_x_g",        "btn_y_g",         "btn_corner01_g",
                                           "btn_corner03_g", "a_action_button", "b_action_button"};
                for (unsigned slot = hud ? 4 : 0; slot < (hud ? 6 : 4); ++slot) {
                    Bounds face;
                    if (auto node = find(names[slot])) {
                        if (hud) {
                            std::vector<U32> children;
                            if (helper.Transform(memory, node, unused, children,
                                                 {1, 0, 0, 1, 0, 0}))
                                for (auto child : children)
                                    if (Named(memory, child, "a_button_base")) {
                                        node = child;
                                        break;
                                    }
                        }
                        Measure(memory, node, face);
                    }
                    bases.Add(face);
                    // Keep the calibrated reference layout, but anchor zoom to
                    // the circle drawn inside the positioned item icon. The
                    // separate btn_* widgets can be elsewhere in diamond mode.
                    if (!hud) {
                        constexpr std::array item_bases{"icon_x_base", "icon_y_base", "icon_1_base",
                                                        "icon_2_base"};
                        Bounds visible;
                        if (auto node = find(item_bases[slot]);
                            node && Measure(memory, node, visible))
                            face = visible;
                    }
                    button_faces[slot] = face;
                }
                if (bases.Valid())
                    b = bases;
                if (b.Valid())
                    button_bounds[hud ? 1 : 0] = b;
            }
        }
        if (hud2) {
            upper_bounds = {};
            for (unsigned i = 0; i < groups.size(); ++i)
                if (groups[i].part == Hearts || groups[i].part == Magic || groups[i].part == Dpad)
                    upper_bounds[groups[i].part] = measured[i];
        }
        Bounds upper;
        for (const auto& b : upper_bounds)
            upper.Add(b);
        const float global = reference_overall.load(), zoom = LayoutZoom();
        // The same reference-size placement supplies the pivot to all three
        // upper-left groups, including the separately submitted Tatl indicator.
        const auto upper_mapping = [&](Part part, const Bounds& b) {
            float push = 0;
            for (const auto other : {Hearts, Magic}) {
                const auto& above = upper_bounds[other];
                if (other != part && above.Valid() && above.bottom <= b.top)
                    push += (above.bottom - above.top) * (LocalScale(other) - 1);
            }
            const float local = LocalScale(part), scale = global * local;
            return NativeInventory::Hook::Affine{
                scale,
                0,
                0,
                scale,
                upper.left * (1 - global) + global * b.left * (1 - local) +
                    HorizontalPadding(part) + X(part) + (part == Dpad ? dpad_x.load() : 0.f),
                upper.top * (1 - global) + global * (b.top * (1 - local) + push) + Top() + Y(part) +
                    (part == Dpad ? dpad_y.load() : 0.f)};
        };
        std::vector<Write> writes;
        for (unsigned i = 0; i < groups.size(); ++i) {
            const auto& g = groups[i];
            auto b = measured[i];
            ButtonPose baseline;
            if (g.part == Rupees || g.part == Carrots) {
                const auto& pose = g.part == Rupees ? rupee_keys : carrots;
                baseline = {pose.x.load(), pose.y.load(), pose.scale.load()};
                if (!std::isfinite(baseline.x) || !std::isfinite(baseline.y) ||
                    !std::isfinite(baseline.scale) || baseline.scale <= 0)
                    baseline = {};
            }
            const float scale = global * LocalScale(g.part) * baseline.scale,
                        padding = g.bottom ? -Bottom() : Top();

            if (g.part == Buttons) {
                b = {};
                for (const auto& part : button_bounds)
                    b.Add(part);
            }
            // Do not scale Tatl around its own corner. Until Hud2 has been
            // observed, leave it native rather than inventing a D-pad anchor.
            if (hud && g.part == Dpad)
                b = upper_bounds[Dpad];
            if (!b.Valid())
                continue;
            auto mapping = Mapping(b, g.anchor, scale, padding);
            // EventTimer contains alternate language panes and animated digits.
            // Their combined bounds are not the visible timer's center. Anchor
            // horizontal scaling to the native top screen's center instead.
            if (g.part == Timer)
                mapping.tx = 200.f * (1 - scale);
            // Compose editor size/position before user scaling about the moved
            // anchor. User offsets/padding remain screen pixels.
            mapping.tx += baseline.x;
            mapping.ty += baseline.y;
            mapping.tx += HorizontalPadding(g.part) + X(g.part);
            mapping.ty += Y(g.part);
            float pivot_x = g.anchor == Anchor::Center     ? (b.left + b.right) * .5f
                            : g.anchor == Anchor::TopRight ? b.right
                                                           : b.left;
            float pivot_y = g.bottom ? b.bottom : b.top;
            if (g.part == Timer) {
                pivot_x = 200.f;
                // Inactive locale panes and digit layouts can extend above
                // the screen. Zoom around the positioned stopwatch's top.
                if (zoom != 1.f) {
                    Bounds stopwatch;
                    if (const U32 pane = find("icon_timer_pane");
                        pane && Measure(memory, pane, stopwatch))
                        pivot_y = stopwatch.top;
                }
            }
            if (g.part == Rupees && rupee_icon.Valid()) {
                pivot_x = rupee_icon.left;
                pivot_y = rupee_icon.bottom;
            }

            // Convert the native anchor to its positioned, reference-size location.
            pivot_x = mapping.xx * pivot_x + mapping.tx;
            pivot_y = mapping.yy * pivot_y + mapping.ty;
            // Carrots are drawn by Hud2, so use the active display directly.
            const bool n64_carrots = g.part == Carrots && N64Clock::enabled.load();
            if (n64_carrots)
                mapping.ty += n64_carrots_y.load();
            if (g.part == Carrots && clock_bounds.Valid()) {
                // Zoom the gap along with the artwork. Use the clock's current
                // settings even when Hud2 draws first after a slider change.
                const float clock_scale = global * LocalScale(Clock);
                auto clock = Mapping(clock_bounds, Anchor::Center, clock_scale, -Bottom());
                clock.tx += X(Clock);
                clock.ty += Y(Clock);
                pivot_x = clock.xx * (clock_bounds.left + clock_bounds.right) * .5f + clock.tx;
                pivot_y = clock.yy * clock_bounds.bottom + clock.ty;
                if (!n64_carrots && OverlapsCountdown(b, mapping, clock)) {
                    countdown_carrot_row = g.roots.front();
                    mapping.ty += carrots_final_hours_y.load();
                }
            }
            if (g.part == Buttons) {
                Bounds positioned;
                for (unsigned j = 0; j < button_faces.size(); ++j) {
                    const auto& face = button_faces[j];
                    if (!face.Valid())
                        continue;
                    const auto slot = StickControls::ItemLayoutIndex(j, 2);
                    positioned.Add(mapping.xx * face.right + mapping.tx + button_x[slot].load(),
                                   mapping.yy * face.top + mapping.ty + button_y[slot].load());
                }
                if (positioned.Valid()) {
                    pivot_x = positioned.right;
                    pivot_y = positioned.top;
                }
            }
            if (g.part == Hearts || g.part == Magic || g.part == Dpad) {
                mapping = upper_mapping(g.part, b);
                for (const auto part : {Hearts, Magic, Dpad}) {
                    const auto& group = upper_bounds[part];
                    if (!group.Valid())
                        continue;
                    const auto pose = upper_mapping(part, group);
                    const auto& corner =
                        part == Hearts && resting_heart.Valid() ? resting_heart : group;
                    pivot_x = pose.xx * corner.left + pose.tx;
                    pivot_y = pose.yy * corner.top + pose.ty;
                    break;
                }
            }
            mapping.tx = zoom * mapping.tx + (1 - zoom) * pivot_x;
            mapping.ty = zoom * mapping.ty + (1 - zoom) * pivot_y;
            mapping.xx *= zoom;
            mapping.yy *= zoom;
            std::vector<U32> seen;
            for (auto n : g.roots) {
                auto placement = mapping;
                if (n == key_row)
                    placement.ty -= rupee_key_spacing.load() * zoom;
                if (placement.xx == 1 && placement.yy == 1 && placement.tx == 0 &&
                    placement.ty == 0)
                    continue;
                if (!helper.Transform(memory, n, writes, seen, placement))
                    return;
            }
        }
        for (auto w : writes)
            memory.Write(w.address, w.after);
        frames.back().insert(frames.back().end(), writes.begin(), writes.end());
        if (hud2 && (magic_one_row_y.load() != 0 || magic_two_row_y.load() != 0))
            OffsetMagicForHeartRows(memory, find("magic_gauge_g"), find("heart10"));
        MoveButtons(memory, nodes, hud);
        if (hud)
            PlaceMinigameCounter(memory, find("minigame_g"), message.id);
        const auto opacity = hud2 ? ResolveHudOpacity(memory, find, message) : HudOpacity{};
        if (hud2) {
            PlaceCounterNumbers(memory, layout, now);
            SpaceHearts(memory, nodes);
            ExpandOutlineQuads(memory, nodes);
            const U32 hearts = find("heart_status");
            if (hearts && opacity.hide_heart_slots) {
                VisibleChildren(memory, hearts, [&](U32 slot) {
                    if (!LayoutNamed(memory, memory.Read(slot + PaneField::ChildLayout).value_or(0),
                                     "Heart"))
                        return;
                    const U32 flags = *memory.Read(slot + PaneField::Flags);
                    frames.back().push_back({slot + PaneField::Flags, flags, flags & ~1u});
                    memory.Write(slot + PaneField::Flags, flags & ~1u);
                });
            } else
                BringBeatingHeartForward(memory, hearts);
        }

        // A scene load can freeze a gameplay notice mid-fade. Follow the screen cover through black.
        const float alpha =
            Opacity() * (message.notice ? NativeStartup::TopVisibility(memory) : 1.f);
        ApplyOpacity(memory, groups, opacity, alpha);
        if (use_n64_clock)
            N64Clock::Publish(message.notice ? N64Clock::View{} : ReadN64Clock(memory, find));
    }

    template <class Memory>
    void End(Memory& memory) {
        if (frames.empty())
            return;
        for (auto i = frames.back().rbegin(); i != frames.back().rend(); ++i)
            memory.Write(i->address, i->before);
        frames.pop_back();
    }
};
}
