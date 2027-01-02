// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/native_inventory.h"
#include "mm3d/notebook_scrollbar.h"
#include "mm3d/notebook_scroll.h"
#include <chrono>
#include <mutex>
#include <sstream>
#include <string>
#include <unordered_map>
#include "mm3d/ui_layout.h"

namespace MM3D::NotebookRows {

using namespace NativeInventory;
inline std::atomic<bool> enabled{true};
inline std::atomic<bool> show_tenth_row{false};
inline std::atomic<bool> immediate_event_exit{false};
constexpr float ExitLeadFrames = 2.f;
constexpr U32 EnterPC = 0x5ab324, ExitPC = 0x5ab850, FirstSVC = 0xffffd9;
constexpr U32 SyncPC = 0x5b36f4, SyncSVC = 0xffffdb;
constexpr U32 BindEndPC = ExitPC - 4, MarkPC = 0x5ab5ac;
constexpr U32 BindEndSVC = 0xffed01, MarkSVC = 0xffed02;
constexpr U32 RefreshPagePC = 0x5ad020, RefreshPageSVC = 0xffed03;
constexpr U32 CloseStartPC = 0x5aae20, CloseStartWord = 0xeeb00a48, CloseStartSVC = 0xffed04;
// The editor can replay a row bind in place of the idle input branch.
// Both the binder and its selection tail can acknowledge a quest.
constexpr U32 IdlePC = 0x5ab1c0, IdleResume = 0x5ab28c, IdleSVC = 0xffed05;
constexpr U32 AcknowledgePC = 0x5b2238, AcknowledgeSVC = 0xffed06;

template <class Memory>
U32 CloseStartFrame(Memory& memory, U32 clip, U32 original) {
    if (immediate_event_exit && original == 0 && Pointer(clip, 0x18) &&
        DialogueScale::Name(memory, memory.Read(clip + 8).value_or(0), "out_up_questlist_anim"))
        return std::bit_cast<U32>(ExitLeadFrames);
    return original;
}

inline U32 Instruction(U32 pc, U32 word) {
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
    if (pc == IdlePC && word == 0xea000031)
        return 0xef000000 | IdleSVC;
    if (pc == AcknowledgePC && word == 0xeb000b47)
        return 0xef000000 | AcknowledgeSVC;
#endif
    if (pc == CloseStartPC && word == CloseStartWord)
        return 0xef000000 | CloseStartSVC;
    if (pc == RefreshPagePC && word == 0xe3a000ff)
        return 0xef000000 | RefreshPageSVC;
    if (pc == BindEndPC && word == 0xe28dd044)
        return 0xef000000 | BindEndSVC;
    if (pc == MarkPC && word == 0xeb00267a)
        return 0xef000000 | MarkSVC;
    if (pc == EnterPC && word == 0xe1a04000)
        return 0xef000000 | FirstSVC;
    if (pc == ExitPC && word == 0xe1a00004)
        return 0xef000000 | (FirstSVC + 1);
    if (pc == SyncPC && word == 0xe1a04000)
        return 0xef000000 | SyncSVC;
    return word;
}

template <class Memory>
bool CodeMatches(Memory& memory, U32 pc = 0) {
    if (pc == IdlePC || pc == AcknowledgePC)
        return CodeMatches(memory) && memory.Read(IdlePC - 4) == 0x1afffff9 &&
               memory.Read(IdlePC) == 0xea000031 && memory.Read(IdleResume) == 0xe5d4025b &&
               memory.Read(0x5ab494) == 0xe59d003c && memory.Read(0x5ab538) == 0xe59d0040 &&
               memory.Read(ExitPC + 8) == 0xea001a58 && memory.Read(0x5b21c0) == 0xe92d4070 &&
               memory.Read(AcknowledgePC) == 0xeb000b47;
    if (pc == CloseStartPC)
        return memory.Read(pc - 8) == 0xebeefc0cu && memory.Read(pc - 4) == 0xe5943074u &&
               memory.Read(pc) == CloseStartWord && memory.Read(pc + 4) == 0xe1a01000u &&
               memory.Read(pc + 16) == 0xebef9c74u;
    return memory.Read(RefreshPagePC - 4) == 0xebfffc45 &&
           memory.Read(RefreshPagePC) == 0xe3a000ff &&
           memory.Read(RefreshPagePC + 4) == 0xe1c407b0 &&
           memory.Read(RefreshPagePC + 8) == 0xe28dd00c && memory.Read(0x5aa838) == 0xeb0002b7 &&
           memory.Read(0x161ae8) == 0xe92d4030 && memory.Read(0x5b11ec) == 0xeb00093f &&
           memory.Read(0x5b1198) == 0xe3855026 && memory.Read(0x5b111c) == 0xe5c41255 &&
           memory.Read(0x5b116c) == 0xe5c42255 && memory.Read(0x5ab144) == 0xe3100a01 &&
           memory.Read(0x5b378c) == 0xebffdee2 && memory.Read(0x5b37a8) == 0xebffe262 &&
           memory.Read(MarkPC) == std::optional<U32>(0xeb00267a) &&
           memory.Read(SyncPC - 4) == std::optional<U32>(0xe92d41f0) &&
           memory.Read(SyncPC) == std::optional<U32>(0xe1a04000) &&
           memory.Read(SyncPC + 4) == std::optional<U32>(0xe1a07001) &&
           memory.Read(SyncPC + 8) == std::optional<U32>(0xe5b01068) &&
           memory.Read(EnterPC - 8) == std::optional<U32>(0xe92d4ff7) &&
           memory.Read(EnterPC - 4) == std::optional<U32>(0xe24dd038) &&
           memory.Read(EnterPC) == std::optional<U32>(0xe1a04000) &&
           memory.Read(EnterPC + 4) == std::optional<U32>(0xebef8f7f) &&
           memory.Read(ExitPC - 4) == std::optional<U32>(0xe28dd044) &&
           memory.Read(ExitPC) == std::optional<U32>(0xe1a00004) &&
           memory.Read(ExitPC + 4) == std::optional<U32>(0xe8bd4ff0);
}

inline std::mutex capture_mutex;
inline std::vector<std::string> capture_lines;
inline std::atomic<long long> capture_until{0};
inline long long Now() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}
inline std::atomic<long long> replay_until{0};
inline std::atomic<unsigned> replay_count{0};
inline void StartCapture(bool replay = false) {
    std::scoped_lock lock(capture_mutex);
    capture_lines.clear();
    replay_count = 0;
    capture_until = Now() + 15000;
    replay_until = replay ? capture_until.load() : 0;
}

