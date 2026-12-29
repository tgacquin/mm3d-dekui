// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/region.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <deque>
#include <limits>
#include <mutex>
#include <optional>
#include <string_view>

namespace MM3D::NameKeyboard {

struct Pose {
    float x = -6.4f, y = 16.4f, scale = .8f, cursor_x = 0.f, cursor_y = 0.f;
};
enum class Case { Lower, Caps, Shift };
enum class Command {
    Glyph,
    Alphabet,
    Accents,
    Caps,
    Shift,
    Okay,
    JapanTab,
    Voice,
    HalfVoice,
    Small,
    Space
};
constexpr std::u32string_view Hiragana = U"あいうえおかきくけこやゆ"
                                         U"さしすせそたちつてとよわ"
                                         U"なにぬねのはひふへほをん"
                                         U"まみむめもらりるれろー・";
static_assert(Hiragana.size() == 48);

// Use precomposed characters so a modifier never consumes a second name slot.
constexpr char16_t ModifyKana(char16_t ch, Command command) {
    if (command == Command::Voice && (ch == u'ウ' || ch == u'ヴ'))
        return ch == u'ウ' ? u'ヴ' : u'ウ';
    const int offset = ch >= u'ァ' && ch <= u'ン' ? 0x60 : 0;
    constexpr std::u16string_view plain = u"かきくけこさしすせそたちつてとはひふへほ";
    constexpr std::u16string_view voiced = u"がぎぐげござじずぜぞだぢづでどばびぶべぼ";
    constexpr std::u16string_view half = u"ぱぴぷぺぽ";
    constexpr std::u16string_view full = u"あいうえおつやゆよわ", small = u"ぁぃぅぇぉっゃゅょゎ";
    const char16_t c = ch - offset;
    if (command == Command::Small) {
        if (auto i = full.find(c); i != full.npos)
            return small[i] + offset;
        if (auto i = small.find(c); i != small.npos)
            return full[i] + offset;
    } else {
        const auto h = plain.size() - half.size();
        if (auto i = half.find(c); i != half.npos)
            return (command == Command::Voice ? voiced : plain)[h + i] + offset;
        const auto base = plain.find(c), marked = voiced.find(c);
        const auto i = std::min(base, marked);
        if (i == plain.npos)
            return ch;
        if (command == Command::Voice)
            return (i == base ? voiced : plain)[i] + offset;
        if (command == Command::HalfVoice && i >= h)
            return half[i - h] + offset;
    }
    return ch;
}

constexpr std::u32string_view Alphabet = U"abcdefghijklmnopqrstuvwxyz1234567890-=,./;'[] ";
constexpr std::u32string_view Shifted = U"ABCDEFGHIJKLMNOPQRSTUVWXYZ!@#$%^&*()_+<>?:\"[] ";
constexpr std::u32string_view Accented = U"àáâäæèéêëìíîïòóôöœùúûüçñßÀÁÂÄÆÈÉÊËÌÍÎÏÒÓÔÖŒÙÚÛÜÇÑ¡¿€¢£";
static_assert(Alphabet.size() == 46 && Shifted.size() == Alphabet.size() && Accented.size() == 54);
constexpr unsigned MaxKeys = 2 + Accented.size() + 1;

constexpr float Column(float index) {
    return 160 + (index - 5.5f) * 22 * (1 + 11.2f / 26);
}

constexpr float TabX(float x) {
    return 160 + (x - 160) * (1 + 11.2f / 26);
}

struct ModifierLayout {
    static constexpr float CapsWidth = 34.f, ShiftWidth = 36.f;
    unsigned language = 2;
    float caps = CapsWidth, shift = ShiftWidth;
};

struct Key {
    float x, y, width;
    Command command;
    char32_t glyph{};
    bool active = true;
};

constexpr unsigned MaxName = 8;
constexpr float FieldX = 111, CellWidth = 16;
// Outer bounds of the nine-piece shadow in keyboard-local units.
constexpr float Feather = 13.7f;
constexpr float Left = Column(0) - 11 - .4f + 6.9f - 40 - Feather,
                Right = Column(11) + 30 - .4f - 6.9f + 40 + Feather;
constexpr float Top = 50 - 13 + .6f + 6.9f - 57.4f - Feather,
                Bottom = 181 + 13 + .6f - 6.9f + 28.8f + Feather;

struct PromptBounds {
    float left = 0, top = 0, right = 0, bottom = 0;
};

struct View {
    ModifierLayout modifiers;
    PromptBounds prompts; // Native Select/Back bounds in top-screen layout units.
    std::array<char16_t, MaxName + 1> name{}; // Native UTF-16, always terminated.
    unsigned length = 0;
    float glow_time = 0, caret_time = 0;

