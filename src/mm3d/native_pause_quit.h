// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/classic_saving.h"
#include "mm3d/guest_addresses.h"
#include "mm3d/menu_sound.h"
#include "mm3d/prompt_text.h"
#include "mm3d/native_menu_rate.h"

namespace MM3D::PauseQuit {

// File select resolves Joker.Main.PopupWindow in the common layout archive and
// creates a fresh instance. Its mode 10 is the native red No / blue Yes layout.
constexpr std::uint32_t LayoutManager = 0x7cdc9c, ResourceName = 0x5b6594;
constexpr std::uint32_t Find = 0x16a014, Create = 0x16962c, Release = 0x169634;
constexpr std::uint32_t SetMessage = 0x5ffd3c, SetMode = 0x5ffd4c;
constexpr std::uint32_t Open = 0x5ff6d4, SetCursor = 0x5ff488, Tick = 0x161ae8;
constexpr unsigned EraseQuestion = 0x5724;

inline std::string Warning(unsigned language) {
    constexpr PromptText::Entry warnings{
        "Quit game?\nAll unsaved progress will be lost.",
        "Quitter le jeu ?\nToute progression non sauvegardée\nsera perdue.",
        "¿Salir del juego?\nSe perderán los avances sin guardar.",
        "Spiel beenden?\nUngespeicherter Fortschritt\ngeht verloren.",
        "Uscire dal gioco?\nI progressi non salvati andranno persi.",
        {"ゲームを終了しますか？\nセーブしていない内容は消えます。",
         "Sair do jogo?\nO progresso não salvo será perdido.",
         "Выйти из игры?\nНесохранённый прогресс\nбудет потерян.",
         "Wyjść z gry?\nUtracisz niezapisane postępy.",
         "؟ﺝﻭﺮﺨﻟﺍ ﺪﻳﺮﺗ ﻞﻫ\n.ﻅﻮﻔﺤﻤﻟﺍ ﺮﻴﻏ ﻡﺪﻘﺘﻟﺍ ﺪﻘﻔﺘﺳ", "退出游戏？\n未保存的进度将会丢失。"}};
    auto lines = PromptText::Translate(language, warnings);
    std::string message;
    for (;;) {
        const auto end = lines.find('\n');
        const auto line = lines.substr(0, end);
        if (language == 1)
            message.append(PromptText::JapaneseSpan(line));
        else
            message.append(line);
        message.push_back(0x7f);
        if (message.size() % 2)
            message.push_back(0); // align the GMSG command
        message.push_back(end == lines.npos ? 0 : 1);
        message.push_back(0);
        if (end == lines.npos)
            return message;
        lines.remove_prefix(end + 1);
    }
}

// Restoration keeps these widgets alive across title returns. Reapply its
// initial opacity and transform-dirty flags (0x7d4068..0x7d4090) once the
// outgoing file has relinquished gameplay, before another file can load.
template <class Memory>
void ResetGameplayHud(Memory& memory) {
    if (memory.Read(0x7cff70) != 0x7f8100u || memory.Read(0x7d3e90) != 0xe58501fcu ||
        memory.Read(0x7d4084) != 0x1583e080u)
        return;
    constexpr std::array names{"item_button_g", "action_button_g", "non_essential_g", "heart_g",
                               "timer_g"};
    constexpr std::array layouts{"Hud2", "Hud", "Hud2", "Hud2", "Hud"};
    constexpr std::uint32_t dirty = 1u << 26;
    for (unsigned i = 0; i < names.size(); ++i) {
        const auto pane = memory.Read(0x7f82f4 + 4 * i).value_or(0);
        if (!NativeInventory::Named(memory, pane, names[i]) ||
            !NativeInventory::LayoutNamed(memory, memory.Read(pane + 4).value_or(0), layouts[i]))
            continue;
        const auto alpha = memory.Read(pane + 0x80), flags = memory.Read(pane + 0x84),
                   inherited = memory.Read(pane + 0x88);
        if (!alpha || !*alpha || !flags || !inherited)
            continue;
        memory.Write(pane + 0x84, *flags | dirty);
        memory.Write(pane + 0x88, *inherited & ~dirty);
        memory.Write(pane + 0x80, 0);
    }
}

template <class Memory>
bool NativeCodeMatches(Memory& memory) {
    for (auto [address, word] : std::array<std::pair<std::uint32_t, std::uint32_t>, 17>{
             {{ResourceName, 0x656b6f4a},
              {ResourceName + 12, 0x7075706f},
              {0x5b64c0, 0xebeeced3},
              {0x5ba518, 0xebeebc43},
              {0x5ba2c0, 0xebeebcdb},
              {MenuSound::TextArgument, 0xe1a01005},
              {SetMessage, 0xe5900178},
              {0x1b87b0, LayoutManager},
              {0x5ffde8, 0x61eec8},
              {0x61eec8 + 10 * 4, 2},
              {0x61ee60 + 10 * 8, 1},
              {0x61ee64 + 10 * 8, 2},
              {Open, 0xe92d4070},
              {SetCursor, 0xe92d4070},
              {Tick, 0xe92d4030},
              {0x5ffb30, 0xe92d4fff},
              {0x5ffd10, 0xeeb00a69}}})
        if (memory.Read(address) != word)
            return false;
    return true;
}

struct NativePopup {
    using U32 = std::uint32_t;
    enum class Step {
        Idle,
        Found,
        Created,
        Bound,
        Configured,
        Opened,
        Selected,
        Updated,
        Released,
        ResumePlay
    };
    Step step{};
    U32 layout{}, page{}, stack{}, text_span{}, text_size{}, returning_play{};
    std::uint64_t generation{};
    bool visible{}, supplied{};