// The game recycles nine slots as the list scrolls. Bind and FinishBind
// capture artwork before a slot is reused. Expand places the live slots in
// display order. DrawExtra draws the cached tenth row (extra_art) and the
// preceding row exposed when the banner lifts (exit_art).
struct Hook {
    using Write = NativeInventory::Hook::Write;
    U32 layout = 0, observed_owner = 0;
    unsigned calls = 0;
    long long last_sample = 0;
    unsigned padding = 0;
    bool tail_window = false;
    std::array<int, 9> positions{0, 1, 2, 3, 4, 5, 6, 7, 8};
    std::array<U32, 9> anchors{};
    std::vector<Write> restore;
    std::unordered_map<U32, float> row_alpha;
    bool updating_events = false;
    EventScroll scroll;
    RowArt extra_art;
    RowArt exit_art;
    std::array<float, 4> exit_basis{};
    U32 exit_reference = 0;
    float exit_pitch = 0, exit_slide = 0;
    int pending_exit = -1;
    bool binding_exit = false;
    enum class BindPhase { Idle, Binding, Selecting, Updating, Primary };
    BindPhase phase = BindPhase::Idle;
    U32 bind_owner = 0, bind_sp = 0, window_state = 0, count_state = 0, force_state = 0,
        extra_layout = 0;
    // The auxiliary bind invalidates the game's nine cached quest IDs. Restore
    // untouched plates so scrolling only refreshes artwork that actually changed.
    std::array<Write, 9> plate_ids{};
    U32 reference = 0;
    bool full_nine = false;
    bool extra_first = false;
    float extra_pitch = 0, extra_slide = 0;
    std::array<float, 4> art_basis{};

    U32 refresh_owner = 0, refresh_stack = 0;
    unsigned refresh_index = 0;

    // Only replay on a settled, scrolled list with an event under the banner.
    // Alternate the game's full refresh and its normal cached bind.
    template <class Memory, class Registers>
    void ReplayIdle(Memory& memory, Registers& regs, bool active, long long now) {
        regs[15] = IdleResume; // displaced B
        const auto end = replay_until.load();
        const U32 owner = regs[4];
        if (!active || !enabled || now >= end || owner != observed_owner || !layout ||
            phase != BindPhase::Idle || !restore.empty() || !Pointer(owner, 0x25c))
            return;
        const auto count = replay_count.load();
        if (count && now < next_replay)
            return;
        const int total = int(memory.Read(owner + 0x70).value_or(0) >> 24);
        const auto state = memory.Read(owner + 0x254);
        if (total <= 9 || total > 67 || !state || (*state >> 24) ||
            (memory.Read(owner + 0x258).value_or(255) & 255) ||
            memory.Read(owner + 0x34) != layout || !LayoutNamed(memory, layout, "UpQuestlist"))
            return;
        const int start = static_cast<std::int8_t>(*state & 255);
        const int selected = (*state >> 8) & 255;
        const int first = std::min(start, total - (show_tenth_row ? 10 : 9));
        if (first <= 0 || start >= total || selected < first || selected >= total)
            return;
        next_replay = now + 350;
        regs[0] = owner;
        regs[1] = (count % 2 == 0);
        regs[2] = 255; // no newly awarded quest
        regs[14] = IdleResume;
        regs[15] = EnterPC - 8; // run the complete native binder, including its prologue
        ++replay_count;
        Record(memory, regs[1] ? "test-refresh" : "test-reuse");
    }
    long long next_replay = 0;

    // The saved LR identifies the synthetic call even if the timer expires
    // mid-bind. Normal input still acknowledges entries in the usual way.
    template <class Memory>
    bool CanMark(Memory& memory, U32 sp) const {
        if (phase == BindPhase::Binding && sp == bind_sp)
            return false;
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
        return memory.Read(sp + 100) != IdleResume; // binder frame is 104 bytes
#else
        return true;
#endif
    }

    template <class Memory, class Registers>
    static void Acknowledge(Memory& memory, Registers& regs) {
        if (memory.Read(regs[13] + 12) == IdleResume) // selection frame is 16 bytes
            return;
        regs[14] = AcknowledgePC + 4;
        regs[15] = 0x5b4f5c;
    }

    template <class Memory, class Registers>
    void RefreshPage(Memory& memory, Registers& regs, U32& s0, bool active) {
        // Event Notes binds its rows, portraits and selection after updating
        // layout matrices. Publish the new bindings on the first visible frame,
        // using the game's layout updater with zero animation time.
        constexpr U32 layouts[]{0x34, 0x1d4, 0x40, 0x350, 0x278, 0x27c, 0x280, 0x284, 0x288, 0x28c};
        if (refresh_owner != regs[4] || refresh_stack != regs[13]) {
            refresh_index = 0;
            refresh_owner = regs[4];
            refresh_stack = regs[13];
        }
        while (active && refresh_index < std::size(layouts)) {
            auto layout = memory.Read(regs[4] + layouts[refresh_index++]).value_or(0);
            if (!Pointer(layout, 0x148))
                continue;
            regs[0] = layout;
            s0 = 0;
            regs[14] = RefreshPagePC;
            regs[15] = 0x161ae8;
            return;
        }
        refresh_index = 0;
        refresh_owner = refresh_stack = 0;
        regs[0] = 255; // displaced MOV
    }

    template <class Memory>
    static void RemoveCategoryArrow(Memory& memory, U32 layout) {
        if (!LayoutNamed(memory, layout, "QuestCategoryPlate"))
            return;
        using Tree = NotebookPrompt::Hook;
        U32 plate = layout + 8;
        for (const char* name : {"all", "category_plate_g", "plate_g"}) {
            plate = Tree::Child(memory, plate, name);
            if (!plate)
                return;
        }
        const auto geometry = [&](const char* name) {
            const auto pane = Tree::Child(memory, plate, name);
            return pane ? memory.Read(pane + PaneField::Geometry).value_or(0) : 0u;
        };
        const U32 left = geometry("category_plate_pane00"),
                  middle = geometry("category_plate_pane01");
        const auto matches = [&](U32 g, float x, float width, float u, float uw) {
            return Pointer(g, RectField::Size) && (memory.Read(g + 4).value_or(0) & 0xffff) == 6 &&
                   memory.Read(g + 0x14) == std::bit_cast<U32>(x) &&
                   memory.Read(g + 0x20) == std::bit_cast<U32>(width) &&
                   memory.Read(g + 0x28) == std::bit_cast<U32>(u) &&
                   memory.Read(g + 0x30) == std::bit_cast<U32>(uw);
        };
        if (!matches(left, -184, 32, 0, 32.f / 512) || !matches(middle, -152, 304, 32.f / 512, 0))
            return;
        // The down triangle occupies the inner half of the 32-texel left cap.
        // Keep its rounded outer 16 texels at native scale. The existing center
        // strip repeats one clean atlas column across the rest of the header.
        memory.Write(left + 0x20, std::bit_cast<U32>(16.f));
        memory.Write(left + 0x30, std::bit_cast<U32>(16.f / 512));
        memory.Write(middle + 0x14, std::bit_cast<U32>(-168.f));
        memory.Write(middle + 0x20, std::bit_cast<U32>(320.f));
    }

