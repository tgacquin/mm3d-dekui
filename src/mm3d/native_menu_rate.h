// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/guest_addresses.h"
#include "mm3d/guest_layout.h"
#include "mm3d/interpolation_rate.h"
#include "mm3d/name_keyboard.h"
#include <array>
#include <atomic>
#include <bit>
#include <cstdint>
#include <vector>

namespace MM3D::NativeMenuRate {

using U32 = std::uint32_t;
enum class Scene : U32 {
    Other,
    PressStart,
    FileSelect,
    Items,
    Masks,
    Gear,
    Map,
    WarpMap,
    Notebook,
    ShowPictograph
};
constexpr U32 ShowPictographVtable = 0x63a904;
inline std::atomic<Scene> scene{Scene::Other};
// The renderer can present the title's 30 Hz world through gameplay replay.
// Keep the page identity for Start handling and title artwork in both modes.
inline std::atomic<bool> replay_title{false};
inline auto& target_hz = InterpolationRate::target;

constexpr bool Inventory(Scene page) {
    return page == Scene::Items || page == Scene::Masks;
}

constexpr bool MapPage(Scene page) {
    return page == Scene::Map || page == Scene::WarpMap;
}

constexpr bool QuitPage(Scene page) {
    return Inventory(page) || page == Scene::Gear || page == Scene::Map;
}

constexpr bool PauseLayout(Scene page) {
    return QuitPage(page) || page == Scene::WarpMap;
}

inline bool Active() {
    const Scene page = scene.load(std::memory_order_relaxed);
    return (page == Scene::PressStart && !replay_title.load(std::memory_order_relaxed)) ||
           page == Scene::FileSelect || Inventory(page) ||
           page == Scene::Gear || MapPage(page) || page == Scene::Notebook ||
           page == Scene::ShowPictograph;
}

inline unsigned TargetHz() {
    const auto rate = InterpolationRate::Target();
    const auto page = scene.load(std::memory_order_relaxed);
    return Inventory(page) || page == Scene::Notebook || page == Scene::ShowPictograph
               ? rate
               : std::max(60u, rate);
}

inline unsigned RefreshMultiplier() {
    return Active() ? TargetHz() / 60 : 1;
}

// Current menu from the same manager used for the game's virtual Update/Draw.
// USA Rev 1 menu vtables, guarded by their native update methods below.
template <class Memory>
Scene Current(Memory& memory) {
    const U32 menu = memory.Read32OrNullopt(GuestAddress::CurrentPagePointer).value_or(0);
    if (!menu || (menu & 3))
        return Scene::Other;
    switch (memory.Read32OrNullopt(menu).value_or(0)) {
    case 0x63a330:
        return Scene::PressStart;
    case 0x63a550:
        return Scene::FileSelect;
    case 0x639ec4:
        return Scene::Items;
    case 0x639f74:
        return Scene::Masks;
    case 0x63a270:
        return Scene::Gear;
    case ShowPictographVtable:
        return Scene::ShowPictograph;
    case 0x63a3bc:
        // Event Notes, Schedule, the alarm and the event map use the owner's
        // shared timestep. Check its native update before accelerating the page.
        return memory.Read32OrNullopt(0x63a3dc) == 0x5b475c &&
                       memory.Read32OrNullopt(0x5b4774) == 0xed958a5c
                   ? Scene::Notebook
                   : Scene::Other;
    case 0x639de4: {
        // The Song of Soaring reuses this vtable with a separate update branch.
        const auto flags = memory.Read32OrNullopt(menu + 0x78c);
        if (!flags)
            return Scene::Other;
        switch ((*flags >> 16) & 0xff) {
        case 0:
            return Scene::Map;
        case 1:
            return Scene::WarpMap;
        default:
            return Scene::Other;
        }
    }
    default:
        return Scene::Other;
    }
}

enum Site {
    TitleTransition,
    Deadline,
    Divisor,
    Timestep,
    SwapAccounting,
    SwapLimit,
    ButtonRepeat,
    StartupLayout,
    FileLayout,
    SharedLayout,
    LogoTracks,
    InitialPulse,
    ResetPulse,
    InitialDebounce,
    SkipDebounce,
    TitleScript,
    MenuPad,
    TitleActor,
    TitleSpin,
    AuxiliaryUpdate,
    RepeatThresholds,
    ItemCountdown,
    MaskCountdown,
    EquipEase,
    PreviewReset,
    PreviewTick,
    PreviewAngle,
    PreviewPartAngle,
    PreviewTilt,
    GearLayout,
    GearCloseLayout,
    PollControls,
    MapLayout,
    MapCloseLayout,
    MapMarkerFade,
    MapFadeIn,
    MapFadeOut,
    MapFadeValue,
    MapTouchHold,
    MapOverviewStick,
    MapStickY,
    MapStickX,
    MapDragX,
    MapDragY,
    MapCoastStep,
    MapCoastDecay,
    MapFloorEase,
    MapFloorStart,
    MapFloorTick,
    MapFloorY,
    MapMessageWait,
    MapMessageClose,
    MapMessageByte,
    MapMessageDelay,
    EmbeddedLayoutUpdate,
    EmptyFile,
    FileInput,
    FileNameApplet,
    FileSaveComplete,
    FileBrowse,
    FileDecideSound,
    StartFilePanel,
    StartFileDetail,
    PopupLayout,
    PictographLayout
};

struct Instruction {
    U32 pc, word, next;
};

inline constexpr std::array<Instruction, 65> Sites{{
    {0x186e68, 0xeb009c13, 0xe59d0014}, {0x108f8c, 0xe590001c, 0xe0800001},
    {0x104d3c, 0xe5900000, 0xe3500002}, {0x104d6c, 0xed808a5c, 0xe1a00006},
    {0x124fac, 0xe596300c, 0xe0421001}, {0x124fc0, 0xe59410c8, 0xe1500001},
    {0x126d80, 0xe3a00002, 0xeb076cfc}, {0x5a8474, 0xed9f8a08, 0xe594001c},
    {0x5bb56c, 0xed9f9aae, 0xe898110f}, {0x1072cc, 0xed9f0a06, 0xea016a04},
    {0x39f0ec, 0xe5940220, 0xe5901000}, {0x324694, 0xe1cca0b2, 0xe1cc00b4},
    {0x39f4c4, 0xe3a0101e, 0xe1c4c4b8}, {0x324634, 0xe1cc20b0, 0xe5c3875e},
    {0x39f270, 0xe3a0c014, 0xed880a8b}, {0x174384, 0xe7912100, 0xe1a01004},
    {0x12ebc0, 0xe5940000, 0xe3c00a02}, {0x174da8, 0xe5942140, 0xe1a01007},
    {0x41df18, 0xe1c413b2, 0xe1c40cb2}, {0x104d5c, 0xee000a10, 0xeeb80ac0},
    {0x126d9c, 0xe0013303, 0xe1520003}, {0x59eacc, 0xe2400001, 0xe6bf0070},
    {0x59fd14, 0xe2400001, 0xe6bf0070}, {0x5c1e8c, 0xeddf2a65, 0xeddf0a65},
    {0x111c58, 0xe1c675ba, 0xe5c40159}, {0x1078c0, 0xe2800001, 0xe1c505ba},
    {0x111f64, 0xeeb80ac0, 0xee200a0c}, {0x1120c4, 0xeeb80ac0, 0xee200a0c},
    {0x1121b8, 0xeef80ae0, 0xee200a80}, {0x5a6d04, 0xed9f8a20, 0xe3500000},
    {0x5a6098, 0xed9f8a2d, 0xe3500000}, {0x104d74, 0xeb000936, 0xe5da0000},
    {0x59962c, 0xed9f9a3e, 0xe3500000}, {0x597470, 0xed9f8a4c, 0xe3500000},
    {0x599424, 0xeddf2abb, 0xeddf0abb}, {0x599830, 0xe2800001, 0xe5840750},
    {0x5974f0, 0xe2400001, 0xe3500000}, {0x59420c, 0xeeb80ac0, 0xee200a08},
    {0x594a20, 0xe2800001, 0xe3500008}, {0x594c2c, 0xed9f1af4, 0xec900a02},
    {0x594d98, 0xeddf0a9b, 0xee6a0a20}, {0x594da8, 0xed9f0a98, 0xee2a0a80},
    {0x594bd8, 0xed861a09, 0xed961a08}, {0x594be4, 0xed861a0a, 0xedc60a07},
    {0x594d08, 0xed961a0a, 0xee310a80}, {0x594d4c, 0xed9f0aad, 0xedd60a0a},
    {0x1aeaa4, 0xed9f0ac5, 0xed9f8ac5}, {0x1aec98, 0xe3a0001e, 0xee700ac1},
    {0x1aee24, 0xe2400001, 0xee300a20}, {0x1aee34, 0xedd40a10, 0xee300a20},
    {0x606b30, 0xe2800001, 0xe3500006}, {0x606cb4, 0xe2840b01, 0xed900a00},
    {0x606cdc, 0xe2400001, 0xe5c1035f}, {0x606ce8, 0xe2401001, 0xe3510000},
    {0x17a574, 0xe591c010, 0xe28410e0}, {0x5b8aa8, 0xeeb00a48, 0xe5c485d2},
    {0x5bb8e0, 0xe5940030, 0xe5805200}, {0x5b9010, 0xeb005bfd, 0xe320f000},
    {0x5b81e8, 0xe5940030, 0xe59f1024}, {0x5b897c, 0xe5d405d2, 0xe3500000},
    {0x5b8b8c, 0xeaf11ed4, 0xe3100002}, {0x5b82fc, 0xe5940008, 0xe5941084},
    {0x5b8328, 0xe59404e0, 0xe594159c}, {0x5ffd10, 0xeeb00a69, 0xed8d8a00},
    {0x5c2a30, 0xed9f8a10, 0xe590416c},
}};

inline constexpr U32 MinPC = std::ranges::min(Sites, {}, &Instruction::pc).pc;
inline constexpr U32 MaxPC = std::ranges::max(Sites, {}, &Instruction::pc).pc;
inline constexpr U32 FirstSVC = 0xfffb7f;
constexpr U32 CutsceneTransition = 0x1adebc;
constexpr U32 FileNameHandler = 0x5b8ea4;
constexpr U32 FilePlayEffect = 0x2006e4;
constexpr U32 FileInputResume = 0x5bbb50;

constexpr U32 ThrobberVtable = 0x63cf28, PopupVtable = 0x63ca00;

// Install as a group. A shifted binary must never get the shorter renderer
// deadline while retaining the old animation delta or swap accounting.
template <class Memory>
bool Matches(Memory& memory) {
    for (const auto& site : Sites) {
        if (memory.Read32OrNullopt(site.pc) != site.word ||
            memory.Read32OrNullopt(site.pc + 4) != site.next)
            return false;
    }
    return memory.Read32OrNullopt(ShowPictographVtable + 0x38) == 0x5c2a20 &&
           memory.Read32OrNullopt(0x5c2a78) == 0x3d088889 &&
           memory.Read32OrNullopt(0x5b8324) == 0xe5c475d0 &&
           memory.Read32OrNullopt(0x5b8350) == 0xeeb00a48 &&
           memory.Read32OrNullopt(0x5b8354) == 0xe5940098 &&
           memory.Read32OrNullopt(0x5b8150) == 0xe8bd81f0 &&
           memory.Read32OrNullopt(0x5b6e50) == 0xe92d4ff3 &&
           memory.Read32OrNullopt(0x5b78cc) == 0xe92d4070 &&
           memory.Read32OrNullopt(0x5b8964) == 0xe92d41f0 &&
           memory.Read32OrNullopt(0x5b8e24) == 0xe59405c8 &&
           memory.Read32OrNullopt(0x5b8a58) == 0xeeb00a48 &&
           memory.Read32OrNullopt(0x5b90b4) == 0xebedea8e &&
           memory.Read32OrNullopt(0x5b812c) == 0xeb011d98 &&
           memory.Read32OrNullopt(0x5b8a54) == 0x0a000013 &&
           memory.Read32OrNullopt(0x5b8b80) == 0xe28dd010 &&
           memory.Read32OrNullopt(0x5b8b84) == 0xecbd8b02 &&
           memory.Read32OrNullopt(0x5b8b88) == 0xe8bd41f0 &&
           memory.Read32OrNullopt(0x5b9204) == 0xe3a02001 && // Enable popup opening cue.
           memory.Read32OrNullopt(0x5b920c) == 0xeb011930 &&
           memory.Read32OrNullopt(0x5ff784) == 0x010007a7 &&
           memory.Read32OrNullopt(0x5b8d74) == 0x010007a7 &&
           memory.Read32OrNullopt(FilePlayEffect) == 0xe92d4010 &&
           memory.Read32OrNullopt(FileNameHandler) == 0xe92d47f0 &&
           memory.Read32OrNullopt(0x5b89b4) == 0xea00013a &&
           memory.Read32OrNullopt(0x5b9070) == 0xe59d0150 &&
           memory.Read32OrNullopt(0x5b9110) == 0xe59d115c &&
           memory.Read32OrNullopt(FileInputResume) == 0xe5940020 &&
           memory.Read32OrNullopt(0x108fa8) == 0x6a39f8 &&
           memory.Read32OrNullopt(0x1072ec) == 0x3d088889 &&
           memory.Read32OrNullopt(0x5a849c) == 0x3d088889 &&
           memory.Read32OrNullopt(0x5bb82c) == 0x3d088889 &&
           memory.Read32OrNullopt(ThrobberVtable + 0x10) == 0x161bfc &&
           memory.Read32OrNullopt(PopupVtable + 0x10) == 0x5ffb30 &&
           memory.Read32OrNullopt(0x12eb68) == 0xe5900004 &&
           memory.Read32OrNullopt(0x12eb78) == 0xeb024ccf &&
           memory.Read32OrNullopt(0x1c1fc0) == 0xe593a028 &&
           memory.Read32OrNullopt(0x1c1fd4) == 0xe593302c &&
           memory.Read32OrNullopt(0x104efc) == 0x6a3a14 &&
           memory.Read32OrNullopt(0x63a350) == 0x5a8438 &&
           memory.Read32OrNullopt(0x63a570) == 0x5bb448 &&
           memory.Read32OrNullopt(0x639ee4) == 0x59e864 &&
           memory.Read32OrNullopt(0x639f94) == 0x59fa80 &&
           memory.Read32OrNullopt(0x63a290) == 0x5a6b40 &&
           memory.Read32OrNullopt(0x63a29c) == 0x5a6084 &&
           memory.Read32OrNullopt(0x5a6d8c) == 0x3d088889 &&
           memory.Read32OrNullopt(0x5a6154) == 0x3d088889 &&
           memory.Read32OrNullopt(0x639e04) == 0x59937c &&
           memory.Read32OrNullopt(0x639e10) == 0x0059745c &&
           memory.Read32OrNullopt(0x59972c) == 0x3d088889 &&
           memory.Read32OrNullopt(0x5975a8) == 0x3d088889 &&
           memory.Read32OrNullopt(0x599718) == 0x3e2aaaab &&
           memory.Read32OrNullopt(0x595004) == 0x41200000 &&
           memory.Read32OrNullopt(0x595008) == 0x3f59999a &&
           memory.Read32OrNullopt(0x59500c) == 0xc1000000 &&
           memory.Read32OrNullopt(0x595010) == 0x41000000 &&
           memory.Read32OrNullopt(0x1aedc0) == 0x3e800000 &&
           memory.Read32OrNullopt(0x5c2028) == 0x3e800000 &&
           memory.Read32OrNullopt(0x63bf08) == 0x5ec198 &&
           memory.Read32OrNullopt(0x63bf0c) == 0x22419c &&
           memory.Read32OrNullopt(0x5ec1d8) == 0xec900a02 &&
           memory.Read32OrNullopt(0x5ec1dc) == 0xee300a20 &&
           memory.Read32OrNullopt(0x1f22d0) == 0x3f800000 &&
           memory.Read32OrNullopt(0x3244e0) == 0xe5856224 &&
           memory.Read32OrNullopt(0x39f0fc) == 0xe5940228 &&
           memory.Read32OrNullopt(0x41df10) == 0xe2801e19 &&
           memory.Read32OrNullopt(0x41df14) == 0xe2820e19 &&
           memory.Read32OrNullopt(0x174db4) == 0xe12fff32 &&
           memory.Read32OrNullopt(CutsceneTransition) == 0xe92d4070 &&
           memory.Read32OrNullopt(0x1adf4c) == 0x1ae18c && // Black and white draw-only fade cases.
           memory.Read32OrNullopt(0x1adf50) == 0x1ae1dc &&
           memory.Read32OrNullopt(0x174390) == 0xe12fff32 &&
           memory.Read32OrNullopt(0x1743bc) == 0x6688cc &&
           memory.Read32OrNullopt(0x6688cc) == 0x3c5b8c &&
           memory.Read32OrNullopt(0x3c5b8c) == 0xe12fff1e;
}

// The handheld pad reader asks HID for one 16-byte entry. Its output includes
// the ring index and the tick of the most recent wrap. Recover digital presses
// in the entries between successive menu polls, including taps already up by
// the latest sample. Analogue axes and the native input filters stay in charge.
struct PadHistory {
    U32 ring{}, index{};
    std::uint64_t wrap{};

