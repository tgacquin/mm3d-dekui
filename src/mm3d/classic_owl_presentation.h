// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include <bit>
#include <optional>
#include <span>
#include <vector>
#include "mm3d/classic_saving.h"
#include "mm3d/guest_addresses.h"
#include "mm3d/prompt_text.h"
#include "mm3d/single_screen_text_data.h"
#include "mm3d/classic_owl_text_data.h"
#include "mm3d/ui_layout.h"

namespace MM3D::ClassicSaving {

// Native message objects for the five-page classic owl prompt.
struct OwlPresentation {
    using U32 = std::uint32_t;
    U32 window = 0, context = 0, choice_engine = 0;
    unsigned frames = 0;

    struct Label {
        U32 ptr = 0;
        std::string bytes;
    } yes, no;

    std::u32string choice_glyphs;
    unsigned yes_glyphs = 0;

    static bool Pointer(U32 p) {
        return p >= 0x100000 && p < 0x40000000;
    }

    template <class Memory>
    static unsigned Byte(Memory& memory, U32 p) {
        return (memory.Read(p & ~3u).value_or(0) >> ((p & 3) * 8)) & 255;
    }

    template <class Memory>
    static void Byte(Memory& memory, U32 p, unsigned value) {
        auto w = memory.Read(p & ~3u);
        if (!w)
            return;
        unsigned shift = (p & 3) * 8;
        memory.Write(p & ~3u, (*w & ~(255u << shift)) | ((value & 255) << shift));
    }

    template <class Memory>
    static U32 FinalWindow(Memory& memory) {
        auto p = memory.Read(
            GuestAddress::MessageWindowPointer); // MessageMgr::Instance().message_window
        if (!enabled || !p || !Pointer(*p) || memory.Read(*p + MessageField::Id) != 0xc01 ||
            memory.Read(*p + MessageField::PageIndex) != SingleScreenText::ClassicOwlPageCount - 1 ||
            memory.Read(*p + 0x408) != SingleScreenText::ClassicOwlPageCount)
            return 0;
        return *p;
    }

    template <class Memory>
    void Reveal(Memory& memory, U32 engine) {
        const U32 w = FinalWindow(memory);
        if (!w || engine != w + 0x368)
            return;
        memory.Write(engine + 0x10, std::bit_cast<U32>(0.90f));
    }

    template <class Memory>
    void FinishReveal(Memory& memory, U32 engine) {
        // Run at the native end-of-page decision, not the next update: native
        // code can consume the last character AND close in the same update.
        const U32 w = FinalWindow(memory);
        if (w && engine == w + 0x368 && choice_engine == engine) {
            Byte(memory, engine + 0x53, 1);
            choice_engine = 0;
        }
    }

    template <class Memory>
    bool Choice(Memory& memory, U32 engine) {
        const U32 w = FinalWindow(memory);
        if (!w || engine != w + 0x368)
            return false;
        Byte(memory, engine + 0x53, 0);
        Byte(memory, engine + 0x58, 0);
        choice_engine = engine;
        return true;
    }

    template <class Memory>
    static void LabelText(Memory& memory, const Label& label, bool visible) {
        for (unsigned i = 0; i < label.bytes.size(); ++i)
            Byte(memory, label.ptr + i, visible ? static_cast<unsigned char>(label.bytes[i]) : ' ');
    }