    template <class Memory, class Registers>
    void Bind(Memory& memory, Registers& regs, bool active) {
        const U32 owner = regs[0], stack_pointer = regs[13];
        regs[4] = owner;
        if (phase == BindPhase::Primary && stack_pointer == bind_sp && owner == bind_owner) {
            phase = BindPhase::Idle;
            Enter(memory, owner);
            return;
        }
        phase = BindPhase::Idle;
        if (active)
            scroll.BeforeBind(memory, owner, extra_art, art_basis);
        extra_art = {};
        exit_art = {};
        reference = exit_reference = 0;
        pending_exit = -1;
        full_nine = false;
        // Adjust the live category layouts before either the native row window
        // or the supplemental row captures them, including on notebook reopen.
        if (Pointer(owner, 0x258)) {
            for (unsigned i = 0; i < 3; ++i)
                RemoveCategoryArrow(memory, memory.Read(owner + 0x1c8 + 4 * i).value_or(0));
        }
        if (!active || !enabled.load() || !Pointer(owner, 0x258)) {
            Enter(memory, owner);
            return;
        }
        auto state = memory.Read(owner + 0x254), count = memory.Read(owner + 0x70),
             force = memory.Read(stack_pointer + 60);
        const int total_rows = count ? int(*count >> 24) : 0;
        const int window_start = state ? int(static_cast<std::int8_t>(*state & 255)) : -3;
        if (!state || !force || total_rows < 9 || total_rows > 67 || window_start < -2 ||
            window_start >= total_rows ||
            !LayoutNamed(memory, memory.Read(owner + 0x34).value_or(0), "UpQuestlist")) {
            Enter(memory, owner);
            return;
        }
        full_nine = total_rows == 9 || !show_tenth_row.load();
        const int first_row = std::clamp(window_start, 0, total_rows - 9);
        extra_first = !full_nine && first_row + 9 == total_rows;
        // One logical row sits underneath the green banner when scrolled.
        // Prepare its localized artwork before the native slots are recycled.
        pending_exit = first_row - int(extra_first) - 1;
        binding_exit = full_nine;
        if (full_nine && pending_exit < 0) {
            Enter(memory, owner);
            return;
        }
        const int auxiliary_index =
            binding_exit ? pending_exit : (extra_first ? first_row - 1 : first_row + 9);
        if (binding_exit)
            pending_exit = -1;
        bind_owner = owner;
        bind_sp = stack_pointer;
        window_state = *state;
        count_state = *count;
        force_state = *force;
        if (!StartAuxiliary(memory, auxiliary_index))
            Enter(memory, owner);
    }

    template <class Memory>
    bool StartAuxiliary(Memory& memory, int auxiliary_index) {
        for (unsigned i = 0; i < plate_ids.size(); ++i) {
            auto plate = memory.Read(bind_owner + 0x7c + i * 4).value_or(0);
            auto quest_id = memory.Read(plate + 0x178);
            if (!Pointer(plate, 0x17c) || !quest_id)
                return false;
            plate_ids[i] = {plate + 0x178, *quest_id, 0};
        }
        phase = BindPhase::Binding;
        memory.Write(bind_owner + 0x254, (window_state & ~255u) | U32(auxiliary_index));
        memory.Write(bind_owner + 0x70,
                     (count_state & 0xffffffu) | (U32(auxiliary_index + 1) << 24));
        memory.Write(bind_sp + 60, 1);
        return true;
    }

    template <class Memory, class Registers>
    void FinishBind(Memory& memory, Registers& regs, U32& s0) {
        if (phase == BindPhase::Idle || regs[13] != bind_sp || regs[4] != bind_owner) {
            regs[13] += 68;
            return;
        }
        const auto call = [&](U32 fn, U32 object) {
            regs[0] = object;
            regs[14] = BindEndPC;
            regs[15] = fn;
            s0 = 0;
        };
        if (phase == BindPhase::Binding) {
            auto anchor = memory.Read(bind_owner + 0x138 + 7 * 4).value_or(0);
            extra_layout = memory.Read(anchor + PaneField::ChildLayout).value_or(0);
            for (unsigned i = 0; extra_layout && i < 9; ++i) {
                if (memory.Read(bind_owner + 0x7c + i * 4) != extra_layout)
                    continue;
                auto player = memory.Read(bind_owner + 0xa0 + i * 16).value_or(0);
                if (!Pointer(player))
                    break;
                phase = BindPhase::Selecting;
                call(0x192ae0, player);
                return;
            }
        }
        if ((phase == BindPhase::Binding || phase == BindPhase::Selecting) &&
            Pointer(extra_layout, 0x148)) {
            phase = BindPhase::Updating;
            call(0x161ae8, extra_layout);
            return;
        }
        if (phase == BindPhase::Updating) {
            auto& art = binding_exit ? exit_art : extra_art;
            auto& basis = binding_exit ? exit_basis : art_basis;
            art.Capture(memory, extra_layout);
            unsigned i = 0;
            for (auto off :
                 {PaneField::TranslateX, PaneField::TranslateY, PaneField::XX, PaneField::YY})
                basis[i++] = std::bit_cast<float>(memory.Read(extra_layout + 8 + off).value_or(0));
            if (!(basis[2] > 0 && basis[3] > 0))
                art.words.clear();
        }
        for (auto plate : plate_ids) {
            if (plate.address != extra_layout + 0x178)
                memory.Write(plate.address, plate.before);
        }
        if (pending_exit >= 0) {
            binding_exit = true;
            const int index = pending_exit;
            pending_exit = -1;
            if (StartAuxiliary(memory, index)) {
                regs[0] = bind_owner;
                regs[15] = EnterPC + 4; // r4 already holds the owner.
                return;
            }
        }
        memory.Write(bind_owner + 0x70, count_state);
        memory.Write(bind_owner + 0x254, window_state);
        memory.Write(bind_sp + 60, force_state);
        regs[0] = bind_owner;
        regs[15] = EnterPC;
        phase = BindPhase::Primary;
    }

