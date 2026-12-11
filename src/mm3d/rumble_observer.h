// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <iterator>
#include <dynarmic/frontend/A32/a32_ir_emitter.h>
#include <dynarmic/frontend/A32/a32_types.h>
#include "mm3d/rumble_events.h"

namespace MM3D::Rumble {
static_assert([] {
    std::uint32_t last = 0;
    for (const auto& site : Sites) {
        if (site.pc <= last || site.words[0] >> 28 != 14 || site.first_reg >= 15 ||
            site.second_reg >= 15) return false;
        last = site.pc;
    }
    return true;
}());

inline const Site* FindSite(std::uint32_t pc) {
    if (pc < Sites[0].pc || pc > std::end(Sites)[-1].pc) return nullptr;
    const auto* site = std::lower_bound(std::begin(Sites), std::end(Sites), pc,
        [](const Site& entry, std::uint32_t address) { return entry.pc < address; });
    return site != std::end(Sites) && site->pc == pc ? site : nullptr;
}

template<class Memory>
bool Matches(const Site& site, Memory& memory) {
    for (unsigned i = 0; i < site.words.size(); ++i)
        if (memory.Read32OrNullopt(site.pc + 4 * i) != site.words[i]) return false;
    return true;
}

template<class Memory>
void Emit(const Site& site, Memory& memory, Dynarmic::A32::IREmitter& ir) {
    using Dynarmic::A32::Reg;
    const auto first = ir.GetRegister(static_cast<Reg>(site.first_reg));
    const auto second = ir.GetRegister(static_cast<Reg>(site.second_reg));
    const auto context = site.event == Event::Cutscene ? ir.GetRegister(Reg::R6)
                                                       : ir.Imm32(site.stack_actor_offset);
    const auto descriptor = ir.Pack2x32To1x64(ir.Imm32(static_cast<std::uint32_t>(site.event)), context);
    ir.CallHostFunction(+[](std::uint64_t address, std::uint64_t event, std::uint64_t regs) {
        if (!enabled.load()) return;
        auto& mem = *reinterpret_cast<Memory*>(address);
        const auto cue = EventCue(static_cast<Event>(std::uint32_t(event)), std::uint32_t(regs),
                                  std::uint32_t(regs >> 32), mem, std::uint32_t(event >> 32));
        if (cue.intensity > 0) Request(cue);
    }, ir.Imm64(reinterpret_cast<std::uintptr_t>(&memory)), descriptor, ir.Pack2x32To1x64(first, second));
}
} // namespace MM3D::Rumble
