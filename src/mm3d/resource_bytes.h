// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace MM3D::ResourceBytes {
using Bytes = std::vector<std::uint8_t>;
using U32 = std::uint32_t;
inline U32 Read(const Bytes& data, size_t off, unsigned width = 4) {
    U32 value = 0;
    for (unsigned i = 0; i < width; ++i)
        value |= U32(data[off + i]) << (8 * i);
    return value;
}
inline void Put(Bytes& data, size_t off, U32 value, unsigned width = 4) {
    for (unsigned i = 0; i < width; ++i)
        data[off + i] = value >> (8 * i);
}
inline std::uint64_t Hash(const Bytes& data, size_t begin, size_t end) {
    std::uint64_t result = 14695981039346656037ULL;
    for (size_t i = begin; i < end; ++i)
        result = (result ^ data[i]) * 1099511628211ULL;
    return result;
}
} // namespace MM3D::ResourceBytes