    template <class Memory>
    U32 DrawExtra(Memory& memory, NotebookPrompt::Hook::Frame& frame, U32 content,
                  U32 stack_pointer, float list_scale) {
        // The previous entry uses only draw scratch. Its position is one pitch
        // above the visible window, in the space uncovered by the rising banner.
        if (exit_reference) {
            const U32 child = memory.Read(exit_reference + PaneField::ChildLayout).value_or(0);
            if (Pointer(child, 0x148)) {
                const auto value = [&](U32 offset) {
                    return std::bit_cast<float>(memory.Read(child + 8 + offset).value_or(0));
                };
                const float scale_x = value(PaneField::XX) / exit_basis[2],
                            scale_y = value(PaneField::YY) / exit_basis[3];
                content = exit_art.Draw(
                    memory, frame, content, stack_pointer,
                    value(PaneField::TranslateX) - scale_x * exit_basis[0] + exit_slide * list_scale,
                    value(PaneField::TranslateY) - scale_y * exit_basis[1] + exit_pitch * list_scale,
                    scale_x, scale_y, value(PaneField::Alpha), false, nullptr,
                    EventCell{std::bit_cast<float>(
                                  memory.Read(exit_reference + PaneField::TranslateY).value_or(0)) +
                                  exit_pitch * list_scale,
                              std::abs(extra_pitch * list_scale)});
            }
        }
        if (!show_tenth_row || !reference || extra_art.words.empty())
            return content;
        auto child = memory.Read(reference + PaneField::ChildLayout).value_or(0);
        if (!Pointer(child, 0x148))
            return content;
        const auto value = [&](U32 offset) {
            return std::bit_cast<float>(memory.Read(child + 8 + offset).value_or(0));
        };
        const float scale_x = value(PaneField::XX) / art_basis[2],
                    scale_y = value(PaneField::YY) / art_basis[3];
        const bool last_color =
            !hide_event_colors && !extra_first &&
            (memory.Read(observed_owner + 0x70).value_or(0) >> 24) == anchors.size() + 1;
        const bool fade = last_color && fade_last_event_color;
        U32 sheet = 0;
        const float pitch = extra_pitch * list_scale;
        const EventCell cell{
            std::bit_cast<float>(memory.Read(reference + PaneField::TranslateY).value_or(0)) + pitch,
            std::abs(pitch)};
        const float visibility = scroll.offset && scroll.window.layout == layout
                                     ? scroll.Visibility(extra_first ? 0 : scroll.window.count - 1)
                                     : 1.f;
        const U32 root = extra_art.Draw(
            memory, frame, content, frame.sp ? content : stack_pointer,
            value(PaneField::TranslateX) - scale_x * art_basis[0] + extra_slide * list_scale,
            value(PaneField::TranslateY) - scale_y * art_basis[1] + pitch, scale_x, scale_y,
            value(PaneField::Alpha), last_color && !fade && extend_last_event_color,
            fade ? &sheet : nullptr, cell, visibility,
            !extra_first && !scroll.HasLeavingBelow(scroll.window.first + scroll.window.count - 1));
        return sheet ? DrawFade(memory, frame, root, stack_pointer, sheet) : root;
    }

    template <class Memory>
    U32 LastEventLayout(Memory& memory, U32 owner, U32 up, bool visible_window = false) const {
        const unsigned total = memory.Read(owner + 0x70).value_or(0) >> 24;
        if (!total || (!visible_window && total > anchors.size() + 1))
            return 0;
        const bool expanded = enabled && up == layout && owner == observed_owner;
        const bool has_extra =
            expanded && show_tenth_row && !extra_art.words.empty() && total > anchors.size();
        if (has_extra && !extra_first)
            return 0; // DrawExtra owns the final row.
        unsigned bound = has_extra ? 1 : 0;
        U32 last = 0;
        float last_position = std::numeric_limits<float>::lowest();
        for (unsigned i = 0; i < anchors.size(); ++i) {
            const U32 slot = expanded ? anchors[i] : memory.Read(owner + 0x138 + 4 * i).value_or(0);
            if (!Pointer(slot, PaneField::Size))
                continue;
            const U32 plate = memory.Read(slot + PaneField::ChildLayout).value_or(0);
            if (!plate)
                continue;
            ++bound;
            if (visible_window &&
                !(memory.Read(slot + PaneField::Flags).value_or(0) & PaneField::Visible))
                continue;
            const float pos = expanded ? float(positions[i])
                         : std::bit_cast<float>(memory.Read(slot + PaneField::TranslateY).value_or(0));
            if (pos > last_position) {
                last_position = pos;
                last = plate;
            }
        }
        return (visible_window || bound == total) && LayoutNamed(memory, last, "QuestPlate") ? last
                                                                                             : 0;
    }

