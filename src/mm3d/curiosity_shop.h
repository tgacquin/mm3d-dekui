// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include "mm3d/guest_addresses.h"

namespace MM3D::CuriosityShop {

using U32 = std::uint32_t;
inline std::atomic<bool> reduced{false};
constexpr U32 Prices = 0x626da0, PendingRupees = GuestAddress::PendingRupees;
constexpr U32 Offer = 0x2dd0d0, Dialogue = 0x612eb4, Accept = 0x29836c;
constexpr U32 OfferSVC = 0xfff94b, DialogueSVC = 0xfff94c, AcceptSVC = 0xfff94d;
constexpr std::array<std::array<U32, 2>, 20> Guards{{
    {Offer, 0x31d220b0},        {Offer - 12, 0xe3500028},
    {Offer - 4, 0x30822080},    {Offer + 8, 0xe1c128b4},
    {0x2dd194, Prices},         {0x2dd19c, 0x29ef},
    {0x2dd1a0, 0x2982c4},       {Dialogue, 0xe1d000f0},
    {Dialogue - 4, 0xe0810080}, {0x612ec4, Prices},
    {Accept, 0xe1d528f4},       {Accept + 12, 0xe3520014},
    {0x2983bc, 0xe5840a8c},     {0x2c1638, 0xe1d122b4},
    {0x2c1640, 0xe1c102b4},     {0x2c1648, PendingRupees - 0x24},
    {0x68f228, 0xffaf0185},     {0x68f230, 0xffae0286},
    {0x68f238, 0xffae0287},     {0x626dd8, 0x00320032},
}};

constexpr U32 Instruction(U32 pc, U32 word) {
    if (pc == Offer && word == 0x31d220b0)
        return 0x3f000000 | OfferSVC; // LO
    if (pc == Dialogue && word == 0xe1d000f0)
        return 0xef000000 | DialogueSVC;
    if (pc == Accept && word == 0xe1d528f4)
        return 0xef000000 | AcceptSVC;
    return word;
}

template <class Memory>
bool CodeMatches(Memory& memory) {
    for (auto [at, word] : Guards) {
        const auto value = memory.Read(at);
        if (value != word && value != Instruction(at, word))
            return false;
    }
    return true;
}

constexpr U32 Price(U32 item, U32 original) {
    switch (item) {
    case 0x13:
    case 0x14:
    case 0x15: // potions
    case 0x16:
    case 0x18: // fairy and full milk
        return original == 20 ? 10 : original;
    case 0x1a:
    case 0x1b: // fish and bugs
    case 0x1f:
    case 0x20: // spring and hot spring water
        return original == 20 ? 5 : original;
    case 0x1d: // Poe
        return original == 50 ? 25 : original;
    default:
        return original;
    }
}

template <class Memory, class Registers>
void Handle(Memory& memory, Registers& regs, U32 svc) {
    if (svc == AcceptSVC) {
        // The actor has already stored the agreed price. Honor it even if
        // settings changed during dialogue. This branch runs once on Yes,
        // before the repeated get-item offers. There is no 25-rupee item.
        regs[2] = U32(std::int16_t(memory.Read(regs[5] + 0x84).value_or(0)));
        if (regs[2] == 25) {
            if (auto pending = memory.Read(PendingRupees)) {
                memory.Write(PendingRupees, (*pending & 0xffff0000) | ((*pending + 5) & 0xffff));
                regs[2] = 20;
            }
        }
        return;
    }

    // The 0x29ef dialogue command independently looks up the bottle price.
    // The offer uses LDRH into r2. The text uses LDRSH into r0, so
    // preserve sign extension even for prices we leave unchanged.
    const unsigned price_register = svc == OfferSVC ? 2 : 0;
    const U32 price_address = regs[price_register];
    const auto raw_price =
        std::uint16_t(memory.Read(price_address & ~3u).value_or(0) >> (8 * (price_address & 2)));
    regs[price_register] = price_register ? U32(raw_price) : U32(std::int16_t(raw_price));
    if (reduced && price_address >= Prices && price_address < Prices + 80 && !(price_address & 1))
        regs[price_register] = Price((price_address - Prices) / 2, regs[price_register]);
}
} // namespace MM3D::CuriosityShop