    // CursorItemCollect's blink_frame_anim goes from 0 to 1 to 0 in 32 frames at 30 Hz.
    float Glow() const {
        return 1.f - std::abs(glow_time * (30.f / 16.f) - 1.f);
    }

    float CaretOpacity() const {
        return .5f + .5f * std::cos(caret_time * 6.2831853f);
    }

    bool saving = false;
    bool entering_detail = false;
    float popup_alpha = 1, button_alpha = 1;

    bool CanSave() const {
        return std::any_of(name.begin(), name.begin() + length,
                           [](char16_t ch) { return ch != u' '; });
    }

    // The SariaUI stone tracks start 100 ms apart and each lasts 16 frames at 60 Hz.
    static constexpr float StoneDuration = 16.f / 60.f, Stagger = .1f, KeyboardDuration = .2f;
    static constexpr float StonesGone = StoneDuration + 2 * Stagger;
    float entrance_time = 0, submit_time = 0;
    std::optional<float> return_time;
    static constexpr float FilePromptFadeDuration = .15f;
    float file_prompt_progress = 1.f;

    float FilePromptOpacity() const {
        return file_prompt_progress * file_prompt_progress * (3.f - 2.f * file_prompt_progress);
    }

    float KeyboardReturnDuration() const {
        return SlideIn() * KeyboardDuration;
    }

    float OffsetX(const Pose& pose, float width) const {
        const float origin = pose.x - 160 * pose.scale;
        const float right_travel =
            std::max(400.f, width * .5f - origin -
                                std::min(Left, Column(0) + pose.cursor_x - 72) * pose.scale);
        const float left_travel =
            std::max(400.f, width * .5f + origin +
                                std::max(Right, Column(11) + pose.cursor_x + 72) * pose.scale);
        const float travel = std::max(right_travel, left_travel);
        const auto remaining = [](float progress) {
            const float t = 1.f - std::clamp(progress, 0.f, 1.f);
            return t * t * t;
        };
        const float initial = travel * remaining(SlideIn());
        if (return_time) {
            const float duration = KeyboardReturnDuration();
            if (duration <= 0)
                return travel;
            return std::lerp(travel, initial, remaining(*return_time / duration));
        }
        if (!saving)
            return initial;
        return (initial + travel) * remaining(submit_time / KeyboardDuration) - travel;
    }

    void AdvanceSubmit(float seconds) {
        submit_time = std::min(KeyboardDuration, submit_time + seconds);
        fade = submit_time < KeyboardDuration ? 1.f : 0.f;
        const float t = 1.f - submit_time / KeyboardDuration;
        button_alpha = t * t * (3.f - 2.f * t);
    }

    bool from_file_list = false;

    float StoneExit(unsigned slot, float ease) const {
        if (!from_file_list || entering_detail)
            return 0.f;
        if (return_time) {
            const float t = std::clamp((*return_time - KeyboardReturnDuration() - slot * Stagger) /
                                           StoneDuration,
                                       0.f, 1.f);
            return std::pow(1.f - t, 1.f + ease);
        }
        const float t = std::clamp((entrance_time - slot * Stagger) / StoneDuration, 0.f, 1.f);
        return 1.f - std::pow(1.f - t, 1.f + ease);
    }

    float SlideIn() const {
        return from_file_list
                   ? std::clamp((entrance_time - StonesGone) / KeyboardDuration, 0.f, 1.f)
                   : 1.f;
    }

    float fade = 0;
    bool accented = false;
    Case letter_case = Case::Lower;
    unsigned focus = 2;
    std::array<float, MaxKeys> growth{};
    bool japanese = false;
    unsigned japan_page = 0; // Hiragana, katakana, Latin.

    bool Kana() const {
        return japanese && japan_page < 2;
    }

    unsigned Count() const {
        if (japanese)
            return 3 + (Kana() ? Hiragana.size() + 4 : Alphabet.size() + 2) + 1;
        return accented ? MaxKeys : 2 + Alphabet.size() + 3;
    }

