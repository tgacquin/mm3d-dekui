// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include <utility>
#include "mm3d/resource_bytes.h"

namespace MM3D::SceneResources {
using ResourceBytes::Bytes;
using ResourceBytes::Read;

// For generated CMBs with nine packed vertex streams. Reading sequentially
// must land at every declared offset, including after padded normals.
inline bool ValidPackedVertexStreams(const Bytes& room, size_t attrs, size_t indices) {
    constexpr size_t Channels = 9;
    constexpr size_t Header = 12 + 8 * Channels;
    if (indices > room.size() || attrs > indices || indices - attrs < Header)
        return false;
    const size_t extent = indices - attrs;
    if (Read(room, attrs) != 0x72746176 || Read(room, attrs + 4) != extent) // vatr
        return false;
    size_t cursor = Header;
    for (size_t channel = 0; channel < Channels; ++channel) {
        const auto field = attrs + 12 + 8 * channel;
        const auto length = Read(room, field);
        if (Read(room, field + 4) != cursor || length % 4 || length > extent - cursor)
            return false;
        cursor += length;
    }
    return cursor == extent;
}

// Accept raw ZSI or Grezzo LzS, bounded by the expected unpacked size.
inline bool Unpack(Bytes& data, size_t size) {
    if (size < 4)
        return false;
    if (data.size() == size && Read(data, 0) == 0x0949535a)
        return true;
    if (data.size() < 16 || Read(data, 0) != 0x01537a4c ||
        Read(data, 8) != size || Read(data, 12) != data.size() - 16)
        return false;
    Bytes out;
    out.reserve(size);
    std::array<std::uint8_t, 4096> window{};
    size_t cursor = window.size() - 18;
    const auto append_byte = [&](std::uint8_t byte) {
        out.push_back(byte);
        window[cursor++ & 4095] = byte;
    };
    for (size_t pos = 16; pos < data.size();) {
        const auto flags = data[pos++];
        for (unsigned bit = 1; bit <= 128 && pos < data.size(); bit <<= 1) {
            if (flags & bit) {
                append_byte(data[pos++]);
            } else {
                if (data.size() - pos < 2)
                    return false;
                const unsigned start = data[pos] | ((data[pos + 1] & 0xf0) << 4);
                const unsigned length = 3 + (data[pos + 1] & 15);
                pos += 2;
                for (unsigned i = 0; i < length; ++i)
                    append_byte(window[(start + i) & 4095]);
            }
            if (out.size() > size)
                return false;
        }
    }
    if (out.size() != size)
        return false;
    data = std::move(out);
    return true;
}
} // namespace MM3D::SceneResources
