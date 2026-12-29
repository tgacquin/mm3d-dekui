// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <span>
#include "mm3d/menu_backdrop.h"
#include "mm3d/pause_capture.h"
#include "video_core/utils.h"

namespace MM3D::PauseTextureUpload {

using NativeInventory::U32;
constexpr U32 PC = 0x15c46c, Word = 0xe59d002c, SVC = 0xffffbb, Cleanup = 0x15c634;
constexpr U32 Width = 512, Height = 256, Texels = Width * Height, Bytes = 2 * Texels;

template <class Memory>
bool CodeMatches(Memory& memory) {
    // Fingerprint the entire retail tiling loop, including its cleanup entry.
    U32 hash = 2166136261u;
    for (U32 pc = PC; pc <= Cleanup; pc += 4) {
        const auto instruction = memory.Read(pc);
        if (!instruction)
            return false;
        hash = (hash ^ *instruction) * 16777619u;
    }
    return hash == 0x6ee63fbcu && MenuBackdrop::CodeMatches(memory);
}

struct Upload {
    U32 source, destination;
    bool flip;
};

template <class Memory, class Registers>
std::optional<Upload> OpeningUpload(Memory& memory, const Registers& regs) {
    using NativeInventory::Pointer;
    const U32 sp = regs[13];
    if (regs[7] != Width || regs[11] != 0 || !Pointer(sp, 0xc0))
        return {};
    if (!MenuBackdrop::Hook::PendingCapturePage(memory))
        return {};
    constexpr U32 transfer = 0x6b7b6c;
    // The original upload argument still points at one of this capture's two
    // linear images. The driver has already copied it to its scratch buffer.
    const U32 raw = memory.Read(sp + 0xbc).value_or(0);
    if (!Pointer(raw, Bytes) || memory.Read(transfer) != 0x63a210 ||
        (memory.Read(transfer + 4) != raw && memory.Read(transfer + 8) != raw))
        return {};
    // Match the native addressing formula for a full two-byte, 1:1 level.
    if (memory.Read(sp) != 2 || memory.Read(sp + 0x14) != Height ||
        memory.Read(sp + 0x20) != Height || memory.Read(sp + 0x2c) != Height ||
        memory.Read(sp + 0x44) != Width || memory.Read(sp + 0x50) != 0 ||
        memory.Read(sp + 0x68) != 0 || memory.Read(sp + 0x6c) != 0)
        return {};
    const U32 src = memory.Read(sp + 8).value_or(0), dst = memory.Read(sp + 0x24).value_or(0);
    const auto flip = memory.Read(sp + 0x70);
    if (!Pointer(src, Bytes) || !Pointer(dst, Bytes) || !flip ||
        (src < dst + Bytes && dst < src + Bytes))
        return {};
    return Upload{src, dst, *flip != 0};
}

constexpr U32 DisplayWidth = 400, DisplayHeight = 240,
              DisplayBytes = DisplayWidth * DisplayHeight * 3;
constexpr U32 ConvertEnd = 0x1206c4;

template <class Memory>
bool ConversionMatches(Memory& memory) {
    U32 hash = 2166136261u;
    for (U32 pc = 0x120648; pc <= ConvertEnd; pc += 4) {
        const auto word = memory.Read(pc);
        if (!word)
            return false;
        hash = (hash ^ *word) * 16777619u;
    }
    return hash == 0xeeef2ecfu;
}

template <class Memory>
bool CaptureWorkerMatches(Memory& memory) {
    U32 hash = 2166136261u;
    for (U32 pc = 0x112358; pc <= 0x112420; pc += 4) {
        const auto word = memory.Read(pc);
        if (!word)
            return false;
        hash = (hash ^ *word) * 16777619u;
    }
    return hash == 0xe7edb09bu && ConversionMatches(memory) && PauseCapture::CodeMatches(memory);
}

// The native display is BGR8, stored by column. Pause quarters brightness
// while packing RGB565. Write only the 400 used texels of each padded row.
inline void ConvertRow(std::span<const std::uint8_t, DisplayBytes> image, U32 y,
                       std::span<std::uint16_t, DisplayWidth> row) {
    for (unsigned x = 0; x < DisplayWidth; ++x) {
        const auto i = 3 * (x * DisplayHeight + y);
        row[x] =
            std::uint16_t((image[i + 2] >> 5) << 11 | (image[i + 1] >> 4) << 5 | image[i] >> 5);
    }
}

inline void Tile(std::span<const std::uint16_t, Texels> linear,
                 std::span<std::uint16_t, Texels> tiled, bool flip) {
    for (U32 y = 0; y < Height; ++y) {
        const U32 out_y = flip ? Height - 1 - y : y;
        const U32 tile_row = (out_y & ~7u) * Width;
        for (U32 x = 0; x < Width; ++x) {
            const U32 tile = (x & ~7u) * 8;
            tiled[tile_row + tile + VideoCore::MortonInterleave(x, out_y)] = linear[y * Width + x];
        }
    }
}
}
