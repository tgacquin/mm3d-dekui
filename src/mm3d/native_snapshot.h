// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstdint>
#include <span>

namespace MM3D::NativeSnapshot {
constexpr unsigned Size = 0x13618;
constexpr unsigned ChecksumOffset = 0x1a88;
inline unsigned Checksum(std::span<const std::uint8_t> bytes) {
    unsigned crc = 0x1017;
    for (unsigned i = 0; i < bytes.size(); ++i) {
        if (i != ChecksumOffset && i != ChecksumOffset + 1)
            crc ^= bytes[i];
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xa001 : 0);
    }
    return crc;
}
inline bool Valid(std::span<const std::uint8_t> bytes) {
    return bytes.size() == Size && bytes[0] == 'M' && bytes[1] == 'J' && bytes[2] == 'R' &&
           bytes[3] == 8 &&
           Checksum(bytes) == unsigned(bytes[ChecksumOffset] + 256 * bytes[ChecksumOffset + 1]);
}
} // namespace MM3D::NativeSnapshot