    template <class Memory>
    void Record(Memory& memory, const char* phase, U32 current = 0) {
        const auto now = Now();
        if (now >= capture_until.load())
            return;
        if (std::string_view(phase) == "draw" && (current != layout || now - last_sample < 10))
            return;
        if (std::string_view(phase) == "draw")
            last_sample = now;
        std::ostringstream out;
        out << now << " " << phase << " enabled=" << enabled.load() << " calls=" << calls
            << " owner=" << std::hex << observed_owner << " layout=" << layout
            << " current=" << current << std::dec << " padding=" << padding;
        if (auto state = memory.Read(observed_owner + 0x254))
            out << " start=" << int(static_cast<std::int8_t>(*state & 255))
                << " selection=" << ((*state >> 8) & 255);
        for (unsigned i = 0; i < 9; ++i) {
            out << " | " << i << ":" << std::hex << anchors[i];
            for (U32 offset : {PaneField::ChildLayout, 0x84, PaneField::Flags, PaneField::TranslateX,
                               PaneField::YY, PaneField::TranslateY, PaneField::Red, PaneField::Green,
                               PaneField::Blue, PaneField::Alpha}) {
                auto value = memory.Read(anchors[i] + offset);
                out << ",";
                if (value)
                    out << *value;
                else
                    out << "?";
            }
            auto child = memory.Read(anchors[i] + PaneField::ChildLayout);
            if (child && *child) {
                auto id = memory.Read(*child + 0x178);
                out << ",id=" << (id ? *id : 0xffffffff);
                auto flags = memory.Read(*child + PaneField::RootOffset + PaneField::Flags);
                out << ",childflags=" << (flags ? *flags : 0xffffffff);
            }
            out << ",position=" << std::dec << positions[i];
            if (child && *child) {
                std::vector<U32> pending{*child + 8};
                unsigned inspected = 0;
                while (!pending.empty() && inspected++ < 48) {
                    const U32 node = pending.back();
                    pending.pop_back();
                    out << " node=" << std::hex << node;
                    for (U32 off : {0x84, PaneField::Flags, PaneField::TranslateX, PaneField::Red,
                                    PaneField::Green, PaneField::Blue, PaneField::Alpha}) {
                        auto v = memory.Read(node + off);
                        out << ",";
                        if (v)
                            out << *v;
                        else
                            out << "?";
                    }
                    auto list = memory.Read(node + PaneField::Children),
                         count = memory.Read(node + PaneField::ChildCount);
                    if (list && count && *count <= 32)
                        for (unsigned j = 0; j < *count; ++j) {
                            auto next = memory.Read(*list + 4 * j);
                            if (next && *next)
                                pending.push_back(*next);
                        }
                }
            }
            out << std::dec;
        }
        std::scoped_lock lock(capture_mutex);
        if (capture_lines.size() < 2048)
            capture_lines.push_back(out.str());
    }

    // Native vertical input sets the index now and defers the details until
    // the next update (or until scrolling ends). Bind both on this input,
    // advancing past any headings before native code reads the selected event.
    template <class Memory, class Registers>
    static bool SyncVerticalSelection(Memory& memory, Registers& regs) {
        const U32 owner = regs[0];
        if (regs[14] != 0x5b11f0 || (regs[2] != 0x26 && regs[2] != 0x27) ||
            !Pointer(owner, 0x25c) ||
            !LayoutNamed(memory, memory.Read(owner + 0x34).value_or(0), "UpQuestlist"))
            return false;
        const auto state = memory.Read(owner + 0x254), phase = memory.Read(owner + 0x258);
        if (!state || !phase || ((*phase & 255) != 1 && (*phase & 255) != 2))
            return false;
        const unsigned direction = *state >> 24;
        if (direction != 1 && direction != 2)
            return false;
        const int total = int(memory.Read(owner + 0x70).value_or(0) >> 24);
        const U32 entries = memory.Read(owner + 0x68).value_or(0);
        int index = (*state >> 8) & 255, first = static_cast<std::int8_t>(*state & 255);
        if (total > 67 || index < 1 || index >= total || !Pointer(entries, 2 * total))
            return false;
        const int step = direction == 1 ? -1 : 1;
        const int native_index = index;
        for (;;) {
            const auto pair = memory.Read(entries + 4 * (index / 2));
            if (!pair)
                return false;
            if ((*pair >> (16 * (index % 2))) & 0x1000)
                break;
            index += step;
            if (index < 1 || index >= total)
                return false;
            // Native up/down window thresholds, including its final-row exception.
            if (step < 0)
                first = std::min(first, index - 3);
            else if (index < total - 1)
                first = std::max(first, index - 5);
        }
        if (index != native_index)
            memory.Write(owner + 0x254,
                         (*state & 0xffff0000u) | (U32(index) << 8) | (U32(first) & 255));
        memory.Write(owner + 0x258, *phase & ~255u);
        regs[2] |= 0x18; // Bind plates and description on this native update.
        if (first != static_cast<std::int8_t>(*state & 255))
            regs[2] |= 1; // Refresh scrollbar.
        regs[3] = 0;      // Native settled scroll track.
        return true;
    }

    template <class Memory>
    bool ImmediateScroll(Memory& memory, U32 owner, U32 flags, U32 animation) {
        if (!enabled.load() || !animation || !(flags & 1) || !Pointer(owner, 0x258))
            return false;
        auto up = memory.Read(owner + 0x34), count = memory.Read(owner + 0x70);
        return up && count && LayoutNamed(memory, *up, "UpQuestlist") && (*count >> 24) >= 9 &&
               (*count >> 24) <= 67;
    }

    template <class Memory>
    void Enter(Memory& memory, U32 owner) {
        if (observed_owner != owner) {
            row_alpha.clear();
            updating_events = false;
        }
        ++calls;
        observed_owner = owner;
        Record(memory, "enter");
        if (!restore.empty())
            return;
        layout = 0;
        padding = 0;
        if (!enabled.load() || !Pointer(owner, 0x258))
            return;
        auto up = memory.Read(owner + 0x34), state = memory.Read(owner + 0x254),
             count = memory.Read(owner + 0x70);
        if (!up || !LayoutNamed(memory, *up, "UpQuestlist") || !state || !count)
            return;
        const int start = static_cast<std::int8_t>(*state & 255);
        const unsigned total = *count >> 24;
        if (start < -2 || total == 0 || total > 67)
            return;
        constexpr std::array<unsigned, 9> order{7, 5, 3, 1, 0, 2, 4, 6, 8};
        for (unsigned i = 0; i < 9; ++i) {
            auto p = memory.Read(owner + 0x138 + 4 * order[i]);
            if (!p || !Pointer(*p, PaneField::Size))
                return;
            anchors[i] = *p;
        }
        padding = unsigned(std::max(0, -start));
        layout = *up;
        const int load_start = total < 9 ? 0 : std::clamp(start, 0, int(total) - 9);
        tail_window = total < 9 || load_start == int(total) - 9;
        const int shift = load_start - start;
        for (int j = 0; j < 9; ++j)
            positions[(j + shift + 18) % 9] = j + shift;
        if (!shift)
            return;
        restore.push_back({owner + 0x254, *state, (*state & ~255u) | U32(load_start)});
        for (unsigned i = 0; i < 9; ++i)
            restore.push_back(
                {owner + 0x138 + 4 * order[i], anchors[i], anchors[(int(i) + shift + 18) % 9]});
        for (auto w : restore)
            memory.Write(w.address, w.after);
    }

    template <class Memory>
    void Leave(Memory& memory) {
        Record(memory, "loaded");
        for (auto w : restore)
            memory.Write(w.address, w.before);
        restore.clear();
    }

