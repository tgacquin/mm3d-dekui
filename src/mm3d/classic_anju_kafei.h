// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <atomic>
#include <bit>
#include "mm3d/region.h"
#include "mm3d/resource_bytes.h"

namespace MM3D::ClassicAnjuKafei {

using ResourceBytes::Bytes;
using ResourceBytes::Read;
using ResourceBytes::U32;
inline std::atomic_bool requested{}, compatible{}, room_key{}, handoff{};

constexpr U32 Base = 0x100000;
// Addresses of individual fields and opcodes in the scripts checked by Matches.
constexpr U32 ReservationFormCheck = 0x66f71f;
constexpr U32 BackRoomOpeningHour = 0x674850;
constexpr U32 MadameAromaScheduleStart = 0x66ea99;
constexpr U32 MadameAromaReportedStart = 0x66eaa0;
constexpr U32 PostOfficeReopeningHour = 0x674810;

// The Postman has two paths through the letter handoff schedule.
constexpr U32 PostmanLateRouteEndHour = 0x680908;
constexpr U32 PostmanFirstHandoffHour = 0x68090d;
constexpr U32 PostmanLunchSkip = 0x68091e;
constexpr U32 PostmanFirstLunchState = 0x680924;
constexpr U32 PostmanSecondHandoffHour = 0x68093b;
constexpr U32 PostmanSecondLunchState = 0x68094f;

// The live scripts and the Notebook's labels must agree on the start hour.
constexpr int back_room_hour = 13, delivery_hour = 18;
constexpr int late_route_end_hour = 17;

// The dialogue interpreter reads one command byte followed by a two-byte offset.
constexpr int Jump = 0x19; // Unconditional relative branch
constexpr int LunchCommandBytes = 6;
constexpr int FirstLunchState = 21, SecondLunchState = 20;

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
    if (room_key) {
        // After "Yes", CHECK_GORON (+3) skips the three-byte rejection jump.
        // Keep its offset and let every form reach Anju's confirmation (0x28a9).
        write(ReservationFormCheck, Jump);
    }
    if (!handoff)
        return;
    // Keep Kafei's trust check and the 22:00 closing time.
    write(BackRoomOpeningHour, back_room_hour);
    write(MadameAromaScheduleStart, delivery_hour);
    write(MadameAromaReportedStart, delivery_hour);
    write(PostOfficeReopeningHour, delivery_hour);

    // Reuse the Day 1/2 lunch states and skip the six-byte lunch command
    // outside the Post Office. The evening handoff still uses state 24.
    write(PostmanSecondLunchState, SecondLunchState);
    write(PostmanLunchSkip, LunchCommandBytes);
    write(PostmanFirstLunchState, FirstLunchState);
    // Only a Letter to Kafei scheduled for Day 3 uses the longer afternoon walk.
    write(PostmanLateRouteEndHour, late_route_end_hour);
    write(PostmanFirstHandoffHour, delivery_hour);
    write(PostmanSecondHandoffHour, delivery_hour);
}

// Fields within one schedule.scd record. Verify the original window and
// both text IDs before changing the start hour of any Final Day event.
namespace ScheduleField {
constexpr U32 Location = 12, Description = 36;
constexpr U32 StartDay = 18, EndDay = 21;
constexpr U32 StartMinute = 24, StartHour = 25;
constexpr U32 EndMinute = 30, EndHour = 31;
} // namespace ScheduleField

struct Event {
    U32 offset, location, description;
    unsigned char start, end, end_minute, new_start;
};

inline constexpr Event Events[]{
    {0xab8, 0x507e, 0x514e, 6, 22, 0, back_room_hour}, // Curiosity Shop back room
    {0x948, 0x5082, 0x514a, 10, 5, 59, delivery_hour}, // Milk Bar
    {0xa5c, 0x5083, 0x514d, 12, 5, 59, delivery_hour}, // Post Office
};

inline bool PrepareSchedule(Bytes& schedule) {
    if (schedule.size() != 14896 || Read(schedule, 0) != 0x01646373)
        return false;
    for (auto event : Events) {
        const auto entry_offset = event.offset;
        if (Read(schedule, entry_offset + ScheduleField::Location) != event.location ||
            Read(schedule, entry_offset + ScheduleField::Description) != event.description ||
            schedule[entry_offset + ScheduleField::StartDay] != 3 ||
            schedule[entry_offset + ScheduleField::EndDay] != 3 ||
            schedule[entry_offset + ScheduleField::StartMinute] != 0 ||
            schedule[entry_offset + ScheduleField::StartHour] != event.start ||
            schedule[entry_offset + ScheduleField::EndMinute] != event.end_minute ||
            schedule[entry_offset + ScheduleField::EndHour] != event.end)
            return false;
    }
    for (auto event : Events)
        schedule[event.offset + ScheduleField::StartHour] = event.new_start;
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

    // Records run right cap, middle, left cap. Leave the right edge fixed
    // and move the selection anchor by half the change in width.
    constexpr U32 record_size = 48, width_from_x = 12;
    move(bar.middle_x + record_size, bar.shift);
    move(bar.middle_x, bar.shift);
    move(bar.middle_x + width_from_x, -bar.shift);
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