    template <class Memory>
    U32 Buttons(Memory& memory, U32 source, U32 current, std::uint64_t stamp, U32 held) {
        if (!source || current >= 8) {
            ring = 0;
            return held;
        }
        if (ring == source) {
            unsigned count = 0;
            if (stamp == wrap && current >= index) {
                count = current - index;
            } else if (stamp > wrap) {
                // A long gap can overwrite the complete eight-sample ring.
                const auto previous =
                    std::uint64_t(memory.Read32(source + 12)) << 32 | memory.Read32(source + 8);
                count = previous == wrap && current < index ? 8 + current - index : 8;
            }
            for (unsigned n = 0; n < count; ++n) {
                const auto entry = (current + 8 - n) % 8;
                held |= memory.Read32(source + 0x2c + 16 * entry) & 0xfff;
            }
        }
        ring = source;
        index = current;
        wrap = stamp;
        return held;
    }
};

inline PadHistory pad_history;

// The guest enters the 400-unit rotation branch only while its spin cue is
// active. Remember the actors that took it for the duration of that script tick.
struct TitleRotation {
    U32 game{}, rate{};
    std::uint64_t tick{};
    std::vector<U32> actors;

    bool Current(U32 owner, U32 hz, std::uint64_t frame) const {
        return owner == game && hz == rate && frame * 30 / hz == tick;
    }