    template <class Memory>
    bool Scrollbar(Memory& memory, NativeInventory::Hook& helper, std::vector<Write>& writes,
                   float bottom, float fraction, float visible_fraction) {
        auto layout_ptr = memory.Read(observed_owner + 0x78);
        if (!layout_ptr || !LayoutNamed(memory, *layout_ptr, "ScrollBar"))
            return true;
        return NotebookScrollbar::Resize(memory, *layout_ptr, helper, writes, bottom, fraction,
                                         visible_fraction);
    }

    struct RowTransition {
        bool opening;
        float frame;
        float Offset(unsigned rank, unsigned count, float travel) const {
            // Both native tracks take three frames per plate. Distribute the
            // visible ranks across the authored start and end times.
            const float delay =
                (opening ? 0.f : ExitLeadFrames) +
                (opening ? 8.f : 6.f) * float(rank) / float(count > 1 ? count - 1 : 1);
            const float progress = std::clamp((frame - delay) / 3.f, 0.f, 1.f);
            return -travel * (opening ? 1.f - progress : progress);
        }
    };

    template <class Memory>
    void PrepareUpdateFade(Memory& memory, U32 current) {
        if (!layout || current != layout)
            return;
        updating_events = false;
        if (!enabled || !LayoutNamed(memory, current, "UpQuestlist"))
            return;
        const auto animation_players = memory.Read(layout + 0x14c).value_or(0),
                   animation_count = memory.Read(layout + 0x150).value_or(0);
        if (!animation_count || animation_count > 64 ||
            !Pointer(animation_players, animation_count * 4))
            return;
        for (unsigned i = 0; i < animation_count; ++i) {
            const auto animation_player = memory.Read(animation_players + i * 4).value_or(0);
            if (!Pointer(animation_player, 0x18))
                continue;
            const auto clip = memory.Read(animation_player + 0xc).value_or(0);
            if (!Pointer(clip, 0x18))
                continue;
            const auto name = memory.Read(clip + 8).value_or(0);
            if (!DialogueScale::Name(memory, name, "out_update_anim") &&
                !DialogueScale::Name(memory, name, "in_update_anim"))
                continue;
            // Both update clips animate null_plate00..07 together. Slot 08
            // has no track. Copy the evaluated local opacity before the game
            // propagates it to the plate, lettering, portrait and color sheet.
            using Tree = NotebookPrompt::Hook;
            const U32 all = Tree::Child(memory, layout + 8, "all"),
                      first_plate = Tree::Child(memory, all, "null_plate00");
            const U32 spare_plate = Tree::Child(memory, all, "null_plate08");
            if (!first_plate || !spare_plate)
                return;
            const auto alpha = memory.Read(first_plate + 0xd0),
                       plate_flags = memory.Read(spare_plate + PaneField::Flags),
                       default_flags = memory.Read(spare_plate + 0xd8);
            if (!alpha || *alpha > std::bit_cast<U32>(1.f) || !plate_flags || !default_flags)
                return;
            updating_events = *alpha != std::bit_cast<U32>(1.f);
            constexpr U32 dirty = 1u << 26;
            memory.Write(spare_plate + 0xd0, *alpha);
            memory.Write(spare_plate + PaneField::Flags, *plate_flags | dirty);
            memory.Write(spare_plate + 0xd8, (*default_flags & ~dirty) |
                                                 (*alpha == std::bit_cast<U32>(1.f) ? dirty : 0));
            return;
        }
    }

    template <class Memory>
    std::optional<RowTransition> ReadRowTransition(Memory& memory) const {
        const auto animation_players = memory.Read(layout + 0x14c),
                   animation_count = memory.Read(layout + 0x150);
        if (!animation_players || !animation_count || *animation_count > 64 ||
            !Pointer(*animation_players, *animation_count * 4))
            return {};
        for (unsigned i = 0; i < *animation_count; ++i) {
            const auto animation_player = memory.Read(*animation_players + i * 4).value_or(0);
            if (!Pointer(animation_player, 0x18))
                continue;
            const auto animation = memory.Read(animation_player + 0xc).value_or(0);
            if (!Pointer(animation, 0x18))
                continue;
            const auto name = memory.Read(animation + 8),
                       frame_bits = memory.Read(animation_player + 0x10);
            if (!name || !frame_bits)
                continue;
            const bool opening = DialogueScale::Name(memory, *name, "in_up_questlist_anim");
            if (!opening && !DialogueScale::Name(memory, *name, "out_up_questlist_anim"))
                continue;
            const float frame = std::bit_cast<float>(*frame_bits);
            if (std::isfinite(frame) && frame >= 0 && frame <= (opening ? 11.f : 12.f))
                return RowTransition{opening, frame};
        }
        return {};
    }

