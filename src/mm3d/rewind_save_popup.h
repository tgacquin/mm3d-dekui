// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/native_popup.h"

namespace MM3D::ClassicSaving {

// StateSotSave runs outside the pause and file-select pages. Its Calc owns
// the popup and pad, while StateEnding still owns the snapshot and disk I/O.
struct RewindPopup {
    using U32 = std::uint32_t;
    static constexpr U32 UpdateSite = 0x7d1b14;
    // Native PopupWindow's Complete mode uses NA_SE_SY_PIECE_OF_HEART (0x5ffa2c).
    static constexpr U32 SavedEffect = 0x0100078f;
    static constexpr U32 SavingText = 0x5728;
    static constexpr unsigned MinSavingFrames = 10; // visible time at 30 Hz

    static constexpr unsigned BlackFrames = 30; // One second of SotSave updates after release.

    enum class Step { Idle, Found, Created, Bound, Configured, Shown, Moved, Accepted, Cancelled,
                      Closing, Tick, Updated, Released, Failed };
    enum class Page { Question, Saving, Saved, Error, Closing };
    enum class Action { GuestCall, Wait, Write, Dawn, Fallback };

    U32 owner{}, layout{};
    Step step{};
    Page page{};
    bool classic{}, visible{}, yes{};
    unsigned saving_frames{}, black_frames{};
    PopupWindow::Message message;

    static constexpr PromptText::Entry Question{
        "Save your progress?", "Sauvegarder votre progression ?", "¿Guardar la partida?",
        "Spielstand speichern?", "Salvare i progressi?",
        {"セーブしますか？", "Salvar o progresso?", "Сохранить игру?", "Zapisać grę?",
         "؟ﻡﺪﻘﺘﻟﺍ ﻆﻔﺣ", "要保存进度吗？"}};
    static constexpr PromptText::Entry Saved{
        "Progress saved.", "Progression sauvegardée.", "Partida guardada.",
        "Spielstand gespeichert.", "Progressi salvati.",
        {"セーブしました。", "Progresso salvo.", "Игра сохранена.", "Gra zapisana.",
         ".ﻡﺪﻘﺘﻟﺍ ﻆﻔﺣ ﻢﺗ", "已保存进度。"}};
    static constexpr PromptText::Entry Error{
        "Could not confirm the save.", "Sauvegarde non confirmée.",
        "No se pudo confirmar el guardado.", "Speichern nicht bestätigt.",
        "Salvataggio non confermato.",
        {"セーブを確認できませんでした。", "Não foi possível confirmar\no salvamento.",
         "Сохранение не подтверждено.", "Nie potwierdzono zapisu.",
         ".ﻆﻔﺤﻟﺍ ﺪﻴﻛﺄﺗ ﺭﺬﻌﺗ", "无法确认是否保存成功。"}};

    template <class Memory>
    static bool Supported(Memory& memory) {
        using namespace PopupWindow;
        return NativeCodeMatches(memory) && memory.Read(Close) == 0xe92d4070 &&
               memory.Read(ShowMode) == 0xe92d4070 && memory.Read(0x5b924c) == SavingText &&
               memory.Read(0x5b8218) == 0x5729 && memory.Read(MenuSound::PlayEffect) == 0xe92d4010 &&
               NativeInventory::Pointer(memory.Read(LayoutManager + 0xc4).value_or(0), 0x48);
    }

    // Calc has already saved LR and keeps its state in r4. Each guest call
    // returns to this same hook, so consume input and advance time only at Idle.
    template <class Registers>
    Action Call(Registers& regs, Step next, U32 fn, U32 a, U32 b = 0, U32 c = 0) {
        step = next;
        regs[0] = a;
        regs[1] = b;
        regs[2] = c;
        regs[14] = UpdateSite;
        regs[15] = fn;
        return Action::GuestCall;
    }

    template <class Registers>
    Action Fail(Registers& regs) {
        visible = false;
        if (layout)
            return Call(regs, Step::Failed, PopupWindow::Release, PopupWindow::LayoutManager, layout);
        return Action::Fallback;
    }

    template <class Memory, class Registers>
    Action Show(Memory& memory, Registers& regs, Page next) {
        page = next;
        if (page == Page::Saving)
            return Call(regs, Step::Bound, PopupWindow::SetMessage, layout, SavingText);
        const auto& text = page == Page::Question ? Question : page == Page::Saved ? Saved : Error;
        if (!message.Prepare(memory, regs, layout,
                             PopupWindow::Encode(PromptText::Language(memory), text)))
            return Fail(regs);
        return Call(regs, Step::Bound, PopupWindow::SetMessage, layout, PopupWindow::EraseQuestion);
    }