    template <class Memory>
    bool Confirm(Memory& memory, U32 ctx) {
        const U32 w = FinalWindow(memory);
        if (!w || memory.Read(w + MessageField::Game) != ctx ||
            memory.Read(w + MessageField::SelectedRow) != 0)
            return false;
        // The native parser owns copied text spans. Keep their length/layout
        // unchanged; only the two exact final-page labels may be hidden.
        // MessageSet + 0x28/0x2c (MessageMgr + 0x38).
        auto list = memory.Read(0x6b3758), count = memory.Read(0x6b375c);
        if (!list || !count || !Pointer(*list) || *count > 256)
            return false;

        struct Choices {
            std::string_view yes, no;
        };

        static constexpr std::array choices{
            Choices{"Yes", "No"},  Choices{"Oui", "Non"},    Choices{"Sí", "No"},
            Choices{"Ja", "Nein"}, Choices{"Sì", "No"},      Choices{"Sim", "Não"},
            Choices{"Да", "Нет"},  Choices{"Tak", "Nie"},    Choices{"ﻢﻌﻧ", "ﻻ"},
            Choices{"是", "否"},   Choices{"はい", "いいえ"}};
        const bool japanese = Region::active_title == Region::Japan;
        const bool localized = FanText::Current() || japanese;
        static const auto jp_yes = PromptText::JapaneseSpan("はい");
        static const auto jp_no = PromptText::JapaneseSpan("いいえ");
        const auto allowed = std::span{choices}.first(localized ? choices.size() : 5);
        Label y, n;
        for (U32 i = 0; i < *count; ++i) {
            auto obj = memory.Read(*list + 4 * i);
            if (!obj || !Pointer(*obj) || memory.Read(*obj) != 0x63d4fc)
                continue;
            auto ptr = memory.Read(*obj + 8), size = memory.Read(*obj + 12);
            if (!ptr || !size || !Pointer(*ptr) || *size < 2 || *size > (localized ? 9u : 4u))
                continue;
            Label label{*ptr, {}};
            for (U32 j = 0; j < *size; ++j)
                label.bytes.push_back(static_cast<char>(Byte(memory, *ptr + j)));
            if (japanese && label.bytes == jp_yes) {
                y = label;
                continue;
            }
            if (japanese && label.bytes == jp_no) {
                n = label;
                continue;
            }
            for (const auto& pair : allowed) {
                if (label.bytes == pair.yes) {
                    y = label;
                    break;
                }
                if (label.bytes == pair.no) {
                    n = label;
                    break;
                }
            }
        }
        for (const auto& pair : allowed) {
            const bool wide =
                japanese && pair.yes == "はい" && y.bytes == jp_yes && n.bytes == jp_no;
            if (!wide && (y.bytes != pair.yes || n.bytes != pair.no))
                continue;
            // Use the accepted pair for the draw too. UTF-8 byte counts differ
            // from the native glyph count for both Spanish Sí and Italian Sì.
            choice_glyphs = PromptText::Codes(pair.yes);
            yes_glyphs = static_cast<unsigned>(choice_glyphs.size());
            choice_glyphs += PromptText::Codes(pair.no);
            yes = y;
            no = n;
            window = w;
            context = ctx;
            frames = 0;
            choice_engine = 0;
            owl_draw_status = 0;
            exit_world_black_drawn = false;
            return true;
        }
        return false;
    }

    template <class Memory>
    void Tick(Memory& memory) {
        if (!window)
            return;
        ++frames;
        // Keep the fully revealed choice page drawable. State zero means
        // inactive, not "visible but frozen". Freeze updates at the reveal
        // hook instead, leaving the native completed-page states intact.
        memory.Write(window + MessageField::Phase, 9);
        Byte(memory, window + 0x3b8, 5);
        memory.Write(window + MessageField::SelectedRow, 0);
        // Choice visibility is scoped to the cached glyph draw, not the
        // already-parsed source strings (see classic_owl_draw.h).
        auto arrow = memory.Read(window + 0x318);
        if (arrow && Pointer(*arrow)) {
            auto flags = memory.Read(*arrow + 0x84), dirty = memory.Read(*arrow + 0x88);
            if (flags && dirty) {
                memory.Write(*arrow + 0x84, (*flags & ~1u) | 0x20000u);
                memory.Write(*arrow + 0x88, *dirty & ~0x20000u);
            }
        }
    }

    template <class Memory>
    void Reset(Memory& memory, bool cancel_fade = true) {
        if (window) {
            LabelText(memory, yes, true);
            LabelText(memory, no, true);
            if (cancel_fade) {
                exit_fade = ExitFade::Idle;
                exit_world_alpha = 0.f;
                exit_world_black_drawn = false;
                exit_black_rendered = false;
            }
        }
        window = context = choice_engine = frames = 0;
        yes = {};
        no = {};
        choice_glyphs.clear();
        yes_glyphs = 0;
    }
};
} // namespace MM3D::ClassicSaving