    Key At(unsigned i) const {
        if (japanese && i < 3)
            return {34.f + 126 * i, 50, 112, Command::JapanTab, 0, i == japan_page};
        if (i == 0)
            return {TabX(94), 50, 128, Command::Alphabet, 0, !accented};
        if (i == 1)
            return {TabX(225), 50, 130, Command::Accents, 0, accented};
        if (i + 1 == Count())
            return {Column(11), 181, 60, Command::Okay, 0, CanSave()};
        i -= japanese ? 3 : 2;
        if (Kana()) {
            if (i < Hiragana.size()) {
                auto ch = Hiragana[i];
                if (japan_page == 1 && ch <= U'ん')
                    ch += 0x60;
                return {Column(i % 12), 77.f + 26 * (i / 12), 22, Command::Glyph, ch};
            }

            constexpr std::array commands{Command::Voice, Command::HalfVoice, Command::Small,
                                          Command::Space};
            const auto n = i - Hiragana.size();
            const auto cmd = commands[n];
            const bool active =
                cmd == Command::Space
                    ? length < MaxName
                    : length && ModifyKana(name[length - 1], cmd) != name[length - 1];
            return {Column(.6f + 2.5f * n), 181, 64, cmd, 0, active};
        }
        const float extra_caps = modifiers.caps - ModifierLayout::CapsWidth;
        if (!accented && i == Alphabet.size())
            return {Column(0) + 12 + extra_caps * .5f, 181, modifiers.caps, Command::Caps, 0,
                    letter_case == Case::Caps};
        if (!accented && i == Alphabet.size() + 1)
            return {Column(2) + extra_caps + (modifiers.shift - ModifierLayout::ShiftWidth) * .5f,
                    181,
                    modifiers.shift,
                    Command::Shift,
                    0,
                    letter_case == Case::Shift};
        char32_t ch = accented                     ? Accented[i]
                      : letter_case == Case::Shift ? Shifted[i]
                                                   : Alphabet[i];
        if (!accented && letter_case == Case::Caps && ch >= U'a' && ch <= U'z')
            ch -= 32;
        return {Column(i % 12), 77.f + 26 * (i / 12), 22, Command::Glyph, ch};
    }

    float Opacity() const {
        return fade * fade * (3 - 2 * fade);
    }
};

// Native MM3D file-select sequence IDs.
enum class Cue : std::uint32_t {
    Silent = 0,
    Cursor = 0x010007a5,
    Keypress = 0x010007a6,
    Back = 0x010007a8,
    PageSwitch = 0x0100076c,
    Error = 0x010007a9
};

struct Keyboard {
    View view;
    std::uint32_t owner = 0;
    unsigned slot = 0;

    enum Phase {
        Editing,
        Cancel,
        Submit,
        AwaitApplet,
        NativeSave,
        FadePopup,
        RestoreHeader,
        RestoreSlot,
        RefreshDetail,
        OpenDetail,
        EnterDetail
    } phase = Editing;

    std::deque<Cue> cues;

    void Focus(unsigned key) {
        if (view.focus != key)
            cues.push_back(Cue::Cursor);
        view.focus = key;
    }

    void Navigate(unsigned direction) {
        const Key current = view.At(view.focus);
        const bool horizontal = direction & 0x30;
        const float sign = direction & (horizontal ? 0x10 : 0x80) ? 1.f : -1.f;
        float best = std::numeric_limits<float>::infinity(), wrap_best = best;
        unsigned next = view.focus, wrap = view.focus;
        for (unsigned i = 0; i < view.Count(); ++i) {
            if (i == view.focus || i == (view.japanese ? view.japan_page : view.accented ? 1u : 0u))
                continue;
            const Key k = view.At(i);
            const float pos = horizontal ? k.x : k.y;
            const float along = (pos - (horizontal ? current.x : current.y)) * sign;
            const float cross = std::abs(horizontal ? k.y - current.y : k.x - current.x);
            if (horizontal && cross > .1f)
                continue;
            const float score = along * 1000 + cross, wrapped = pos * sign * 1000 + cross;
            if (along > .1f && score < best) {
                best = score;
                next = i;
            }
            if (wrapped < wrap_best) {
                wrap_best = wrapped;
                wrap = i;
            }
        }
        Focus(next == view.focus ? wrap : next);
    }

