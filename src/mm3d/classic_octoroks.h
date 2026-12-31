// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/project_restoration.h"
#include <cstdint>

namespace MM3D::ClassicOctoroks {

using U32 = std::uint32_t;

// Use the same boot snapshot as the water and target patches.
inline bool Enabled() {
    namespace PR = ProjectRestoration;
    return !PR::incompatible && !(PR::requested_disabled.load() & (1u << PR::Ice));
}

constexpr U32 ModelPC = 0x3a19e4, SparklesPC = 0x3a1a68;
constexpr U32 ModelSVC = 0xfff944, SparklesSVC = 0xfff945;
constexpr U32 Guards[][2]{
    {0x3a19d8, 0xe5903000},   {0x3a19dc, 0xe1a00004}, {0x3a19e0, 0xe1a01005},
    {ModelPC, 0xeb05173f},    {0x3a19e8, 0xe1d401de}, {0x3a1a34, 0xe5d40020},
    {SparklesPC, 0xe3a01000}, {0x3a1a6c, 0xe1a00007}, {0x3a1b3c, 0xe5942004},
    {0x3a1b44, 0xe5940998},   {0x3a1b54, 0xe3500000}, {0x3fef54, 0xe3500000},
    {0x3a1bc4, 0xe3500000},
};

template <class Memory>
bool CodeMatches(Memory& code) {
    for (const auto& guard : Guards)
        if (code.Read(guard[0]) != guard[1])
            return false;
    return true;
}

constexpr U32 Instruction(U32 pc, U32 word) {
    if (pc == ModelPC && word == 0xeb05173f)
        return 0xef000000 | ModelSVC;
    if (pc == SparklesPC && word == 0xe3a01000)
        return 0xef000000 | SparklesSVC;
    return word;
}

template <class Memory, class Registers>
void Handle(Memory& memory, Registers& regs, U32 svc) {
    if (svc == ModelSVC) {
        // All regular En_Okuta share this spawn path, including the swamp
        // and Ikana Canyon. Both models use the same 15 bones.
        regs[14] = ModelPC + 4;
        regs[15] = 0x4e76e8;
        if (regs[3] == 2 && Enabled() && memory.Read16(regs[4] + 0x1c) == 0) {
            regs[3] = 0;
            // Skip the ice material animation. That block normally puts
            // the archive in callee-saved r7. Mark its absence for this
            // spawn so the model and sparkles always agree.
            regs[7] = 0;
            regs[14] = 0x3a1a34;
        }
        return;
    }
    regs[1] = 0; // displaced MOV
    if (!regs[7]) {
        // Hide, surface, draw and cleanup all accept a null emitter.
        memory.Write32(regs[4] + 0x998, 0);
        regs[15] = 0x3a1b3c;
    }
}
} // namespace MM3D::ClassicOctoroks
