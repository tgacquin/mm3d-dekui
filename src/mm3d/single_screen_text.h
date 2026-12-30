// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/region.h"
#include "mm3d/owl_sword_text.h"
#include <optional>
#include <atomic>
#include <vector>
#include "mm3d/single_screen_text_data.h"
#include "mm3d/stick_controls.h"
#include "mm3d/european_english_text.h"
#include "mm3d/single_screen_localized_data.h"
#include "mm3d/classic_owl_text_data.h"
#include "mm3d/classic_saving.h"
#include "mm3d/classic_owl_return_text.h"
#include "mm3d/classic_localized_text.h"
#include "mm3d/translation.h"
#include "mm3d/classic_double_time.h"
#include "mm3d/european_dialogue.h"
#include "mm3d/control_swap_text.h"

namespace MM3D::SingleScreenText {

inline std::atomic_bool enabled{true};
using U32 = std::uint32_t;
constexpr U32 PC = 0x7d1498, Word = 0xe5903004, SVC = 0xfffe90;

inline U32 Instruction(U32 pc, U32 word) {
    return pc == PC && word == Word ? 0xef000000 | SVC : word;
}

template <class Memory>
bool CodeMatches(Memory& memory) {
    // Restoration's MessageData::Get implementation; retain the outer Odolwa
    // message remap and the original lookup, attributes and language handling.
    constexpr std::array<U32, 8> words{Word,       0xe92d47f0, 0xe593e008, 0xe25ee001,
                                       0x4a000051, 0xe1a06000, 0xe3a04000, 0xe5905008};
    for (unsigned i = 0; i < words.size(); ++i)
        if (memory.Read(PC + i * 4) != words[i])
            return false;
    return memory.Read(0x7d07a4) == 0xea00033bu && memory.Read(0x7d079c) == 0xe1510003u;
}

inline bool Pointer(U32 p, U32 n = 4) {
    return p >= 0x100000 && n <= 0x1000000 && p <= 0x40000000 - n;
}

template <class Memory>
bool Apply(Memory& memory, U32 self, U32 id) {
    const bool waterfall = id == OwlSword::WaterfallId;
    if (Translation::Owns(memory, self)) {
        if (waterfall)
            return Translation::Apply(memory, self, id, Translation::Kind::Owl,
                                      OwlSword::enabled.load() ? 1 : 0);
        if (id == 0x1b94)
            return Translation::Apply(memory, self, id, Translation::Kind::Controls,
                                      ClassicDoubleTime::enabled ? 1 : 0);
        if (id == 0xc01)
            return Translation::Apply(memory, self, id, Translation::Kind::Owl,
                                      ClassicSaving::resume_text_active.load() ? 2
                                      : ClassicSaving::enabled.load()          ? 1
                                                                               : 0);
        return Translation::Apply(memory, self, id, Translation::Kind::Controls,
                                  enabled.load() ? (StickControls::enabled.load() ? 2 : 1) : 0);
    }

    bool active = enabled.load();
    bool return_notice = false;
    Replacement localized{};
    auto return_text = ClassicOwlReturnText;
    auto return_hash = ClassicOwlReturnHash;
    const Replacement* replacement = nullptr;
    for (const auto& r : Replacements)
        if (r.id == id) {
            replacement = &r;
            break;
        }
    if (id == 0x0c01) {
        replacement = &ClassicOwlReplacements[0];
        return_notice = ClassicSaving::resume_text_active.load();
        active = ClassicSaving::enabled.load();
    }
    const bool notebook = id == 0x0050 || id == 0x0737 || id == 0x1796;
    const bool camera = id == 0x170d;
    const bool pickup = id == 0x004c;
    const bool inline_button = camera || pickup;
    if ((!replacement && !notebook && !inline_button && !waterfall) || !Pointer(self, 20))
        return false;
    auto base = memory.Read(self + 4), entries = memory.Read(self + 8),
         size = memory.Read(self + 12), stride = memory.Read(self + 16);
    if (!base || !entries || !size || stride != 20 || !Pointer(*base, 16) || *size < 16 ||
        *size > 0x1000000 || !Pointer(*base, *size) || *entries != *base + 16 ||
        memory.Read(*base) != 0x47534d47u || memory.Read(*base + 4) != 1 ||
        !memory.Read(*base + 12))
        return false;
    const auto archive = *memory.Read(*base + 12);
    const auto language = Region::TextLanguage(archive);
    if (!waterfall && (archive == 1 ||
        (!inline_button && (archive == 32 || archive == 64 || archive == 128 || archive == 256)))) {
        if (id == 0xc01)
            return EuropeanDialogue::Select(memory, self, id, 3,
                                            return_notice ? 2
                                            : active      ? 1
                                                          : 0);
        const unsigned layout = active ? (StickControls::enabled.load() ? 2 : 1) : 0;
        return EuropeanDialogue::Select(memory, self, id, 12, 4 * layout + ControlSwap::TextMode());
    }
    if (archive == 0x10)
        for (const auto& row : EuropeanEnglishOverrides)
            if (row.id == id)
                replacement = &row;
    if (!waterfall && language != 2 && !notebook && !inline_button) {
        if (id == 0xc01) {
            const ClassicLocalizedText::Dialogue* dialogue = nullptr;
            for (const auto& d : ClassicLocalizedText::Dialogues)
                if (d.language == language)
                    dialogue = &d;
            if (!dialogue)
                return false;
            localized = {0xc01,
                         U32(dialogue->original.size()),
                         dialogue->original_hash,
                         dialogue->classic,
                         dialogue->original,
                         dialogue->classic_hash};
            replacement = &localized;
            return_text = dialogue->returned;
            return_hash = dialogue->return_hash;
        } else {
            replacement = nullptr;
            if (language == 4)
                for (const auto& r : FrenchReplacements)
                    if (r.id == id) {
                        replacement = &r;
                        break;
                    }
            if (language == 8)
                for (const auto& r : SpanishReplacements)
                    if (r.id == id) {
                        replacement = &r;
                        break;
                    }
            if (!replacement)
                return false;
        }
    }
    const ControlSwap::MessageButton* binding = nullptr;
    if (inline_button) {
        const auto& recipes =
            pickup ? ControlSwap::OcarinaPickupButtons : ControlSwap::CameraButtons;
        for (const auto& b : recipes)
            if (b.archive == archive)
                binding = &b;
        if (!binding)
            return false;
    }
    const ControlSwap::NotebookButton* recipe = nullptr;
    if (notebook) {
        for (const auto& b : ControlSwap::NotebookButtons)
            if (b.language == language && b.id == id)
                recipe = &b;
        if (!recipe)
            return false;
    }
    const Replacement* stick = nullptr;
    if (language == 2)
        for (const auto& r : StickReplacements)
            if (r.id == id)
                stick = &r;
    if (language == 4)
        for (const auto& r : StickFrenchReplacements)
            if (r.id == id)
                stick = &r;
    if (language == 8)
        for (const auto& r : StickSpanishReplacements)
            if (r.id == id)
                stick = &r;
    if (archive == 0x10)
        for (const auto& row : EuropeanEnglishStickOverrides)
            if (row.id == id)
                stick = &row;
    if (stick && (stick->size != replacement->size || stick->hash != replacement->hash))
        return false;
    const auto* selected = stick && StickControls::enabled.load() ? stick : replacement;
    auto count = memory.Read(*base + 8);
    if (!count || !*count || *count > 20000 || 16 + *count * 20 > *size)
        return false;
    U32 lo = 0, hi = *count;
    while (lo < hi) {
        const U32 mid = lo + (hi - lo) / 2, entry = *entries + mid * 20;
        auto key = memory.Read(entry);
        if (!key)
            return false;
        const U32 candidate = *key & 65535;
        if (candidate < id) {
            lo = mid + 1;
            continue;
        }
        if (candidate > id) {
            hi = mid;
            continue;
        }
        auto offset = memory.Read(entry + 12), length = memory.Read(entry + 16);
        if (!offset || !length || (*offset & 1) || *offset < 16 + *count * 20 ||
            *offset > *size || *length > *size - *offset)
            return false;
        if (waterfall) {
            if (!*length || *length > 4096)
                return false;
        } else if (*length != (inline_button ? binding->size : recipe ? recipe->size : replacement->size) ||
                   (!inline_button && !recipe && replacement->text.size() > *length)) {
            return false;
        }
        const U32 start = *base + *offset, end = start + *length;
        std::string current(*length, 0);

        struct Write {
            U32 at, value;
        };

        std::vector<Write> writes;
        for (U32 at = start & ~3u; at < end; at += 4) {
            auto before = memory.Read(at);
            if (!before)
                return false;
            writes.push_back({at, *before});
            for (U32 pos = std::max(start, at); pos < std::min(end, at + 4); ++pos)
                current[pos - start] = char(*before >> (8 * (pos - at)));
        }
        const auto hash = ControlSwap::Hash(current, *length);
        std::string desired;
        if (waterfall) {
            desired = current;
            if (!OwlSword::WaterfallText(desired, OwlSword::enabled.load()))
                return false;
        } else if (inline_button) {
            auto next = pickup ? ControlSwap::OcarinaPickupText(*binding, current, active)
                               : ControlSwap::CameraText(*binding, current, active,
                                                         StickControls::enabled.load());
            if (!next)
                return false;
            desired = std::move(*next);
        } else if (recipe) {
            auto next = ControlSwap::NotebookText(*recipe, current, ControlSwap::start_select);
            if (!next)
                return false;
            desired = std::move(*next);
        } else {
            auto logical =
                return_notice ? return_text : (active ? selected->text : replacement->original);
            desired = ControlSwap::PhysicalText(logical, id == 0xc01 ? 0 : ControlSwap::TextMode(),
                                                *length);
        }
        desired.resize(*length, 0);
        // Native, classic-save and return text can transition in either
        // direction, including save -> title -> resume in the same process.
        if (id == 0x0c01) {
            const auto& owl = *replacement;
            if (hash != owl.hash && hash != owl.edited_hash && hash != return_hash)
                return false;
            constexpr U32 NativeFlags = 0x00ff0001, ClassicFlags = 0x00ff0000;
            const U32 before_flags = hash == owl.edited_hash ? ClassicFlags : NativeFlags;
            if (memory.Read(entry + 8) != before_flags)
                return false;
            const U32 after_flags = return_notice || !active ? NativeFlags : ClassicFlags;
            const auto desired =
                return_notice ? return_hash : (active ? owl.edited_hash : owl.hash);
            if (hash == desired)
                return true;
            writes.push_back({entry + 8, after_flags});
        } else if (!waterfall && !inline_button && !recipe && hash != replacement->hash &&
                   hash != replacement->edited_hash && (!stick || hash != stick->edited_hash)) {
            bool recognized = false;
            for (auto source : {replacement->original, replacement->text,
                                stick ? stick->text : replacement->text})
                for (unsigned mode = 1; mode <= 3 && !recognized; ++mode)
                    recognized =
                        hash == ControlSwap::Hash(ControlSwap::PhysicalText(source, mode, *length),
                                                  *length);
            if (!recognized)
                return false;
        }
        if (current == desired)
            return true;
        for (auto w : writes) {
            if (w.at < end && w.at + 4 > start) {
                for (U32 pos = std::max(start, w.at); pos < std::min(end, w.at + 4); ++pos) {
                    const auto shift = (pos - w.at) * 8;
                    w.value = (w.value & ~(255u << shift)) |
                              (U32(static_cast<unsigned char>(desired[pos - start])) << shift);
                }
            }
            memory.Write(w.at, w.value);
        }
        return true;
    }
    return false;
}
}