    void JapanPage(unsigned page) {
        const auto previous = view.At(view.focus).command;
        view.japan_page = page;
        view.letter_case = Case::Lower;
        if (previous == Command::Okay)
            view.focus = view.Count() - 1;
        else if (previous != Command::Glyph || view.At(view.focus).command != Command::Glyph)
            view.focus = 3;
        view.growth = {};
        cues.push_back(Cue::PageSwitch);
    }

    void Page(bool backward = false) {
        if (view.japanese)
            return JapanPage((view.japan_page + (backward ? 2 : 1)) % 3);
        const auto previous = view.At(view.focus).command;
        cues.push_back(Cue::PageSwitch); // NA_SE_SY_WIN_OPEN, also used on the OoT3D keyboard.
        view.accented = !view.accented;
        if (previous == Command::Alphabet || previous == Command::Accents)
            view.focus = view.accented ? 0 : 1;
        else if (previous == Command::Okay)
            view.focus = view.Count() - 1;
        else if (previous != Command::Glyph ||
                 (!view.accented && view.focus >= 2 + Alphabet.size()))
            view.focus = 2;
        view.growth = {};
    }

    void Activate() {
        const auto command = view.At(view.focus).command;
        if (command == Command::Caps || command == Command::Shift)
            cues.push_back(Cue::Keypress);
        switch (command) {
        case Command::Alphabet:
        case Command::Accents:
            Page();
            break;
        case Command::Caps:
            view.letter_case = view.letter_case == Case::Caps ? Case::Lower : Case::Caps;
            view.growth = {};
            break;
        case Command::Shift:
            view.letter_case = view.letter_case == Case::Shift ? Case::Lower : Case::Shift;
            view.growth = {};
            break;
        case Command::Okay:
            if (view.CanSave()) {
                phase = Submit;
                view.saving = true;
                view.popup_alpha = 0; // The native Saving popup supplies the OK cue.
            } else
                cues.push_back(Cue::Error);
            break;
        case Command::JapanTab:
            JapanPage(view.focus);
            break;
        case Command::Voice:
        case Command::HalfVoice:
        case Command::Small:
            if (!view.At(view.focus).active) {
                cues.push_back(Cue::Error);
                break;
            }
            view.name[view.length - 1] = ModifyKana(view.name[view.length - 1], command);
            view.caret_time = 0;
            cues.push_back(Cue::Keypress);
            break;
        case Command::Space:
        case Command::Glyph:
            if (view.length == MaxName) {
                cues.push_back(Cue::Error);
                break;
            }
            const auto ch = command == Command::Space ? U' ' : view.At(view.focus).glyph;
            view.name[view.length++] = static_cast<char16_t>(ch);
            view.name[view.length] = 0;
            view.caret_time = 0;
            cues.push_back(Cue::Keypress);
            if (view.letter_case == Case::Shift && !view.accented) {
                view.letter_case = Case::Lower;
                view.growth = {};
            }
            break;
        }
    }