    // Override only the local message span on this popup's SetMessage call.
    // File select and the global message archive retain their own question.
    template <class Memory, class Registers>
    void TextArgument(Memory& memory, Registers& regs) {
        regs[1] = regs[5]; // displaced MOV
        if (step != Step::Bound || regs[9] != EraseQuestion ||
            regs[4] != memory.Read(LayoutManager + 0xc4) || regs[13] >= text_span ||
            stack - regs[13] > 4096)
            return;
        const U32 span = text_span;
        const auto decoder = memory.Read(regs[5]);
        if (!decoder || !*decoder)
            return;
        memory.Write(span, *decoder);
        memory.Write(span + 4, span + 12);
        memory.Write(span + 8, text_size);
        regs[1] = span;
        supplied = true;
    }

    template <class Registers>
    void Call(Registers& regs, Step next, U32 function, U32 first, U32 second = 0, U32 third = 0) {
        step = next;
        regs[0] = first;
        regs[1] = second;
        regs[2] = third;
        regs[14] = MenuSound::AfterPageUpdate;
        regs[15] = function;
    }

    // At the end of the owning page update, run the same ordinary guest calls
    // as file select. Each returns here before the menu loop can advance.
    template <class Memory, class Registers, class FloatRegisters>
    bool Update(Memory& memory, Registers& regs, FloatRegisters& fp) {
        if (regs[4] != GuestAddress::ScreenContext)
            return false;
        const auto view = prompt.Snapshot();
        if (generation != view.generation) {
            *this = {};
            generation = view.generation;
        }
        const bool asking = view.phase == Phase::Asking;
        const bool displaying = asking || view.phase == Phase::Fading;
        if (step == Step::Idle && !displaying && !layout)
            return false;
        const U32 current = memory.Read(regs[4] + 8).value_or(0);
        const U32 formatter = memory.Read(LayoutManager + 0xc4).value_or(0);
        switch (step) {
        case Step::Idle:
            if (layout && (!displaying || current != page)) {
                visible = false;
                Call(regs, Step::Released, Release, LayoutManager, layout);
                return true;
            }
            if (!displaying || !MenuSound::MenuPage(memory, current))
                return false;
            if (!layout) {
                if (!asking || !NativeCodeMatches(memory) ||
                    !NativeInventory::Pointer(formatter, 0x48)) {
                    prompt.Cancel();
                    return false;
                }
                page = current;
                Call(regs, Step::Found, Find, LayoutManager + 4, ResourceName);
                return true;
            }
            if (((memory.Read(layout + 0x174).value_or(0) >> 8) & 255) == 4) {
                prompt.EnableChoices();
                if (memory.Read(layout + 0x208) != U32(view.yes)) {
                    memory.Write(layout + 0x208, U32(view.yes));
                    Call(regs, Step::Selected, SetCursor, layout, 1);
                    return true;
                }
            }
            break;
        case Step::Found:
            if (regs[0] >= 0xffff) {
                prompt.Cancel();
                step = Step::Idle;
                return false;
            }
            Call(regs, Step::Created, Create, LayoutManager, regs[0], 0x30000);
            return true;
        case Step::Created: {
            layout = regs[0];
            if (!layout) {
                prompt.Cancel();
                step = Step::Idle;
                return false;
            }
            // The game parses the warning and builds glyphs in its own text pane.
            const auto warning = Warning(PromptText::Language(memory));
            text_size = static_cast<U32>(warning.size());
            stack = regs[13];
            text_span = stack - ((12 + text_size + 7) & ~7u);
            if (!NativeInventory::LayoutNamed(memory, layout, "PopupWindow") ||
                memory.Read(layout) != NativeMenuRate::PopupVtable ||
                !memory.Read(layout + 0x178).value_or(0) || !memory.Read(text_span) ||
                !memory.Read(stack - 4)) {
                prompt.Cancel();
                step = Step::Idle;
                return false;
            }
            regs[13] = text_span;
            for (unsigned i = 0; i < text_size; i += 4) {
                U32 word = 0;
                for (unsigned j = 0; j < 4 && i + j < text_size; ++j)
                    word |= U32(static_cast<unsigned char>(warning[i + j])) << (8 * j);
                memory.Write(regs[13] + 12 + i, word);
            }
            supplied = false;
            Call(regs, Step::Bound, SetMessage, layout, EraseQuestion);
            return true;
        }
        case Step::Bound:
            regs[13] = stack;
            if (!regs[0] || !supplied) {
                prompt.Cancel();
                step = Step::Idle;
                return false;
            }
            Call(regs, Step::Configured, SetMode, layout, 10);
            return true;
        case Step::Configured:
            Call(regs, Step::Opened, Open, layout);
            return true;
        case Step::Opened:
            visible = true;
            break;
        case Step::Selected:
            break;
        case Step::Updated:
            step = Step::Idle;
            return false;
        case Step::Released: {
            layout = 0;
            step = Step::Idle;
            if (view.phase != Phase::Black) {
                page = 0;
                return false;
            }
            const U32 ui = memory.Read(regs[4] + 4).value_or(0);
            const U32 play =
                NativeInventory::Pointer(ui, 0x170) ? memory.Read(ui + 0x16c).value_or(0) : 0;
            const U32 main = memory.Read(GuestAddress::GameplayPagePointer).value_or(0);
            if (page != current || !NativeInventory::Pointer(main) ||
                !NativeInventory::Pointer(play, 0x140) ||
                (memory.Read(play + 0x13c).value_or(0) & 0xffff) != 0x402 ||
                memory.Read(regs[4] + 12) != 0) {
                prompt.FinishBlack();
                page = 0;
                return false;
            }

            // Let the menu manager close the active page and release its resources.
            returning_play = play;
            memory.Write(regs[4] + 12, main);
            step = Step::ResumePlay;
            return true;
        }
        case Step::ResumePlay: {
            const U32 main = memory.Read(GuestAddress::GameplayPagePointer).value_or(0);
            if (current == page && memory.Read(regs[4] + 12) == main)
                return true;
            const U32 ui = memory.Read(regs[4] + 4).value_or(0);
            if (current != main || !NativeInventory::Pointer(ui, 0x170) ||
                memory.Read(ui + 0x16c) != returning_play ||
                (memory.Read(returning_play + 0x13c).value_or(0) & 0xffff) != 0x402 ||
                !ClassicSaving::RequestTitle(memory, returning_play))
                prompt.FinishBlack();
            else
                ResetGameplayHud(memory);
            returning_play = page = 0;
            step = Step::Idle;
            return true;
        }
        }
        const U32 phase = (memory.Read(layout + 0x174).value_or(0) >> 8) & 255;
        // Match file select's faster entrance while the cursor keeps its native rhythm.
        const float speed = phase >= 1 && phase <= 3 ? 2.f : 1.f;
        fp[0] = std::bit_cast<U32>(speed / NativeMenuRate::TargetHz());
        Call(regs, Step::Updated, Tick, layout);
        return true;
    }

    template <class Memory>
    void Queue(Memory& memory, U32 manager, U32 screen) const {
        if (screen != 3 || !visible || !layout ||
            memory.Read(GuestAddress::CurrentPagePointer) != page ||
            memory.Read(layout) != NativeMenuRate::PopupVtable)
            return;
        // Last priority on the top screen, after all the pause-page layouts.
        const U32 queue = memory.Read(manager + 20).value_or(0);
        if (!NativeInventory::Pointer(queue, 0x848))
            return;
        const U32 count = memory.Read(queue + 0x840).value_or(32);
        const U32 total = memory.Read(queue + 0x844).value_or(512);
        if (count >= 32 || total >= 512)
            return;
        const U32 bucket = queue + 4 + 15 * 0x80;
        for (U32 i = 0; i < count; ++i)
            if (memory.Read(bucket + 4 * i) == layout)
                return;
        memory.Write(bucket + 4 * count, layout);
        memory.Write(queue + 0x840, count + 1);
        memory.Write(queue + 0x844, total + 1);
    }
};
} // namespace MM3D::PauseQuit
