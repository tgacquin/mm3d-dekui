// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/native_inventory.h"
#include "mm3d/classic_saving.h"
#include "mm3d/pause_quit.h"
#include "mm3d/counter_font.h"
#include "mm3d/ui_layout.h"

namespace MM3D::NativeStartup {

using namespace NativeInventory;

struct Options {
    GearMenu::Pose logo{0, 0, 1}, copyright{0, 0, 1}, press_start{0, 0, 1}, loading_icon{0, 0, 1};
    int press_glow_percent = 100;
    std::array<float, 3> press_color{1, 1, 1};
};

inline GearMenu::AtomicPose logo, copyright, press_start, loading_icon;
inline std::array<std::atomic<float>, 3> press_color{1.f, 1.f, 1.f};
inline std::atomic<unsigned> status{0}, press_status{0};

inline void Apply(const Options& o) {
    CounterFont::press_glow_percent.store(o.press_glow_percent, std::memory_order_relaxed);
    press_start.x = o.press_start.x;
    press_start.y = o.press_start.y;
    press_start.scale = o.press_start.scale;
    for (unsigned i = 0; i < 3; ++i)
        press_color[i] = o.press_color[i];
    loading_icon.x = o.loading_icon.x;
    loading_icon.y = o.loading_icon.y;
    loading_icon.scale = o.loading_icon.scale;
    logo.x = o.logo.x;
    logo.y = o.logo.y;
    logo.scale = o.logo.scale;
    copyright.x = o.copyright.x;
    copyright.y = o.copyright.y;
    copyright.scale = o.copyright.scale;
}

// Restoration + HD HUD v110: native skeleton model-view matrix builder.
// Original 0x5edc08. Each output is freshly rebuilt from unmodified world matrices.
constexpr U32 EnterPC = 0x5eda9c, MatrixPC = 0x5edad8, FirstSVC = 0xffffd0;

inline U32 Instruction(U32 pc, U32 word) {
    if (pc == EnterPC && word == 0xe1a05000)
        return 0xef000000 | FirstSVC;
    if (pc == MatrixPC && word == 0xe595000c)
        return 0xef000000 | (FirstSVC + 1);
    return word;
}

template <class Memory>
bool CodeMatches(Memory& memory) {
    constexpr std::array<U32, 23> words{0xe92d4070, 0xe1a05000, 0xe590000c, 0xe1a06001, 0xe3a04000,
                                        0xe5900000, 0xe5900008, 0xe3500000, 0xda00000c, 0xe5950024,
                                        0xe595101c, 0xe0842084, 0xe0800202, 0xe0812202, 0xe1a01006,
                                        0xebf0b75d, 0xe595000c, 0xe2844001, 0xe5900000, 0xe5900008,
                                        0xe1500004, 0xcafffff2, 0xe8bd8070};
    for (unsigned i = 0; i < words.size(); ++i)
        if (memory.Read(0x5eda98 + 4 * i) != std::optional<U32>(words[i]))
            return false;
    return true;
}

// zelda2_mag.gar / Model/title_logo.cmb: bone1 is copy_nintendo_G,
// bones3..12 drive the eleven logo meshes, including animated effects.
// Verify the complete skeleton identity, not a texture address or menu name.
constexpr std::array<U32, 13> BoneHashes{0x6dcd9dbe, 0x6203468c, 0x1a81d08f, 0x976c7263, 0x976c7200,
                                         0x976c75f8, 0x976c751e, 0x976c4f30, 0x0eb7295e, 0xc7a02135,
                                         0x0ec2fe30, 0x4d3f46ff, 0x68702d0a};
constexpr std::array<unsigned, 13> Parents{65535, 0, 0, 2, 2, 2, 2, 2, 0, 0, 0, 0, 0};

struct Hook {
    U32 skeleton = 0, matrices = 0;
    std::array<GearMenu::Pose, 2> poses{};
    float anchor_x = 0, anchor_y = 0;

