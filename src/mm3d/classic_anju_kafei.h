// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <bit>
#include "mm3d/region.h"
#include "mm3d/resource_bytes.h"

namespace MM3D::ClassicAnjuKafei {
using ResourceBytes::Bytes;
using ResourceBytes::Read;
using ResourceBytes::U32;
inline std::atomic_bool requested{}, compatible{}, room_key{}, handoff{};

constexpr U32 Base = 0x100000;
constexpr U32 Reservation = 0x66f71f;
constexpr U32 OpeningHour = 0x674850;

inline bool Matches(const Bytes& code) {
    using ResourceBytes::Hash;
    // Check the reception, Laundry Pool door, Madame Aroma, Post Office door
    // and Postman scripts shared by all three regions before changing any.
    return code.size() >= 0x680952 - Base &&
           Hash(code, 0x66f6f4 - Base, 0x66f7d4 - Base) == 0x659fce46ea25f2fdULL &&
           Hash(code, 0x674838 - Base, 0x674862 - Base) == 0x3a82f83e98723430ULL &&
           Hash(code, 0x66ea94 - Base, 0x66eadd - Base) == 0xdf07e18c5d04436eULL &&
           Hash(code, 0x6747c3 - Base, 0x67481b - Base) == 0x7ccf5cd972336801ULL &&
           Hash(code, 0x6807d0 - Base, 0x680952 - Base) == 0x54cb69a715514f84ULL;
}

// The archive is mounted after the process image is mapped. Only change the
// matching script once its resources are ready, before the game starts running.
template <class Write>
void Apply(Write write) {
    if (!requested || !compatible)
        return;
    if (room_key)
        write(Reservation, 0x19); // CHECK_GORON -> JUMP, same +3 after Yes
    if (!handoff)
        return;
    write(OpeningHour, 13); // keep Kafei's trust check and 22:00 closing
    write(0x66ea99, 18); // Madame Aroma's time range and its returned start
    write(0x66eaa0, 18);
    write(0x674810, 18); // reopen the Post Office after the afternoon round
    // Both letter schedules use the ordinary lunch states from Days 1/2.
    // The evening handoff remains state 24. Leave the walking routes intact.
    write(0x68094f, 20);
    write(0x68091e, 6); // skip the six-byte lunch command outside the Post Office
    write(0x680924, 21);
    write(0x68090d, 18);
    write(0x68093b, 18);
}

struct Event {
    U32 offset, location, description;
    unsigned char start, end, end_minute, new_start;
};
inline constexpr Event Events[]{
    {0xab8, 0x507e, 0x514e, 6, 22, 0, 13},   // Curiosity Shop back room
    {0x948, 0x5082, 0x514a, 10, 5, 59, 18},  // Milk Bar
    {0xa5c, 0x5083, 0x514d, 12, 5, 59, 18},  // Post Office
};

inline bool PrepareSchedule(Bytes& schedule) {
    if (schedule.size() != 14896 || Read(schedule, 0) != 0x01646373)
        return false;
    for (auto event : Events) {
        const auto i = event.offset;
        if (Read(schedule, i + 12) != event.location || Read(schedule, i + 36) != event.description ||
            schedule[i + 18] != 3 || schedule[i + 21] != 3 || schedule[i + 24] != 0 ||
            schedule[i + 25] != event.start || schedule[i + 30] != event.end_minute ||
            schedule[i + 31] != event.end)
            return false;
    }
    for (auto event : Events)
        schedule[event.offset + 25] = event.new_start;
    return true;
}

// The schedule table supplies the time labels. Both ScheChar layouts have
// their own fixed three-piece bars and a separate selection anchor per event.
struct Bar {
    U32 middle_x, anchor_x;
    float shift;
};

inline void ShortenBar(Bytes& layout, Bar bar) {
    const auto move = [&](U32 offset, float delta) {
        const float old = std::bit_cast<float>(Read(layout, offset));
        ResourceBytes::Put(layout, offset, std::bit_cast<U32>(old + delta));
    };
    // Geometry records are 48 bytes, ordered right cap, middle, left cap.
    move(bar.middle_x + 48, bar.shift);
    move(bar.middle_x, bar.shift);
    move(bar.middle_x + 12, -bar.shift);
    move(bar.anchor_x, bar.shift / 2);
}

inline bool PrepareBars(Bytes& upper, Bytes& lower) {
    using ResourceBytes::Hash;
    // Same archives in USA, Europe and Japan. Validate both before writing.
    if (upper.size() != 66848 || Hash(upper, 0, upper.size()) != 0x5ab6a4e68d60ef98ULL ||
        lower.size() != 70212 || Hash(lower, 0, lower.size()) != 0xd73a2d88fe3166cbULL)
        return false;

    // Align the deliveries with Kafei's 6 PM marker (x=328 / 743).
    ShortenBar(upper, {0x2c18, 0x2724, 36}); // Madame Aroma
    ShortenBar(upper, {0x3868, 0x3044, 27}); // Postman
    ShortenBar(lower, {0x2e9c, 0x29a8, 97});
    ShortenBar(lower, {0x3b4c, 0x3328, 72});
    // The back room opens seven hours after dawn (4.5 / 12 units per hour).
    ShortenBar(upper, {0x4290, 0x403c, 32});
    ShortenBar(lower, {0x45d0, 0x43c0, 84});
    return true;
}
} // namespace MM3D::ClassicAnjuKafei