    void Observe(U32 owner, U32 hz, std::uint64_t frame, U32 actor) {
        if (!Current(owner, hz, frame)) {
            game = owner;
            rate = hz;
            tick = frame * 30 / hz;
            actors.clear();
        }
        actors.push_back(actor);
    }
};

inline TitleRotation title_rotation;

// Difference of adjacent angle samples keeps the speed exact at fractional
// ratios such as 30 authored frames to 75 menu updates.
inline U32 SpinStep(std::uint64_t frame, unsigned hz) {
    constexpr unsigned units_per_second = 400 * 30;
    return (frame + 1) * units_per_second / hz - frame * units_per_second / hz;
}

// Items and Masks set the renderer's VBlank divisor to 1 on open (0x5c2664)
// and restore it to 2 on exit (0x5c2474). Their per-update animations were
// authored at 60 Hz. The main loop's parity-gated auxiliary tasks run at 30 Hz.
inline constexpr unsigned InventoryAnimationHz = 60;
inline constexpr float MinEquipSpeed = .5f, DefaultEquipSpeed = 2.f, MaxEquipSpeed = 4.f;
inline std::atomic<float> equip_speed{DefaultEquipSpeed};

// Keep native integer timers in their original units. A fractional remainder
// belongs to the counter that produced it and survives changes to the FPS slider.
struct TickPhase {
    unsigned remainder{}, rate{30};