    template <class Memory>
    void Enter(Memory& memory, U32 candidate) {
        skeleton = matrices = 0;
        if (!Pointer(candidate, 0x28))
            return;
        auto wrapper = memory.Read(candidate + 0xc), out = memory.Read(candidate + 0x24);
        if (!wrapper || !out || !Pointer(*wrapper, 4) || !Pointer(*out, 13 * 48))
            return;
        auto data = memory.Read(*wrapper);
        if (!data || !Pointer(*data, 0x24c) ||
            memory.Read(*data) != std::optional<U32>(0x206c6b73) ||
            memory.Read(*data + 4) != std::optional<U32>(0x24c) ||
            memory.Read(*data + 8) != std::optional<U32>(13))
            return;
        for (unsigned i = 0; i < 13; ++i) {
            const U32 bone = *data + 16 + 44 * i;
            if (memory.Read(bone) != std::optional<U32>(i | (Parents[i] << 16)) ||
                memory.Read(bone + 40) != std::optional<U32>(BoneHashes[i]))
                return;
        }
        poses = {GearMenu::Pose{logo.x.load(), logo.y.load(), logo.scale.load()},
                 GearMenu::Pose{copyright.x.load(), copyright.y.load(), copyright.scale.load()}};
        for (const auto& p : poses)
            if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.scale) ||
                p.scale <= 0)
                return;
        skeleton = candidate;
        matrices = *out;
        status = 1;
    }

    template <class Memory>
    void Matrix(Memory& memory, U32 candidate, U32 index) {
        if (!skeleton || candidate != skeleton || index >= 13)
            return;
        const U32 at = matrices + 48 * index;
        std::array<float, 8> v{};
        for (unsigned i = 0; i < v.size(); ++i) {
            auto word = memory.Read(at + 4 * i);
            if (!word)
                return;
            v[i] = std::bit_cast<float>(*word);
            if (!std::isfinite(v[i]))
                return;
        }

        // This verified title-logo skeleton is being submitted by the guest.
        // A queued MenuStartup alone can exist while the destination is loading.
        if (index == 3) {
            PauseQuit::prompt.DestinationAudioReady();
            if (ClassicSaving::exit_fade.load() == ClassicSaving::ExitFade::In)
                ClassicSaving::exit_title_ready = true;
        }
        if (index == 0) {
            anchor_x = v[3];
            anchor_y = v[7];
            return;
        }
        const auto& p = poses[index == 1 ? 1 : 0];
        if (p.x == 0 && p.y == 0 && p.scale == 1)
            return;
        // Screen-plane scale retains the model's depth and native layer ordering.
        // Logo branches share the root pivot; copyright uses its own origin.
        const float ax = index == 1 ? v[3] : anchor_x, ay = index == 1 ? v[7] : anchor_y;
        for (unsigned row = 0; row < 2; ++row)
            for (unsigned col = 0; col < 3; ++col)
                v[row * 4 + col] *= p.scale;
        v[3] = ax + (v[3] - ax) * p.scale + p.x * .1f;
        v[7] = ay + (v[7] - ay) * p.scale - p.y * .1f;
        for (unsigned i = 0; i < v.size(); ++i)
            memory.Write(at + 4 * i, std::bit_cast<U32>(v[i]));
        status = 2;
    }
};

// Native full-screen color quads are built by original0x1799e4 (patched0x179b40).
// Queue7 draws after bottom UI. Read only this frame's queued pool entries;
// allocated-but-unused quads retain stale colors and must never drive a fade.
constexpr U32 FadeManager = 0x71b000;
constexpr std::array<std::pair<U32, U32>, 7> FadeGuards{{{0x175c30, FadeManager},
                                                         {0x179b40, 0xe92d47f0},
                                                         {0x179bf0, 0xecc00a02},
                                                         {0x179bfc, 0xe5841160},
                                                         {0x179c04, 0xe5841164},
                                                         {0x179c0c, 0xe5841168},
                                                         {0x179c14, 0xe584116c}}};

template <class Memory>
bool FadeCodeMatches(Memory& memory) {
    for (auto [at, word] : FadeGuards)
        if (memory.Read(at) != std::optional<U32>(word))
            return false;
    return true;
}

enum class CoverColors { Black, BlackOrWhite };

template <class Memory>
float CoverVisibility(Memory& memory, unsigned first_queue, unsigned last_queue, float width,
                      CoverColors colors) {
    if (!FadeCodeMatches(memory))
        return 1.f;
    const auto used = memory.Read(FadeManager + 8);
    if (!used || *used > 48 || !*used)
        return 1.f;
    std::array<U32, 48> pool;
    for (unsigned i = 0; i < *used; ++i) {
        auto quad = memory.Read(FadeManager + 0x338 + 4 * i);
        if (!quad)
            return 1.f;
        pool[i] = *quad;
    }

    float visibility = 1.f;
    // Native 0x179c3c indexes the count by queue and the object list by queue*0x600.
    for (unsigned q = first_queue; q <= last_queue; ++q) {
        auto count = memory.Read(FadeManager + 0x14 + 4 * q);
        if (!count || *count > 0x180)
            return 1.f;
        for (unsigned i = 0; i < *count; ++i) {
            auto entry = memory.Read(FadeManager + 0x578 + 0x600 * q + 4 * i);
            if (!entry)
                return 1.f;
            if (std::find(pool.begin(), pool.begin() + *used, *entry) == pool.begin() + *used ||
                !Pointer(*entry, 0x170))
                continue;
            if (memory.Read(*entry + 0xc) != std::bit_cast<U32>(width) ||
                memory.Read(*entry + 0x10) != std::bit_cast<U32>(240.f))
                continue;
            const auto red = memory.Read(*entry + 0x160);
            if (!red || (*red != 0u &&
                         !(colors == CoverColors::BlackOrWhite && *red == std::bit_cast<U32>(1.f))))
                continue;
            if (memory.Read(*entry + 0x164) != red || memory.Read(*entry + 0x168) != red)
                continue;
            const float alpha = std::bit_cast<float>(memory.Read(*entry + 0x16c).value_or(~0u));
            if (!std::isfinite(alpha) || alpha < 0 || alpha > 1)
                return 1.f;
            visibility *= 1.f - alpha;
        }
    }
    return visibility;
}