    template <class Memory, class Registers>
    Action Update(Memory& memory, Registers& regs, U32& delta, U32 status, bool committed) {
        using namespace PopupWindow;
        using Cue = PauseQuit::Cue;
        const auto sound = [&](Step next, Cue cue) {
            return Call(regs, next, MenuSound::PlayEffect, static_cast<U32>(cue));
        };
        switch (step) {
        case Step::Idle: {
            if (!layout)
                return Call(regs, Step::Found, Find, LayoutManager + 4, ResourceName);
            const U32 phase = PopupWindow::Phase(memory, layout);
            if (page == Page::Closing && phase == 0) {
                visible = false;
                return Call(regs, Step::Released, Release, LayoutManager, layout);
            }
            if (phase != 4)
                break;
            // State::pad_state.input.new_buttons. Never carry held A across pages.
            const U32 pressed = memory.Read(owner + 0x34).value_or(0);
            constexpr U32 A = 1, B = 2, Right = 0x10000010, Left = 0x20000020;
            if (page == Page::Question) {
                if ((pressed & B) || ((pressed & A) && !yes))
                    return sound(Step::Cancelled, Cue::Back);
                if (pressed & A)
                    return sound(Step::Accepted, Cue::Decide);
                if ((pressed & (Left | Right)) && !(pressed & (yes ? Right : Left))) {
                    yes = !yes;
                    memory.Write(layout + 0x208, U32(yes));
                    return Call(regs, Step::Moved, SetCursor, layout, 1);
                }
                if (memory.Read(layout + 0x208) != U32(yes)) {
                    memory.Write(layout + 0x208, U32(yes));
                    return Call(regs, Step::Tick, SetCursor, layout, 1);
                }
            } else if (page == Page::Saving) {
                if (saving_frames < MinSavingFrames)
                    ++saving_frames;
                else if (status == 9)
                    return Show(memory, regs, committed ? Page::Saved : Page::Error);
            } else if (pressed & (A | B)) {
                return Call(regs, Step::Closing, Close, layout);
            }
            break;
        }
        case Step::Found:
            if (regs[0] >= 0xffff)
                return Action::Fallback;
            return Call(regs, Step::Created, Create, LayoutManager, regs[0], 0x30000);
        case Step::Created:
            layout = regs[0];
            if (!layout || !NativeInventory::LayoutNamed(memory, layout, "PopupWindow") ||
                memory.Read(layout) != NativeMenuRate::PopupVtable ||
                !memory.Read(layout + 0x178).value_or(0))
                return Fail(regs);
            return Show(memory, regs, classic ? Page::Saving : Page::Question);
        case Step::Bound:
            if (page == Page::Saving ? !regs[0] : !message.Finish(regs))
                return Fail(regs);
            return Call(regs, Step::Configured, SetMode, layout,
                        page == Page::Question ? YesNo : page == Page::Saving ? Saving : Complete);
        case Step::Configured:
            if (!visible)
                return Call(regs, Step::Shown, Open, layout, 0, page == Page::Question);
            return Call(regs, Step::Shown, ShowMode, layout);
        case Step::Shown:
            visible = true;
            if (page == Page::Saved)
                return Call(regs, Step::Tick, MenuSound::PlayEffect, SavedEffect);
            break;
        case Step::Moved:
            return sound(Step::Tick, Cue::Move);
        case Step::Accepted:
            return Show(memory, regs, Page::Saving);
        case Step::Cancelled:
            return Call(regs, Step::Closing, Close, layout);
        case Step::Closing:
            page = Page::Closing;
            break;
        case Step::Tick:
            break;
        case Step::Updated:
            step = Step::Idle;
            // Run exactly the original snapshot and writer states. Stop before
            // status 9 can play the credits fanfare and open its MessageWindow.
            if (page == Page::Saving && status < 9 && PopupWindow::Phase(memory, layout) == 4)
                return Action::Write;
            return Action::Wait;
        case Step::Released:
            layout = 0;
            // Keep the black SotSave backdrop without ticking the released
            // layout or re-entering the native save state machine.
            if (black_frames < BlackFrames) {
                ++black_frames;
                return Action::Wait;
            }
            return Action::Dawn;
        case Step::Failed:
            return Action::Fallback;
        }
        const U32 phase = PopupWindow::Phase(memory, layout);
        delta = std::bit_cast<U32>((phase >= 1 && phase <= 3 ? 2.f : 1.f) / 30.f);
        return Call(regs, Step::Updated, Tick, layout);
    }
};
} // namespace MM3D::ClassicSaving
