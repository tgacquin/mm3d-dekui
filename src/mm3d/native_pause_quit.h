// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/classic_saving.h"
#include "mm3d/guest_addresses.h"
#include "mm3d/guest_layout.h"
#include "mm3d/native_popup.h"
#include "mm3d/ui_layout.h"

namespace MM3D::PauseQuit {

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
    return PopupWindow::Encode(language, warnings);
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
    U32 layout{}, page{}, returning_play{};
    PopupWindow::Message message;
    std::uint64_t generation{};
    bool visible{};

    template <class Memory, class Registers>
    void TextArgument(Memory& memory, Registers& regs) {
        if (step == Step::Bound)
            message.TextArgument(memory, regs);
        else
            regs[1] = regs[5]; // displaced MOV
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
        using namespace PopupWindow;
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
            if (PopupWindow::Phase(memory, layout) == 4) {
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
            if (!message.Prepare(memory, regs, layout, warning)) {
                prompt.Cancel();
                step = Step::Idle;
                return false;
            }
            Call(regs, Step::Bound, SetMessage, layout, EraseQuestion);
            return true;
        }
        case Step::Bound:
            if (!message.Finish(regs)) {
                prompt.Cancel();
                step = Step::Idle;
                return false;
            }
            Call(regs, Step::Configured, SetMode, layout, YesNo);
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
                NativeInventory::Pointer(ui, 0x170) ? memory.Read(ui + UiField::Game).value_or(0) : 0;
            const U32 main = memory.Read(GuestAddress::GameplayPagePointer).value_or(0);
            if (page != current || !NativeInventory::Pointer(main) ||
                !NativeInventory::Pointer(play, 0x140) ||
                (memory.Read(play + PlayField::StateWord).value_or(0) & 0xffff) != GameplayState ||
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
                memory.Read(ui + UiField::Game) != returning_play ||
                (memory.Read(returning_play + PlayField::StateWord).value_or(0) & 0xffff) !=
                    GameplayState ||
                !ClassicSaving::RequestTitle(memory, returning_play))
                prompt.FinishBlack();
            else
                ResetGameplayHud(memory);
            returning_play = page = 0;
            step = Step::Idle;
            return true;
        }
        }
        const U32 phase = PopupWindow::Phase(memory, layout);
        // Match file select's faster entrance while the cursor keeps its native rhythm.
        const float speed = phase >= 1 && phase <= 3 ? 2.f : 1.f;
        fp[0] = std::bit_cast<U32>(speed / NativeMenuRate::TargetHz());
        Call(regs, Step::Updated, Tick, layout);
        return true;
    }

    template <class Memory>
    void Queue(Memory& memory, U32 manager, U32 screen) const {
        if (visible && memory.Read(GuestAddress::CurrentPagePointer) == page)
            PopupWindow::Queue(memory, manager, screen, layout);
    }
};
} // namespace MM3D::PauseQuit