template <class Memory>
float BottomVisibility(Memory& memory) {
    return CoverVisibility(memory, 7, 7, 320.f, CoverColors::Black);
}

// 0x179af4 chooses a 400x240 cover for the six upper-screen queues.
template <class Memory>
float TopVisibility(Memory& memory, CoverColors colors = CoverColors::Black) {
    return CoverVisibility(memory, 0, 5, 400.f, colors);
}

// Joker.gar / Throbber.mfl has root > all > activity_pane (32x32).
// Apply a reversible screen-space affine during its native layout emission.
struct LoadingIconHook {
    NativeInventory::Hook helper;
    using Write = NativeInventory::Hook::Write;
    std::vector<std::vector<Write>> frames;

    template <class Memory>
    void Begin(Memory& memory, U32 layout) {
        frames.emplace_back();
        if (!LayoutNamed(memory, layout, "Throbber"))
            return;
        const GearMenu::Pose p{loading_icon.x.load(), loading_icon.y.load(),
                               loading_icon.scale.load()};
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.scale) || p.scale <= 0)
            return;
        const U32 root = layout + PaneField::RootOffset;
        auto xb = memory.Read(root + PaneField::TranslateX),
             yb = memory.Read(root + PaneField::TranslateY);
        if (!xb || !yb)
            return;
        const float ax = std::bit_cast<float>(*xb), ay = std::bit_cast<float>(*yb);
        if (!std::isfinite(ax) || !std::isfinite(ay))
            return;
        std::vector<Write> writes;
        std::vector<U32> seen;
        if (!helper.Transform(
                memory, root, writes, seen,
                {p.scale, 0, 0, p.scale, ax * (1.f - p.scale) + p.x, ay * (1.f - p.scale) + p.y}))
            return;
        for (const auto& w : writes)
            memory.Write(w.address, w.after);
        frames.back() = std::move(writes);
    }

    template <class Memory>
    void End(Memory& memory) {
        if (frames.empty())
            return;
        for (const auto& w : frames.back())
            memory.Write(w.address, w.before);
        frames.pop_back();
    }
};

// MenuStartup.mfl: both Press Start branches share native anchor (160,128).
// Copy its queue entry to top pass 3, retaining HOME and native input below.
struct PressHook {
    NativeInventory::Hook helper;
    U32 panel = 0, pass = ~0u;
    bool active = false;
    GearMenu::Pose frame{0, 0, 1};
    float visibility = 1.f;
    std::array<float, 3> tint{1, 1, 1};
    using Write = NativeInventory::Hook::Write;
    std::vector<std::vector<Write>> frames;