    unsigned Advance(unsigned hz, unsigned ticks_per_second) {
        if (hz != rate) {
            remainder = remainder * hz / rate;
            rate = hz;
        }
        remainder += ticks_per_second;
        const unsigned whole = remainder / rate;
        remainder %= rate;
        return whole;
    }
};

struct GuestCounter {
    TickPhase phase{};
    U32 owner{}, expected{};

    U32 Advance(U32 address, U32 value, unsigned hz, unsigned ticks_per_second, int direction) {
        if (address != owner || value != expected)
            phase = {};
        owner = address;
        const unsigned ticks = phase.Advance(hz, ticks_per_second);
        const U32 result = direction > 0 ? value + ticks : value - std::min(value, ticks);
        expected = std::uint16_t(result);
        return result;
    }

    float Fraction(U32 address, U32 value) const {
        return owner == address && expected == std::uint16_t(value)
                   ? float(phase.remainder) / phase.rate
                   : 0.f;
    }
};

// Keep the map's bounded integer timers in 30 Hz units for native state
// checks while retaining sub-tick progress for drawing and direction changes.
struct MapTimer {
    U32 owner{}, written{};
    double value{};
    float elapsed{};

    U32 Advance(U32 address, U32 current, double step, unsigned limit) {
        if (address != owner || current != written)
            value = current;
        owner = address;
        const double next = std::clamp(value + step, 0., double(limit));
        elapsed = float(std::abs(next - value));
        value = next;
        written = U32(step < 0 ? std::ceil(next - 1e-8) : std::floor(next + 1e-8));
        return written;
    }
};

// Cutscene transitions 14 and 15 enqueue a fullscreen rectangle for one draw.
struct TitleFade {
    U32 game{}, context{}, cue{}, script_frame{}, refresh{}, hz{};
};

inline TitleFade title_fade;
inline MapTimer map_fade, map_floor;
inline GuestCounter map_touch_hold, map_message_wait;
inline TickPhase message_close_phase;
inline U32 message_close_owner{}, message_close_expected{}, message_close_ticks{};
inline TickPhase file_icon_phase;
inline U32 file_icon_delta{};
inline TickPhase auxiliary_phase;
// Start by polling immediately, including on entry from a different page.
inline TickPhase gear_input_phase{59, 60};
inline GuestCounter preview_counter, page_countdown;

template <class Memory, class Registers, class FloatRegisters>
void Execute(unsigned site, Memory& memory, Registers& regs, FloatRegisters& fp,
             bool file_routed = false) {
    if (site == Deadline) {
        const auto next = Current(memory);
        if (scene.exchange(next, std::memory_order_relaxed) != next) {
            NameKeyboard::Reset();
            pad_history = {};
            title_rotation = {};
            title_fade = {};
            file_icon_phase = {};
            file_icon_delta = 0;
            auxiliary_phase = {};
            gear_input_phase = {59, 60};
            preview_counter = {};
            page_countdown = {};
            map_fade = {};
            map_floor = {};
            map_touch_hold = {};
            map_message_wait = {};
            message_close_owner = 0;
        }
    }
    const bool active = Active();
    const unsigned hz = TargetHz();
    const U32 delta = std::bit_cast<U32>(active ? 1.f / hz : 1.f / 30);
    const Scene page = scene.load(std::memory_order_relaxed);
    const bool inventory = Inventory(page);
    const bool gear = page == Scene::Gear;
    const bool map = MapPage(page);
    const bool preview_page = gear || inventory || map;
    const double map_ticks = map ? 30.0 / hz : 1.0;
    const bool title = active && page == Scene::PressStart;
    const float title_ticks = title ? hz / 30.f : 1.f;
    switch (site) {
    case StartFilePanel:
    case StartFileDetail: {
        const bool panel = site == StartFilePanel;
        // Start normally dismisses the file panels and header before fading the sky.
        // Keep their settled tracks. The exit-state store, sky fade, sound and
        // new-scene dispatch still run on the game's original path.
        if (file_routed && page == Scene::FileSelect)
            regs[15] = panel ? 0x5b8324 : 0x5b8350;
        else
            regs[0] = memory.Read32(regs[4] + (panel ? 0x08 : 0x4e0));
        break;
    }
    case EmptyFile:
        // Only the empty-stone branch can request the software keyboard.
        fp[0] = fp[16];
        if (page == Scene::FileSelect &&
            NameKeyboard::Open(regs[4], memory.Read32(regs[4] + 0x5c8))) {
            // Rejoin the native file confirmation sound tail after its slot-state writes.
            regs[0] = memory.Read32(0x5b8d74); // FSEL_DECIDE_L
            regs[15] = 0x5b8b80;
        }
        break;
    case FileInput: {
        regs[0] = memory.Read32(regs[4] + 0x30);
        if (page != Scene::FileSelect)
            break;
        if (const auto input = NameKeyboard::Update(regs[4], memory, regs[5], hz)) {
            memory.Write32(regs[0] + 0x200, regs[5]);
            regs[15] = FileInputResume; // Keep native layout updates, suppress browsing and touch.
            using NameKeyboard::Action;
            if (input->cue != NameKeyboard::Cue::Silent) {
                regs[0] = static_cast<U32>(input->cue);
                regs[14] = regs[15];
                regs[15] = FilePlayEffect;
            } else if (input->action != Action::None) {
                const U32 popup = regs[0];
                regs[0] = regs[4];
                regs[1] = regs[7];
                regs[14] = regs[15];
                switch (input->action) {
                case Action::SubmitName:
                    regs[15] = FileNameHandler;
                    break;
                case Action::ClosePopup:
                    regs[0] = popup;
                    regs[15] = 0x5ff794;
                    break;
                case Action::ShowHeader:
                    regs[0] = memory.Read32(regs[4] + 0x2c);
                    regs[1] = 13;
                    regs[15] = 0x133af4;
                    break;
                case Action::FocusSlot:
                    regs[1] = input->slot;
                    regs[15] = 0x5b78cc;
                    break;
                case Action::RefreshSelection:
                case Action::SelectFile:
                    regs[15] = 0x5b8964;
                    break;
                case Action::None:
                    break;
                }
            }
        }
        break;
    }
    case FileSaveComplete:
        regs[0] = memory.Read32(regs[4] + 0x30);
        if (NameKeyboard::SaveCompleted(regs[4], memory)) {
            // The native worker reported completion. Refresh all three stones
            // from the saved data, then return through the worker's own epilogue.
            regs[0] = regs[4];
            regs[1] = regs[6];
            regs[14] = 0x5b8150;
            regs[15] = 0x5b6e50;
        }
        break;
    case FileBrowse: {
        regs[0] = (memory.Read32(regs[4] + 0x5d0) >> 16) & 255;
        const auto action = NameKeyboard::SelectionAction(regs[4], memory.Read32(regs[4] + 0x5c8));
        if (action == NameKeyboard::Action::RefreshSelection) {
            fp[16] = 0;
            regs[6] = regs[4] + 0x5d8;
            regs[15] = 0x5b8e24;
        } else if (action == NameKeyboard::Action::SelectFile) {
            fp[16] = 0;
            regs[7] = 0;
            regs[8] = 1;
            regs[15] = 0x5b8a58;
        }
        break;
    }
    case FileDecideSound:
        // The native browse epilogue has restored LR. Only our automatic
        // detail entrance returns directly to the layout-update tail.
        regs[15] = (regs[14] == FileInputResume && page == Scene::FileSelect &&
                    NameKeyboard::Snapshot().entering_detail)
                       ? regs[14]
                       : FilePlayEffect;
        break;
    case FileNameApplet:
        regs[14] = Sites[FileNameApplet].pc + 4;
        if (NameKeyboard::FinishApplet(memory, regs))
            regs[0] = 1;
        else
            regs[15] = 0x5d000c; // Original BL for native name entry.
        break;
    case Deadline:
        regs[0] = active ? 1 : memory.Read32(regs[0] + 0x1c);
        break;
    case Divisor:
        regs[0] = active ? 1 : memory.Read32(regs[0]);
        break;
    case Timestep:
        // The guest computed divisor / 60. A 120 Hz virtual refresh needs
        // a half-VBlank step, which the integer divisor cannot represent.
        if (active)
            fp[16] = delta;
        memory.Write32(regs[0] + 0x170, fp[16]);
        break;
    case SwapAccounting:
        regs[3] = active ? 1 : memory.Read32(regs[6] + 0xc);
        break;
    case SwapLimit:
        regs[1] = active ? 8 : memory.Read32(regs[4] + 0xc8);
        break;
    case PictographLayout:
        // The presenter calls this same layout update while browsing and closing.
        fp[16] = page == Scene::ShowPictograph ? delta : std::bit_cast<U32>(1.f / 30);
        break;
    case GearLayout:
    case GearCloseLayout:
        // All five layouts use the same s16 delta during browsing and closing.
        fp[16] = gear ? delta : std::bit_cast<U32>(1.f / 30);
        break;
    case MapLayout:
    case MapCloseLayout:
        // Map Update passes s18 to the header, map panels and HUD. Close uses s16.
        fp[site == MapLayout ? 18 : 16] = map ? delta : std::bit_cast<U32>(1.f / 30);
        break;
    case MapMarkerFade:
        fp[5] = std::bit_cast<U32>(float(map_ticks / 6));
        break;
    case MapFadeIn:
    case MapFadeOut: {
        const int direction = site == MapFadeIn ? 1 : -1;
        regs[0] = map ? map_fade.Advance(regs[4], regs[0], direction * map_ticks, 5)
                      : regs[0] + direction;
        break;
    }
    case MapFadeValue: {
        const float native = float(std::bit_cast<std::int32_t>(fp[0]));
        fp[0] = std::bit_cast<U32>(map && map_fade.owner == regs[4] && map_fade.written == fp[0]
                                       ? float(map_fade.value)
                                       : native);
        break;
    }
    case MapTouchHold:
        regs[0] = map ? map_touch_hold.Advance(regs[4], regs[0], hz, 30, 1) : regs[0] + 1;
        break;
    case MapOverviewStick:
        fp[2] = std::bit_cast<U32>(float(10 * map_ticks));
        break;
    case MapStickX:
        fp[0] = std::bit_cast<U32>(float(8 * map_ticks));
        break;
    case MapStickY:
        fp[1] = std::bit_cast<U32>(float(-8 * map_ticks));
        break;
    case MapDragX:
    case MapDragY:
        // Touch positions are absolute. Store only the release velocity in
        // native distance-per-tick units, independent of the sampling rate.
        memory.Write32(regs[6] + (site == MapDragX ? 0x24 : 0x28),
                       map ? std::bit_cast<U32>(float(std::bit_cast<float>(fp[2]) / map_ticks))
                           : fp[2]);
        break;
    case MapCoastStep: {
        fp[2] = memory.Read32(regs[6] + 0x28);
        if (!map)
            break;
        // Integrate the original geometric series over a fraction of a tick.
        const float distance = float((1 - std::pow(.85, map_ticks)) / (1 - .85));
        for (unsigned reg : {0u, 2u})
            fp[reg] = std::bit_cast<U32>(std::bit_cast<float>(fp[reg]) * distance);
        break;
    }
    case MapCoastDecay:
        fp[0] = std::bit_cast<U32>(float(std::pow(.85, map_ticks)));
        break;
    case MapFloorEase:
        fp[0] = std::bit_cast<U32>(float(1 - std::pow(.75, map_ticks)));
        break;
    case MapFloorStart:
        map_floor = {};
        regs[0] = 30;
        break;
    case MapFloorTick:
        if (map) {
            regs[0] = map_floor.Advance(regs[4], regs[0], -map_ticks, 30);
            fp[1] = std::bit_cast<U32>(std::bit_cast<float>(fp[1]) * map_floor.elapsed);
        } else
            --regs[0];
        break;
    case MapFloorY:
        fp[1] = memory.Read32(regs[4] + 0x40);
        if (map)
            fp[1] = std::bit_cast<U32>(std::bit_cast<float>(fp[1]) * map_floor.elapsed);
        break;
    case MapMessageWait:
        // MessageWindow's start delay uses whole ticks before its elapsed-time
        // layout and text reveal controller take over.
        regs[0] = map ? map_message_wait.Advance(regs[4], regs[0], hz, 30, 1) : regs[0] + 1;
        break;
    case MapMessageClose:
        regs[0] = regs[4] + 0x400;
        if (map) {
            const U32 remaining = memory.Read32(regs[4] + 0x440);
            if (message_close_owner != regs[4] || message_close_expected != remaining)
                message_close_phase = {};
            message_close_owner = regs[4];
            message_close_ticks = message_close_phase.Advance(hz, 30);
            message_close_expected = remaining - message_close_ticks;
        }
        break;
    case MapMessageByte:
        regs[0] -= map ? message_close_ticks : 1;
        break;
    case MapMessageDelay:
        regs[1] = regs[0] - (map ? message_close_ticks : 1);
        break;
    case PollControls: {
        // The original BL samples buttons, stick and touch into the game state.
        // Below 60 FPS Gear can draw extra poses between native input polls.
        regs[14] = Sites[PollControls].pc + 4;
        regs[15] = 0x107254;
        if (!gear)
            break;
        const unsigned input_hz = InterpolationRate::Target();
        if (input_hz >= hz || gear_input_phase.Advance(hz, input_hz))
            break;
        const U32 game = regs[0];
        // Preserve held input and coordinates. Press, release and repeat are
        // one-poll events and must not be processed twice by the menu.
        for (U32 offset : {0x34u, 0x38u, 0x8cu})
            memory.Write32(game + offset, 0);
        for (U32 offset : {0x1eu, 0x20u, 0x26u})
            memory.Write16(game + offset, 0);
        regs[15] = regs[14];
        break;
    }
    case ButtonRepeat:
        regs[0] = active ? (hz + 15) / 30 : 2;
        if (active)
            regs[1] = 1;
        break;
    case AuxiliaryUpdate:
        // The native main loop polls input and runs the page every frame.
        // r8 separately gates the original 30 Hz auxiliary update group.
        fp[0] = regs[0];
        if (preview_page || page == Scene::Notebook || page == Scene::ShowPictograph)
            regs[8] = auxiliary_phase.Advance(hz, 30);
        break;
    case RepeatThresholds:
        regs[3] = regs[1] & (regs[3] << 6);
        if (preview_page || page == Scene::Notebook) {
            // Hold delay and repeat interval are 1/3 s and 1/15 s on both
            // native clocks. The counters advance by 32 per input poll.
            const unsigned input_hz = gear ? InterpolationRate::Target() : hz;
            regs[3] = (320 * input_hz + 15) / 30;
            regs[0] = (64 * input_hz + 15) / 30;
        }
        break;
    case ItemCountdown:
    case MaskCountdown:
        regs[0] = inventory ? page_countdown.Advance(regs[4], regs[0], hz, InventoryAnimationHz, -1)
                            : regs[0] - 1;
        break;
    case EquipEase:
        fp[5] = std::bit_cast<U32>(
            inventory ? 1.f - std::pow(.75f, InventoryAnimationHz *
                                                 equip_speed.load(std::memory_order_relaxed) / hz)
                      : .25f);
        break;
    case PreviewReset:
        memory.Write16(regs[6] + 0x5a, regs[7]);
        preview_counter = {};
        break;
    case PreviewTick:
        // Gear and Map share the preview renderer and advanced its angle
        // once per 30 Hz update. Preserve each page's rotation period.
        regs[0] = preview_page ? preview_counter.Advance(regs[5], regs[0], hz,
                                                         inventory ? InventoryAnimationHz : 30u, 1)
                               : regs[0] + 1;
        break;
    case PreviewAngle:
    case PreviewPartAngle:
    case PreviewTilt: {
        const unsigned reg = site == PreviewTilt ? 1 : 0;
        const U32 angle = fp[reg];
        const float fraction = preview_page ? preview_counter.Fraction(regs[7], angle) : 0.f;
        fp[reg] = std::bit_cast<U32>(float(std::bit_cast<std::int32_t>(angle)) + fraction);
        break;
    }
    case StartupLayout:
        fp[16] = delta;
        break;
    case FileLayout:
        fp[18] = delta;
        if (page == Scene::FileSelect) {
            file_icon_delta = std::bit_cast<U32>(file_icon_phase.Advance(hz, 30) / 30.f);
        }
        break;
    case PopupLayout: {
        fp[0] = fp[19];
        // States 1..3 wait for the panel entrance track. State 4 enables
        // its text and choices. Closing and idle tracks use the original delta.
        if (page == Scene::FileSelect && memory.Read32OrNullopt(regs[4]) == PopupVtable) {
            const U32 phase = (memory.Read32OrNullopt(regs[4] + 0x174).value_or(0) >> 8) & 255;
            if (phase >= 1 && phase <= 3)
                fp[0] = std::bit_cast<U32>(2.f * std::bit_cast<float>(fp[19]));
        }
        break;
    }
    case EmbeddedLayoutUpdate: {
        // PopupWindow.activity_indicator embeds Throbber. Its UV tracks select
        // tiles on a sprite sheet. Fractional frames sample across tile edges.
        regs[12] = memory.Read32(regs[1] + 0x10);
        if (page == Scene::FileSelect && regs[1] == ThrobberVtable && fp[0] != 0) {
            const U32 parent = memory.Read32(regs[4] + 4);
            if (parent && memory.Read32OrNullopt(parent) == PopupVtable)
                fp[0] = file_icon_delta;
        }
        break;
    }
    case SharedLayout:
        fp[0] = delta;
        break;
    case LogoTracks: {
        // These three title-owned material controllers start at one animation
        // frame per draw. Play/pause and looping use separate controller flags.
        // The model advances the middle track when it processes its draw queue.
        regs[0] = memory.Read32(regs[4] + 0x220);
        for (U32 offset : {0x220u, 0x224u, 0x228u}) {
            const U32 track = memory.Read32(regs[4] + offset);
            if (track && memory.Read32OrNullopt(track) == 0x63bf00)
                memory.Write32(track + 0x14, std::bit_cast<U32>(1.f / title_ticks));
        }
        break;
    }
    case InitialPulse:
        memory.Write16(regs[12] + 2, regs[10] * title_ticks);
        break;
    case ResetPulse:
        regs[1] = 30 * title_ticks;
        break;
    case InitialDebounce:
        memory.Write16(regs[12], regs[2] * title_ticks);
        break;
    case SkipDebounce:
        regs[12] = 20 * title_ticks;
        break;
    case MenuPad: {
        regs[0] = memory.Read32(regs[4]);
        if (active || page == Scene::PressStart) {
            const U32 ring = memory.Read32(memory.Read32(regs[5]) + 4);
            const U32 index = memory.Read32(regs[13] + 12);
            const auto stamp =
                std::uint64_t(memory.Read32(regs[13] + 20)) << 32 | memory.Read32(regs[13] + 16);
            regs[0] = pad_history.Buttons(memory, ring, index, stamp, regs[0]);
        }
        break;
    }
    case TitleActor: {
        const U32 actor = regs[4];
        regs[2] = memory.Read32(actor + ActorField::Update);
        // The logo and its input handler update every menu frame. Other actors
        // run their scripts and skeletal animation on the authored clock.
        if (!title || regs[2] == 0x39f14c)
            break;
        const auto frame = std::uint64_t(memory.Read32(regs[7] + 0x138));
        if (frame * 30 % hz < 30)
            break;
        if (regs[2] == 0x41d9d0 && title_rotation.Current(regs[7], hz, frame) &&
            std::ranges::find(title_rotation.actors, actor) != title_rotation.actors.end()) {
            const U32 step = SpinStep(frame, hz);
            for (U32 offset : {0x32u, 0xc2u})
                memory.Write16(actor + offset, memory.Read16(actor + offset) + step);
        }
        regs[2] = 0x3c5b8c; // guest BX LR
        break;
    }
    case TitleSpin:
        if (title) {
            const auto frame = std::uint64_t(memory.Read32(regs[5] + 0x138));
            title_rotation.Observe(regs[5], hz, frame, regs[4]);
            const U32 correction = 400 - SpinStep(frame, hz);
            regs[1] -= correction;
            regs[0] -= correction; // the next guest instruction stores the model angle
        }
        memory.Write16(regs[4] + 0x32, regs[1]);
        break;
    case TitleTransition: {
        if (title) {
            const U32 kind = memory.Read16(regs[2]);
            if (kind == 14 || kind == 15) {
                const U32 current = memory.Read16(regs[1] + 0x20);
                if (current >= memory.Read16(regs[2] + 2) && current <= memory.Read16(regs[2] + 4))
                    title_fade = {
                        regs[0], regs[1], regs[2], current, memory.Read32(regs[0] + 0x138), hz};
            }
        }

        // Original BL from the cutscene command loop.
        regs[14] = Sites[TitleTransition].pc + 4;
        regs[15] = CutsceneTransition;
        break;
    }
    case TitleScript: {
        // The attract script counts whole 30 Hz frames and fires one-shot
        // sound, camera and scene cues. On intermediate updates select its
        // native idle handler. The title actor and menu still receive input.
        const auto frame = std::uint64_t(memory.Read32(regs[6] + 0x138));
        const bool tick = !title || (frame * 30 % hz) < 30;
        if (tick) {
            title_fade = {};
        } else if ((regs[0] == 2 || regs[0] == 4) && title_fade.cue && title_fade.game == regs[6] &&
                   title_fade.context == regs[4] && title_fade.hz == hz &&
                   frame > title_fade.refresh &&
                   frame * 30 / hz == std::uint64_t(title_fade.refresh) * 30 / hz &&
                   memory.Read16(regs[4] + 0x20) == title_fade.script_frame) {
            // Call only the active transition with the frozen script time. Its
            // native renderer queues both screen effects again for this refresh.
            regs[0] = regs[6];
            regs[1] = regs[4];
            regs[2] = title_fade.cue;
            regs[14] = 0x174394;
            regs[15] = CutsceneTransition;
            break;
        }
        regs[2] = memory.Read32(regs[1] + (tick ? 4 * regs[0] : 0));
        break;
    }
    }
}
} // namespace MM3D::NativeMenuRate
