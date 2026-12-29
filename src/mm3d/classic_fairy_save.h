// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/classic_fairies.h"
#include "mm3d/native_snapshot.h"

namespace MM3D::ClassicFairies {

// The native game resets meter size on load, then animates the meter to the
// saved fill. A Snowhead-only player can carry more than 48 in classic mode.
// Keep their live meter intact and make the outgoing copy safe for vanilla.
constexpr U32 MeterSize = 0x13e, MeterFill = 0x13f, HasMagic = 0x146, Woodfall = 0x147;
// The cycle backup at 0x1a90 omits the eight-byte file header.
constexpr U32 CycleBackup = 0x1a90 - 8;
constexpr U32 MeterMax = 0x368a, MeterTarget = 0x368c, MeterCost = 0x368e;

inline void NormalizeMeter(std::span<std::uint8_t> copy, U32 offset) {
    const auto level = copy[offset + Woodfall];
    if (level > 1 || copy[offset + HasMagic] != 1)
        return;
    auto& size = copy[offset + MeterSize];
    if (size)
        size = 1 + level;
    auto& fill = copy[offset + MeterFill];
    fill = std::min<unsigned>(fill, Capacity(level));
}

inline bool NormalizeSnapshot(std::span<std::uint8_t> copy) {
    if (!NativeSnapshot::Valid(copy) || copy[HasMagic] != 1 || copy[Woodfall] > 1)
        return false;
    if (bool(copy[Woodfall]) == bool(copy[Spin - Common] & 2))
        return false;
    NormalizeMeter(copy, 0);
    NormalizeMeter(copy, CycleBackup);
    // Capacity, refill target and drain preview are native little-endian halfwords.
    const unsigned limit = Capacity(copy[Woodfall]);
    for (auto field : {MeterMax, MeterTarget, MeterCost}) {
        const unsigned value = copy[field] + 256u * copy[field + 1];
        if (value <= 96)
            copy[field] = field == MeterMax ? limit : std::min(limit, value);
    }
    const auto crc = NativeSnapshot::Checksum(copy);
    copy[NativeSnapshot::ChecksumOffset] = crc & 255;
    copy[NativeSnapshot::ChecksumOffset + 1] = crc >> 8;
    return true;
}

template <class Memory>
void PrepareSave(Memory& memory, U32 writer) {
    // ClassicSaving site 2 is shared by the normal owl and cycle writers.
    // A file-select copy uses a different writer and must pass through untouched.
    if (!active || !Pointer(writer, 12))
        return;
    const U32 address = memory.Read(writer + 8).value_or(0);
    if (!Pointer(address, NativeSnapshot::Size) ||
        (address < Common + NativeSnapshot::Size && address + NativeSnapshot::Size > Common) ||
        memory.Read(address) != 0x08524a4d || memory.Read(address + 4) != NativeSnapshot::Size ||
        memory.Read(address + NativeSnapshot::ChecksumOffset) !=
            memory.Read(Common + NativeSnapshot::ChecksumOffset))
        return;
    std::vector<std::uint8_t> bytes(NativeSnapshot::Size);
    for (U32 at = 0; at < bytes.size(); at += 4) {
        const auto word = memory.Read(address + at);
        if (!word)
            return;
        for (unsigned i = 0; i < 4; ++i)
            bytes[at + i] = std::uint8_t(*word >> (8 * i));
    }
    if (!NormalizeSnapshot(bytes))
        return;
    // Only these words can have changed. Write the checksum last.
    for (U32 field : {MeterSize, MeterSize + CycleBackup, MeterMax, MeterTarget, MeterCost,
                      NativeSnapshot::ChecksumOffset}) {
        const U32 at = field & ~3u;
        U32 word = 0;
        for (unsigned i = 0; i < 4; ++i)
            word |= U32(bytes[at + i]) << (8 * i);
        if (memory.Read(address + at) != word)
            memory.Write(address + at, word);
    }
}
} // namespace MM3D::ClassicFairies
