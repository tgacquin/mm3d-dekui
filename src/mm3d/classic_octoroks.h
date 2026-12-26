// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <atomic>
#include <cstdint>

namespace MM3D::ClassicOctoroks {
using U32 = std::uint32_t;
inline std::atomic_bool enabled{false};

constexpr U32 ModelPC = 0x3a19e4, SparklesPC = 0x3a1a68;
constexpr U32 ModelSVC = 0xfff944, SparklesSVC = 0xfff945;
constexpr U32 Guards[][2]{
    {0x3a19d8, 0xe5903000}, {0x3a19dc, 0xe1a00004}, {0x3a19e0, 0xe1a01005},
    {ModelPC, 0xeb05173f}, {0x3a19e8, 0xe1d401de}, {0x3a1a34, 0xe5d40020},
    {SparklesPC, 0xe3a01000}, {0x3a1a6c, 0xe1a00007}, {0x3a1b3c, 0xe5942004},
    {0x3a1b44, 0xe5940998}, {0x3a1b54, 0xe3500000}, {0x3fef54, 0xe3500000},
    {0x3a1bc4, 0xe3500000},
};

template <class M>
bool CodeMatches(M& code) {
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

template <class M, class R>
void Handle(M& memory, R& r, U32 svc) {
    if (svc == ModelSVC) {
        // All regular En_Okuta share this spawn path, including the swamp
        // and Ikana Canyon. Both models use the same 15 bones.
        r[14] = ModelPC + 4;
        r[15] = 0x4e76e8;
        if (enabled && r[3] == 2 && memory.Read16(r[4] + 0x1c) == 0) {
            r[3] = 0;
            // Skip the ice material animation. That block normally puts
            // the archive in callee-saved r7. Mark its absence for this
            // spawn so toggling mid-init cannot mix the two effects.
            r[7] = 0;
            r[14] = 0x3a1a34;
        }
        return;
    }
    r[1] = 0; // displaced MOV
    if (!r[7]) {
        // Hide, surface, draw and cleanup all accept a null emitter.
        memory.Write32(r[4] + 0x998, 0);
        r[15] = 0x3a1b3c;
    }
}
} // namespace MM3D::ClassicOctoroks