    template <class Memory>
    bool Expand(Memory& memory, U32 current, NativeInventory::Hook& helper,
                std::vector<Write>& writes, float scroll_offset = 0.f) {
        Record(memory, "draw", current);
        const bool drawing_cursor = layout && LayoutNamed(memory, current, "CursorQuestPlate");
        if (current != layout && !drawing_cursor) {
            // Attached QuestPlate layouts are submitted separately too. Their
            // computed opacity can be regenerated after the parent draw ends.
            auto child = memory.Read(anchors[0] + PaneField::ChildLayout),
                 alpha = memory.Read(anchors[0] + PaneField::Alpha);
            if (!updating_events && child && *child == current && alpha && *alpha == 0 &&
                LayoutNamed(memory, current, "QuestPlate")) {
                std::vector<U32> visited;
                std::vector<Write> identity;
                if (!helper.Transform(memory, current + 8, identity, visited, {1, 0, 0, 1, 0, 0}))
                    return false;
                for (auto node : visited)
                    if (auto saved = row_alpha.find(node + PaneField::Alpha); saved != row_alpha.end())
                        if (!helper.Stage(memory, writes, node + PaneField::Alpha,
                                          std::bit_cast<U32>(saved->second)))
                            return false;
            }
            return true;
        }

        // Attachment visibility cannot override a hidden animated parent group.
        if (!drawing_cursor) {
            auto children = memory.Read(layout + PaneField::RootOffset + PaneField::Children),
                 count = memory.Read(layout + PaneField::RootOffset + PaneField::ChildCount);
            if (children && count && *count == 1 && Pointer(*children)) {
                auto all = memory.Read(*children);
                if (all && Named(memory, *all, "all")) {
                    auto list = memory.Read(*all + PaneField::Children),
                         n = memory.Read(*all + PaneField::ChildCount);
                    if (list && n && *n == 13 && Pointer(*list, 52)) {
                        for (unsigned j = 0; j < *n; ++j) {
                            auto node = memory.Read(*list + j * 4);
                            if (!node)
                                return false;
                            if (Named(memory, *node, "null_plate07") ||
                                Named(memory, *node, "null_plate08") ||
                                Named(memory, *node, "null_plate05") ||
                                Named(memory, *node, "null_plate06")) {
                                auto flags = memory.Read(*node + PaneField::Flags);
                                if (!flags)
                                    return false;
                                if (!helper.Stage(memory, writes, *node + PaneField::Flags,
                                                  *flags | PaneField::Visible))
                                    return false;
                                // The bound anchors are null_pointer leaves,
                                // underneath these null_plate groups. Native
                                // rendering rejects a zero-alpha group before
                                // ever reaching the repaired anchor/subtree.
                                if (!updating_events && Named(memory, *node, "null_plate07")) {
                                    auto alpha = memory.Read(*node + PaneField::Alpha),
                                         parent = memory.Read(*all + PaneField::Alpha);
                                    if (alpha && parent && *alpha == 0 &&
                                        !helper.Stage(memory, writes, *node + PaneField::Alpha,
                                                      *parent))
                                        return false;
                                }
                            }
                        }
                    }
                }
            }
        }
        std::vector<U32> seen;
        auto state = memory.Read(observed_owner + 0x254);
        if (!state)
            return false;
        const int selected = int((*state >> 8) & 255) - int(static_cast<std::int8_t>(*state & 255));
        int hidden_slot = -1;
        // Fixed local origin matches the first native list position (Y=51).
        // Keep the layout's own parent transform, rather than following an
        // animated center row.
        auto root_y = memory.Read(layout + PaneField::RootOffset + PaneField::TranslateY),
             root_basis = memory.Read(layout + PaneField::RootOffset + PaneField::YY);
        if (!root_y || !root_basis)
            return false;
        const float origin =
            std::bit_cast<float>(*root_y) + 51.f * std::bit_cast<float>(*root_basis);
        const float spacing = 38.f * std::bit_cast<float>(*root_basis);
        if (!std::isfinite(origin) || !std::isfinite(spacing) || spacing <= 0 || spacing > 100)
            return false;
        std::vector<unsigned> ordered_slots;
        for (unsigned i = 0; i < 9; ++i) {
            auto child = memory.Read(anchors[i] + PaneField::ChildLayout);
            if (!child)
                return false;
            if (*child)
                ordered_slots.push_back(i);
        }
        std::sort(ordered_slots.begin(), ordered_slots.end(),
                  [&](unsigned a, unsigned b) { return positions[a] < positions[b]; });
        // If the extra art could not be prepared, retain the original eight-row
        // window and its selection rules. A nine-entry list fits directly.
        const bool allow_tenth_row = show_tenth_row.load();
        const bool has_extra_row =
            allow_tenth_row && !extra_art.words.empty() && ordered_slots.size() == 9;
        if (!has_extra_row && !full_nine && extra_art.words.empty() && ordered_slots.size() > 8) {
            auto first_child = memory.Read(anchors[ordered_slots.front()] + PaneField::ChildLayout);
            const bool first_is_event =
                first_child && LayoutNamed(memory, *first_child, "QuestPlate");
            // A short list can already be the final loaded window while its
            // first category is still on screen. Keep that heading until the
            // selection actually needs the ninth row.
            const bool hide_first =
                positions[ordered_slots.back()] == selected ||
                (tail_window && first_is_event && positions[ordered_slots.front()] != selected);
            hidden_slot = int(hide_first ? ordered_slots.front() : ordered_slots.back());
            ordered_slots.erase(hide_first ? ordered_slots.begin() : ordered_slots.end() - 1);
        }

        // The native animation has tracks for a full eight-row window. With
        // fewer rows (including category/banner rows), recycled slots do not
        // carry a reliable shared phase. Mirror each live slot around its
        // resting X instead; this preserves left-in/left-out motion for
        // partially populated notebooks.
        const bool short_list = ordered_slots.size() < 8;
        std::array<float, 9> target_y{};
        for (unsigned rank = 0; rank < ordered_slots.size(); ++rank)
            target_y[ordered_slots[rank]] =
                origin + float(rank + (has_extra_row && extra_first)) * spacing;
        // UpQuestlist's nine null_plate anchors rest at local X=212.
        // Preserve the working entrance. For exit, derive the native clock
        // from the seven complete linear tracks, then stagger by visible rank.
        // Spare slots have no exit X track and physical slots rotate on scroll.
        auto root_x = memory.Read(layout + PaneField::RootOffset + PaneField::TranslateX),
             root_x_basis = memory.Read(layout + PaneField::RootOffset + PaneField::XX);
        if (!root_x || !root_x_basis)
            return false;
        auto buffer_alpha = memory.Read(anchors[0] + PaneField::Alpha);
        const bool buffer_hidden =
            !updating_events && buffer_alpha && std::bit_cast<float>(*buffer_alpha) == 0.f;
        const float resting_x =
            std::bit_cast<float>(*root_x) + 212.f * std::bit_cast<float>(*root_x_basis);
        const float slide_distance = 388.f * std::bit_cast<float>(*root_x_basis);
        const unsigned visible_rows = unsigned(ordered_slots.size()) + unsigned(has_extra_row);
        auto transition = ReadRowTransition(memory);
        // Short lists retain their native entrance timing. On exit, every
        // visible rank needs motion, even one bound to an unanimated spare slot.
        if (transition && transition->opening && visible_rows < 9)
            transition.reset();
        float exit_frame = 2.f;
        if (buffer_hidden && !transition) {
            if (!std::isfinite(slide_distance) || slide_distance <= 0)
                return false;
            // Native out_up_questlist_anim: 30fps, start frames2..8,
            // three-frame linear travel212->600, last finishes at frame11.
            for (unsigned i = 1; i <= 7; ++i) {
                auto x = memory.Read(anchors[i] + PaneField::TranslateX);
                if (!x)
                    return false;
                const float progress = (std::bit_cast<float>(*x) - resting_x) / slide_distance;
                if (!std::isfinite(progress))
                    return false;
                if (progress > 0)
                    exit_frame = std::max(exit_frame, float(i + 1) + 3.f * std::min(progress, 1.f));
            }
        }

        if (!transition && buffer_hidden && (exit_frame > 2.f || !short_list))
            transition = RowTransition{false, exit_frame};
        // Changing event categories fades the list while the header lifts.
        // Draw the same preceding row as on close, using the neighbor's fade
        // without adding a horizontal slide to the update animation.
        const bool closing = transition && !transition->opening;
        const bool show_previous_row = (closing || (updating_events && !transition)) &&
                                       !exit_art.words.empty() && ordered_slots.size() == 9 &&
                                       (full_nine || has_extra_row);
        const unsigned animated_rows = visible_rows + unsigned(show_previous_row);
        const auto horizontal_offset = [&](unsigned i) -> std::optional<float> {
            auto x = memory.Read(anchors[i] + PaneField::TranslateX);
            if (!x)
                return {};
            if (short_list && !transition) {
                const float current_x = std::bit_cast<float>(*x);
                const float dx = 2.f * resting_x - 2.f * current_x;
                if (!std::isfinite(dx))
                    return {};
                return dx;
            }
            if (transition) {
                const auto row = std::find(ordered_slots.begin(), ordered_slots.end(), i);
                const unsigned rank = unsigned(row - ordered_slots.begin()) +
                                      unsigned(has_extra_row && extra_first) +
                                      unsigned(show_previous_row);
                const float dx = resting_x +
                                 transition->Offset(rank, animated_rows, slide_distance) -
                                 std::bit_cast<float>(*x);
                if (!std::isfinite(dx))
                    return {};
                return dx;
            }
            unsigned source = i;
            if (i == 0 || i == 8) {
                if (positions[8] < positions[0])
                    source = i == 8 ? 0 : 8;
            }
            auto phase = memory.Read(anchors[source] + PaneField::TranslateX);
            if (!phase)
                return {};
            const float dx =
                2.f * resting_x - std::bit_cast<float>(*phase) - std::bit_cast<float>(*x);
            if (!std::isfinite(dx))
                return {};
            return dx;
        };
        if (drawing_cursor) {
            for (auto i : ordered_slots)
                if (positions[i] == selected) {
                    auto old = memory.Read(current + PaneField::RootOffset + PaneField::TranslateY);
                    if (!old)
                        return false;
                    auto dx = horizontal_offset(i);
                    if (!dx)
                        return false;
                    return helper.Transform(
                        memory, current + 8, writes, seen,
                        {1, 0, 0, 1, *dx, target_y[i] - std::bit_cast<float>(*old)});
                }
            return true;
        }
        reference =
            has_extra_row ? anchors[extra_first ? ordered_slots.front() : ordered_slots.back()] : 0;
        exit_reference = show_previous_row ? anchors[ordered_slots.front()] : 0;
        if (show_previous_row) {
            const unsigned neighbor = 1 + unsigned(has_extra_row && extra_first);
            exit_pitch = -float(neighbor) * spacing;
            exit_slide = closing ? transition->Offset(0, animated_rows, slide_distance) -
                                       transition->Offset(neighbor, animated_rows, slide_distance)
                                 : 0.f;
        }
        extra_pitch = extra_first ? -spacing : spacing;
        extra_slide = 0;
        if (has_extra_row && transition) {
            const unsigned rank = extra_first ? 0 : visible_rows - 1;
            const unsigned neighbor = extra_first ? 1 : rank - 1;
            extra_slide =
                transition->Offset(rank + show_previous_row, animated_rows, slide_distance) -
                transition->Offset(neighbor + show_previous_row, animated_rows, slide_distance);
        }
        auto total_bits = memory.Read(observed_owner + 0x70);
        if (total_bits && !ordered_slots.empty()) {
            const int total = int(*total_bits >> 24);
            const int first = int(static_cast<std::int8_t>(*state & 255)) +
                              positions[ordered_slots.front()] - (has_extra_row && extra_first);
            const int visible = int(ordered_slots.size()) + int(has_extra_row);
            const int range = std::max(1, total - visible);
            std::vector<Write> scrollbar_writes;
            // Use the Schedule track's 356-unit bottom before the shared
            // screen mapping. A shorter Events track was stretched afterwards,
            // enlarging its caps and empty end insets relative to Schedule.
            if (Scrollbar(memory, helper, scrollbar_writes,
                          std::bit_cast<float>(*root_y) + 356.f * std::bit_cast<float>(*root_basis),
                          (float(first) - scroll_offset) / float(range),
                          float(visible) / float(std::max(1, total))))
                writes.insert(writes.end(), scrollbar_writes.begin(), scrollbar_writes.end());
        }
        for (unsigned i = 0; i < 9; ++i) {
            auto child = memory.Read(anchors[i] + PaneField::ChildLayout),
                 flags = memory.Read(anchors[i] + PaneField::Flags);
            auto old = memory.Read(anchors[i] + PaneField::TranslateY);
            if (!child || !flags || !old)
                return false;
            if (!*child)
                continue;
            const auto visited_start = seen.size();
            const float dy = int(i) == hidden_slot ? 0.f : target_y[i] - std::bit_cast<float>(*old);
            auto dx = horizontal_offset(i);
            if (!dx || !std::isfinite(dy) ||
                !helper.Transform(memory, anchors[i], writes, seen, {1, 0, 0, 1, *dx, dy}))
                return false;
            if (i == 0 && !updating_events) {
                // The native exit zeros inherited opacity throughout slot07.
                // Retain each descendant's last visible opacity (including
                // intentionally transparent children), scoped to this draw.
                for (auto j = visited_start; j < seen.size(); ++j) {
                    const U32 at = seen[j] + PaneField::Alpha;
                    auto bits = memory.Read(at);
                    if (!bits)
                        continue;
                    const float alpha = std::bit_cast<float>(*bits);
                    if (!std::isfinite(alpha) || alpha < 0 || alpha > 1)
                        continue;
                    if (!buffer_hidden)
                        row_alpha[at] = alpha;
                    else if (auto old = row_alpha.find(at); old != row_alpha.end()) {
                        if (!helper.Stage(memory, writes, at, std::bit_cast<U32>(old->second)))
                            return false;
                    }
                }
            }
            if (!helper.Stage(memory, writes, anchors[i] + PaneField::Flags,
                              int(i) == hidden_slot ? *flags & ~1u : *flags | 1u))
                return false;
        }
        return true;
    }
};
} // namespace MM3D::NotebookRows