    template <class Memory>
    bool Prepare(Memory& memory, U32 layout, U32 screen, std::vector<Write>& writes) {
        if (!LayoutNamed(memory, layout, "MenuStartup") || (screen != 3 && screen != 5))
            return false;
        auto list = memory.Read(layout + PaneField::RootOffset + PaneField::Children),
             count = memory.Read(layout + PaneField::RootOffset + PaneField::ChildCount);
        if (!list || !Pointer(*list) || count != std::optional<U32>(1))
            return false;
        auto all = memory.Read(*list);
        if (!all || !Named(memory, *all, "all"))
            return false;
        list = memory.Read(*all + PaneField::Children);
        count = memory.Read(*all + PaneField::ChildCount);
        if (!list || !Pointer(*list, 12) || count != std::optional<U32>(3))
            return false;
        constexpr std::array<const char*, 3> names{"logo_press_start_fx_g", "logo_press_start_g",
                                                   "home_menu_text_g"};
        // MenuStartup may already be queued while the classic owl handoff is
        // still black/fading. Do not reveal either Press Start branch through
        // that cover. Native input and HOME remain available below.
        const bool owl_transition =
            ClassicSaving::exit_fade.load() != ClassicSaving::ExitFade::Idle;
        unsigned found = 0;
        std::vector<U32> seen;
        for (unsigned i = 0; i < 3; ++i) {
            auto child = memory.Read(*list + 4 * i);
            if (!child)
                return false;
            int role = -1;
            for (unsigned j = 0; j < 3; ++j)
                if (Named(memory, *child, names[j]))
                    role = j;
            if (role < 0 || (found & (1u << role)))
                return false;
            found |= 1u << role;
            if ((role < 2) != (screen == 3) || (role < 2 && owl_transition)) {
                auto flags = memory.Read(*child + PaneField::Flags);
                if (!flags || !helper.Stage(memory, writes, *child + PaneField::Flags,
                                            *flags & ~PaneField::Visible))
                    return false;
            } else if (screen == 3 && !helper.Transform(memory, *child, writes, seen,
                                                        {frame.scale, 0, 0, frame.scale,
                                                         200 + frame.x - 160 * frame.scale,
                                                         190 + frame.y - 128 * frame.scale}))
                return false;
        }
        if (screen == 3 && (visibility != 1.f || tint != std::array{1.f, 1.f, 1.f}))
            for (auto node : seen) {
                for (U32 offset :
                     {PaneField::Red, PaneField::Green, PaneField::Blue, PaneField::Alpha}) {
                    auto bits = memory.Read(node + offset);
                    if (!bits)
                        return false;
                    const float alpha = std::bit_cast<float>(*bits);
                    if (!std::isfinite(alpha) || alpha < 0 || alpha > 1)
                        return false;
                    if (!helper.Stage(memory, writes, node + offset,
                                      std::bit_cast<U32>(
                                          alpha * visibility *
                                                         (offset == PaneField::Alpha
                                                              ? 1.f
                                                              : tint[(offset - PaneField::Red) / 4]))))
                        return false;
                }
            }
        return found == 7;
    }

    template <class Memory>
    void Pass(Memory& memory, U32 manager, U32 screen) {
        pass = screen;
        if (screen != 5)
            return;
        active = false;
        panel = 0;
        press_status = 0;
        for (unsigned i = 0; i < 3; ++i)
            tint[i] = press_color[i].load();
        frame = {press_start.x.load(), press_start.y.load(), press_start.scale.load()};
        if (!std::isfinite(frame.x) || !std::isfinite(frame.y) || !std::isfinite(frame.scale) ||
            frame.scale <= 0 || !Pointer(manager, 32))
            return;
        auto bottom = memory.Read(manager + 28), top = memory.Read(manager + 20);
        NativeInventory::Hook::Buckets from, to;
        if (!bottom || !top || *bottom == *top || !helper.ReadQueue(memory, *bottom, from) ||
            !helper.ReadQueue(memory, *top, to))
            return;
        unsigned priority = 0;
        for (unsigned i = 0; i < 16; ++i)
            for (auto entry : from[i])
                if (LayoutNamed(memory, entry, "MenuStartup")) {
                    if (panel)
                        return;
                    panel = entry;
                    priority = i;
                }
        if (!panel || to[priority].size() >= 32)
            return;
        for (const auto& bucket : to)
            if (std::find(bucket.begin(), bucket.end(), panel) != bucket.end())
                return;
        visibility = BottomVisibility(memory);
        std::vector<Write> preview;
        if (!Prepare(memory, panel, 3, preview) || !Prepare(memory, panel, 5, preview))
            return;
        const U32 at =
            *top + DrawQueue::Entries + priority * DrawQueue::Stride + U32(to[priority].size()) * 4;
        auto total = memory.Read(*top + DrawQueue::Total);
        if (!total || !memory.Read(at))
            return;
        memory.Write(at, panel);
        memory.Write(*top + DrawQueue::Counts + priority * 4, U32(to[priority].size() + 1));
        memory.Write(*top + DrawQueue::Total, *total + 1);
        active = true;
        press_status = 2;
    }

    template <class Memory>
    void Begin(Memory& memory, U32 layout) {
        frames.emplace_back();
        if (!active || layout != panel || (pass != 3 && pass != 5))
            return;
        std::vector<Write> writes;
        if (!Prepare(memory, layout, pass, writes))
            return;
        for (const auto& w : writes)
            memory.Write(w.address, w.after);
        frames.back() = std::move(writes);
    }

    template <class Memory>
    void End(Memory& memory) {
        if (frames.empty())
            return;
        for (const auto& w : frames.back())
            memory.Write(w.address, w.before);
        frames.pop_back();
    }
};

}
