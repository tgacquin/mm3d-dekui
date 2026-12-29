// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/guest_addresses.h"
#include "mm3d/region.h"
#include <algorithm>
#include <atomic>
#include <bit>
#include <optional>
#include <vector>
#include <span>
#include "mm3d/price_hooks_data.h"
#include "mm3d/price_text_data.h"
#include "mm3d/localized_price_data.h"
#include "mm3d/european_price_data.h"
#include "mm3d/single_screen_text.h"

namespace MM3D::Prices {

using U32 = std::uint32_t;
inline std::atomic<unsigned> multiplier{1};
inline bool initialized = false;
inline void Initialize(bool increase_prices, unsigned factor = 2) {
    // UI-thread startup only. A pending purchase must not change price halfway through.
    if (!initialized) {
        multiplier.store(increase_prices ? (factor == 3 ? 3 : 2) : 1);
        initialized = true;
    }
}

constexpr U32 FirstSVC = 0xfffd00, Wallet = GuestAddress::Rupees, ChangeRupees = 0x2c1634;
inline U32 Instruction(U32 pc, U32 word) {
    for (unsigned i = 0; i < Sites.size(); ++i)
        if (pc == Sites[i].pc && word == Sites[i].word)
            return (word & 0xf0000000) | 0x0f000000 | FirstSVC + i;
    return word;
}

template <class Memory>
bool CodeMatches(Memory& memory) {
    if (!SingleScreenText::CodeMatches(memory))
        return false;
    for (const auto& site : Sites)
        for (unsigned j = 0; j < site.guards.size(); ++j)
            if (memory.Read(site.pc - 8 + j * 4) != site.guards[j])
                return false;
    return memory.Read(ChangeRupees) == 0xe59f100cu && memory.Read(ChangeRupees + 4) == 0xe1d122b4u;
}

// A purchase passes a negative change to the wallet. Keep deposits
// and charges that would overflow the signed halfword unchanged.
inline U32 ScaleCharge(U32 amount, unsigned factor, bool capped = false) {
    const auto signed_change = std::bit_cast<std::int32_t>(amount);
    if (signed_change >= 0 || signed_change < -(32767 / int(factor)))
        return amount;
    const auto scaled_cost = U32(-signed_change) * factor;
    return U32(-std::int32_t(capped ? std::min(scaled_cost, 500u) : scaled_cost));
}

template <class Memory, class Registers>
void Execute(Memory& memory, Registers& regs, unsigned index, unsigned factor) {
    factor = std::clamp(factor, 1u, 3u);
    if (index >= Sites.size())
        return;
    const auto& site = Sites[index];
    if (site.kind == Kind::Funds) {
        // Replay the original signed-halfword load. Only the temporary value used
        // by this purchase check is scaled; never change the wallet or its HUD.
        const U32 base_register = (site.word >> 16) & 15,
                  destination_register = (site.word >> 12) & 15;
        const U32 offset = ((site.word >> 4) & 0xf0) | (site.word & 15),
                  address = regs[base_register] + offset;
        auto word = memory.Read(address & ~3u);
        const auto balance = word ? std::int32_t(std::int16_t(*word >> ((address & 2) * 8))) : 0;
        const bool capped_purchase = site.pc == 0x2d7d68 || site.pc == 0x2d8038;
        // These two checks compare against the native 200-rupee bomb-bag price.
        // At 3x, 500 must pass while 499 must fail.
        regs[destination_register] =
            U32(address == Wallet && balance >= 0
                    ? (capped_purchase && factor == 3 && balance >= 500 ? std::max(balance / 3, 200)
                                                                        : balance / int(factor))
                    : balance);
        return;
    }
    if (site.kind == Kind::Fallback) {
        regs[7] = 10 * factor;
        return;
    }
    if (site.kind == Kind::Charge)
        regs[0] = ScaleCharge(regs[0], factor, site.pc == 0x4775cc && regs[0] == U32(-200));
    else if (site.kind == Kind::NetReward && regs[0] == 90)
        regs[0] = 100 - 10 * factor; // 100 prize minus multiplied 10 fee
    regs[14] = site.pc + 4;
    regs[15] = ChangeRupees; // original BL, flags unchanged
}

template <class Memory>
void Message(Memory& memory, U32 message_owner, U32 id, unsigned factor) {
    factor = std::clamp(factor, 1u, 3u);
    if (Translation::Owns(memory, message_owner)) {
        Translation::Apply(memory, message_owner, id, Translation::Kind::Price, factor - 1);
        return;
    }
    const bool active = factor != 1;
    if (!SingleScreenText::Pointer(message_owner, 20))
        return;
    auto base = memory.Read(message_owner + 4), entries = memory.Read(message_owner + 8),
         size = memory.Read(message_owner + 12), stride = memory.Read(message_owner + 16);
    if (!base || !entries || !size || stride != 20 || !SingleScreenText::Pointer(*base, 16) ||
        *size < 16 || *size > 0x1000000 || !SingleScreenText::Pointer(*base, *size) ||
        *entries != *base + 16 || memory.Read(*base) != 0x47534d47u || memory.Read(*base + 4) != 1)
        return;
    std::span<const MessageEdit> double_prices, triple_prices;
    const auto archive = memory.Read(*base + 12).value_or(0);
    if (archive == 1 || archive == 32 || archive == 64 || archive == 128 || archive == 256) {
        if (id != 0xc01)
            EuropeanDialogue::Select(memory, message_owner, id, 3, factor - 1);
        return;
    }
    switch (Region::TextLanguage(archive)) {
    case 2:
        double_prices = Messages;
        triple_prices = TripleMessages;
        break;
    case 4:
        double_prices = FrenchMessages;
        triple_prices = FrenchTripleMessages;
        break;
    case 8:
        double_prices = SpanishMessages;
        triple_prices = SpanishTripleMessages;
        break;
    default:
        return;
    }
    if (archive == 0x10 && std::any_of(EuropeanOverrides.begin(), EuropeanOverrides.end(),
                                       [id](const auto& row) { return row.id == id; })) {
        double_prices = EuropeanOverrides;
        triple_prices = EuropeanTripleOverrides;
    }
    const auto edits = factor == 3 ? triple_prices : double_prices;
    const MessageEdit* edit = nullptr;
    for (const auto& e : edits)
        if (e.id == id) {
            edit = &e;
            break;
        }
    if (!edit)
        return;
    auto count = memory.Read(*base + 8);
    if (!count || !*count || *count > 20000 || 16 + *count * 20 > *size)
        return;
    // Message entries are sorted by ID. Only touch a known version of
    // the matching row, including when switching back to stock prices.
    U32 low = 0, high = *count;
    while (low < high) {
        const U32 middle = low + (high - low) / 2, entry = *entries + middle * 20;
        auto key = memory.Read(entry);
        if (!key)
            return;
        const U32 candidate = *key & 65535;
        if (candidate < id) {
            low = middle + 1;
            continue;
        }
        if (candidate > id) {
            high = middle;
            continue;
        }
        auto metadata = memory.Read(entry + 4), offset = memory.Read(entry + 12),
             length = memory.Read(entry + 16);
        if (!metadata || !offset || !length || *length != edit->original.size() ||
            edit->text.size() > *length || (*offset & 1) || *offset < 16 + *count * 20 ||
            *offset > *size || *length > *size - *offset)
            return;
        const auto text = active ? edit->text : edit->original;
        const U32 target_metadata = active ? edit->updated : edit->metadata,
                  start = *base + *offset, end = start + *length;
        std::uint64_t hash = 0xcbf29ce484222325ULL;
        struct Write {
            U32 at, value;
        };
        std::vector<Write> writes;
        for (U32 at = start & ~3u; at < end; at += 4) {
            auto before = memory.Read(at);
            if (!before)
                return;
            U32 value = *before;
            for (unsigned byte = 0; byte < 4; ++byte) {
                const U32 pos = at + byte;
                if (pos < start || pos >= end)
                    continue;
                hash = (hash ^ ((*before >> (byte * 8)) & 255)) * 0x100000001b3ULL;
                const auto i = pos - start;
                const U32 next = i < text.size() ? static_cast<unsigned char>(text[i]) : 0;
                value = (value & ~(255u << (byte * 8))) | (next << (byte * 8));
            }
            writes.push_back({at, value});
        }
        if (*metadata == target_metadata && hash == (active ? edit->edited_hash : edit->hash))
            return;
        bool recognized = *metadata == edit->metadata && hash == edit->hash;
        for (const auto variants : {double_prices, triple_prices})
            for (const auto& e : variants)
                if (e.id == id && *metadata == e.updated && hash == e.edited_hash)
                    recognized = true;
        if (!recognized)
            return;
        // Validate metadata and the entire original text before changing either.
        for (const auto& w : writes)
            memory.Write(w.at, w.value);
        memory.Write(entry + 4, target_metadata);
        return;
    }
}
} // namespace MM3D::Prices