    void Tick(unsigned pressed, unsigned repeat, float seconds) {
        view.glow_time = std::fmod(view.glow_time + seconds, 32.f / 30.f);
        view.caret_time = std::fmod(view.caret_time + seconds, 1.f);
        const bool continuing_return = phase == Cancel;
        if (phase == Editing && view.SlideIn() > 0) {
            const unsigned directions = pressed | repeat;
            const unsigned direction = (directions | (directions >> 24)) & 0xf0;
            if (pressed & 2) {
                if (!view.length) {
                    phase = Cancel;
                    view.return_time = 0.f;
                    cues.push_back(Cue::Back);
                } else {
                    view.name[--view.length] = 0;
                    view.caret_time = 0;
                    cues.push_back(Cue::Keypress);
                }
            } else if (pressed & 0x300)
                Page(pressed & 0x200);
            else if (direction)
                Navigate(direction);
            else if (pressed & 1) {
                Activate();
            }
        }
        if (view.from_file_list) {
            const float step = seconds / View::FilePromptFadeDuration;
            view.file_prompt_progress =
                std::clamp(view.file_prompt_progress + (phase == Cancel ? step : -step), 0.f, 1.f);
        }
        if (continuing_return) {
            const float elapsed = (*view.return_time += seconds);
            const float duration = view.KeyboardReturnDuration();
            view.fade = elapsed < duration ? 1.f : 0.f;
            if (elapsed >= duration + View::StonesGone)
                *this = {};
            return;
        }
        if (phase == Editing && view.from_file_list) {
            view.entrance_time =
                std::min(view.entrance_time + seconds, View::StonesGone + View::KeyboardDuration);
            view.fade = view.SlideIn() > 0 ? 1.f : 0.f;
        } else if (phase == Submit)
            view.AdvanceSubmit(seconds);
        else if (phase == Editing)
            view.fade = std::min(1.f, view.fade + 5.f * seconds);

        for (unsigned i = 0; i < view.Count(); ++i)
            view.growth[i] =
                std::clamp(view.growth[i] + (i == view.focus ? 10.f : -10.f) * seconds, 0.f, 1.f);
    }
};

// Guest input and Vulkan composition run on different threads.
inline std::mutex mutex;
inline Keyboard keyboard;
inline ModifierLayout modifier_layout;
inline std::atomic_bool ready{false};

inline void SetModifierLayout(ModifierLayout layout) {
    std::scoped_lock lock(mutex);
    keyboard.view.modifiers = modifier_layout = layout;
}

inline void Reset() {
    std::scoped_lock lock(mutex);
    keyboard = {};
}

inline View Snapshot() {
    std::scoped_lock lock(mutex);
    return keyboard.view;
}

inline bool Open(std::uint32_t owner, unsigned slot) {
    std::scoped_lock lock(mutex);
    if (!ready.load() || slot >= 3)
        return false;
    keyboard = {};
    keyboard.owner = owner;
    keyboard.slot = slot;
    keyboard.view.modifiers = modifier_layout;
    keyboard.view.from_file_list = true;
    keyboard.view.japanese = Region::active_title.load() == Region::Japan;
    if (keyboard.view.japanese)
        keyboard.view.focus = 3;
    const std::u16string_view initial = keyboard.view.japanese ? u"リンク" : u"Link";
    std::copy(initial.begin(), initial.end(), keyboard.view.name.begin());
    keyboard.view.length = initial.size();
    return true;
}

enum class Action {
    None,
    SubmitName,
    ClosePopup,
    ShowHeader,
    FocusSlot,
    RefreshSelection,
    SelectFile
};

struct InputResult {
    Cue cue = Cue::Silent;
    Action action = Action::None;
    unsigned slot = 0;
};

template <class Memory>
bool SaveCompleted(std::uint32_t owner, Memory& memory) {
    std::scoped_lock lock(mutex);
    if (keyboard.owner != owner || keyboard.phase != Keyboard::NativeSave ||
        memory.Read32(owner + 0x5c0) != keyboard.slot ||
        (memory.Read32(owner + 0x5bc) & 0xffff) != 0x0404 ||
        !(memory.Read32(owner + 0x5d8) & (0xffu << (8 * keyboard.slot))))
        return false;
    keyboard.phase = Keyboard::FadePopup;
    return true;
}

// Called after the native browse handler has saved its registers and allocated
// its stack frame. Reuse its populated-stone tracks and its regular B return.
inline Action SelectionAction(std::uint32_t owner, unsigned slot) {
    std::scoped_lock lock(mutex);
    if (keyboard.owner != owner || keyboard.slot != slot)
        return Action::None;
    if (keyboard.phase == Keyboard::OpenDetail)
        return Action::RefreshSelection;
    if (keyboard.phase == Keyboard::EnterDetail && !keyboard.view.entering_detail) {
        keyboard.view.entering_detail = true;
        return Action::SelectFile;
    }
    return Action::None;
}

template <class Memory>
std::optional<InputResult> Update(std::uint32_t owner, Memory& memory, std::uint32_t pad,
                                  unsigned hz) {
    std::scoped_lock lock(mutex);
    if (!keyboard.owner)
        return {};
    if (keyboard.owner != owner || (!ready.load() && !keyboard.view.saving)) {
        keyboard = {};
        return {};
    }
    const float step = 1.f / (.15f * hz);
    const auto action = [&](Action a) { return InputResult{Cue::Silent, a, keyboard.slot}; };
    if (keyboard.view.saving) {
        if (keyboard.phase != Keyboard::EnterDetail)
            keyboard.view.AdvanceSubmit(1.f / hz);
    }
    switch (keyboard.phase) {
    case Keyboard::NativeSave: {
        keyboard.view.popup_alpha = std::min(1.f, keyboard.view.popup_alpha + 2 * step);
        // Let state 4 poll the actual save job, including its popup opening.
        const auto states = memory.Read32(owner + 0x5bc);
        if ((states & 255) != 4 && ((states >> 8) & 255) != 4)
            keyboard = {};
        return {};
    }
    case Keyboard::FadePopup:
        keyboard.view.popup_alpha = std::max(0.f, keyboard.view.popup_alpha - step);
        if (keyboard.view.popup_alpha > 0)
            return InputResult{};
        keyboard.phase = Keyboard::RestoreHeader;
        return action(Action::ClosePopup);
    case Keyboard::RestoreHeader:
        keyboard.phase = Keyboard::RestoreSlot;
        return action(Action::ShowHeader);
    case Keyboard::RestoreSlot:
        keyboard.phase = Keyboard::RefreshDetail;
        return action(Action::FocusSlot);
    case Keyboard::RefreshDetail:
        keyboard.phase = Keyboard::OpenDetail;
        return action(Action::RefreshSelection);
    case Keyboard::OpenDetail:
        if (memory.Read32(memory.Read32(owner + 0x30) + 0x174) & 0xff00)
            return InputResult{};
        keyboard.phase = Keyboard::EnterDetail;
        return action(Action::SelectFile);
    case Keyboard::EnterDetail: {
        const auto states = memory.Read32(owner + 0x5bc);
        keyboard.view.button_alpha = std::min(1.f, keyboard.view.button_alpha + step);
        if (((states >> 8) & 255) != 1 ||
            ((states & 255) == 1 && keyboard.view.button_alpha == 1.f))
            keyboard = {};
        return {}; // The native dispatcher commits state 1 after its entrance finishes.
    }
    default:
        break;
    }
    keyboard.Tick(memory.Read32(pad + 0x34), memory.Read32(pad + 0x8c), 1.f / hz);
    if (!keyboard.cues.empty()) {
        const auto cue = keyboard.cues.front();
        keyboard.cues.pop_front();
        return InputResult{cue};
    }
    if (keyboard.phase == Keyboard::Submit) {
        const auto slot = keyboard.slot;
        if (memory.Read32(owner + 0x5c8) != slot ||
            (memory.Read32(owner + 0x5d8) & (0xffu << (8 * slot)))) {
            keyboard = {};
            return InputResult{};
        }

        // Latch the empty stone as the game's normal choice handler does.
        memory.Write32(owner + 0x5c0, slot);
        memory.Write32(owner + 0x5c8, 0);
        keyboard.view.popup_alpha = std::min(1.f, 2 * step);
        keyboard.phase = Keyboard::AwaitApplet;
        return action(Action::SubmitName);
    }
    return InputResult{};
}

// Supply the same dual-button result and UTF-16 buffer as swkbd. Only the
// file-name call from the matching owner and empty stone can consume a draft.
template <class Memory, class Registers>
bool FinishApplet(Memory& memory, const Registers& regs) {
    std::scoped_lock lock(mutex);
    if (keyboard.owner != regs[4] || keyboard.phase != Keyboard::AwaitApplet)
        return false;
    const auto& v = keyboard.view;
    const auto slot = keyboard.slot, config = regs[1], buffer = regs[2];
    const bool accept = memory.Read32(regs[4] + 0x5c0) == slot &&
                        !(memory.Read32(regs[4] + 0x5d8) & (0xffu << (8 * slot))) && v.CanSave() &&
                        buffer && regs[3] >= (v.length + 1) * sizeof(char16_t) &&
                        memory.Read32OrNullopt(buffer) &&
                        memory.Read32OrNullopt(buffer + ((2 * v.length) & ~3u));
    if (accept)
        for (unsigned i = 0; i <= v.length; ++i)
            memory.Write16(buffer + 2 * i, v.name[i]);
    memory.Write32(config + 0x138, accept ? 2 : 1); // D1Click1 (OK) or D1Click0 (Cancel).
    memory.Write32(config + 0x144, 0);
    memory.Write16(config + 0x148, accept ? v.length : 0);
    if (accept)
        keyboard.phase = Keyboard::NativeSave;
    else
        keyboard = {};
    return true;
}
} // namespace MM3D::NameKeyboard
